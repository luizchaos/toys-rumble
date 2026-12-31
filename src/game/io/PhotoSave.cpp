#include "game/io/PhotoSave.h"

#include <ctype.h>
#include <stdio.h>
#include <wchar.h>

#include "game/audio/Sound.h"
#include "game/core/CFiber.h"
#include "game/core/Memory.h"
#include "game/core/NResetMgr.h"
#include "game/io/DCIM.h"
#include "game/io/SdCard.h"
#include "game/session/IGameSession.h"
#include "game/text/ArgumentFormatter.h"
#include "game/text/Locale.h"
#include "game/text/Message.h"
#include "game/ui/BUILayout.h"
#include "game/ui/IDisconMsg.h"
#include "game/ui/IDlgMsgWin.h"
#include "revolution/fa.h"
#include "revolution/os.h"
#include "revolution/os/OSBoot.h"

enum {
    MESSAGE_ASK_SAVE = 0x600F6,
    MESSAGE_SAVED = 0x600F7, // With the folder and the file
    MESSAGE_ABOUT_DELETE_1 = 0x600F8,
    MESSAGE_ABOUT_DELETE_2 = 0x600F9,
    MESSAGE_ASK_SEARCH = 0x600FA,
    MESSAGE_ASK_DELETE_ONE = 0x600FB,
    MESSAGE_ASK_DELETE = 0x600FC, // With the number of photos
    MESSAGE_ASK_DELETE_MANY = 0x600FD,
    MESSAGE_READING = 0x600FE,
    MESSAGE_DO_NOT_REMOVE = 0x600FF,
    MESSAGE_NO_PHOTOS = 0x60100,
    MESSAGE_DELETING = 0x60102,
    MESSAGE_DELETED = 0x60103,
    MESSAGE_DELETE_ERROR = 0x60104,
    MESSAGE_NO_CARD = 0x60105,
    MESSAGE_WRITE_PROTECTED = 0x60106,
    MESSAGE_BAD_FORMAT = 0x60107,
    MESSAGE_CANNOT_READ = 0x60108,
    MESSAGE_NEEDS_BLOCK = 0x60109,
    MESSAGE_NEEDS_BLOCKS = 0x6010A, // With the number of blocks
    MESSAGE_ERROR = 0x6010B,
    MESSAGE_SAVING = 0x6010D,
    MESSAGE_SAVE_ERROR = 0x6010E,
    MESSAGE_NO_MORE_NAMES = 0x60110,
    MESSAGE_CHANGED_BEFORE_DELETE = 0x60111,
    MESSAGE_LIBRARY_ERROR = 0x60112,
    MESSAGE_CHANGED_BEFORE_SAVE = 0x60113,
};

enum {
    ERROR_LIBRARY = -1,
    ERROR_NOT_FOUND = 2,
    ERROR_IO = 5,
    ERROR_FORMAT = 8,
};

enum {
    DRIVE_ATTACHED = 0x01,
    DRIVE_HAS_CARD = 0x10,
};

enum {
    ATTRIBUTE_NOT_USABLE = 0x0F, // Read only, hidden, system or volume
    ATTRIBUTE_FOLDER = 0x10,
    ATTRIBUTE_ALL = 0x7F,
};

const int SOUND_ACCEPT = 9;

const int MESSAGE_LENGTH = 256;
const u32 STACK_SIZE = 4096;
const int LANGUAGE_JAPANESE = 0;

std::wstring FormatText(const wchar_t* format, const wchar_t* folder, const wchar_t* file);

// The callbacks of the library change these
static bool sHasCard;
static bool sIsCardNew;

// The library needs some time to count the free space, so another thread does it
struct DeviceQuery {
    s32 result;
    PF_DEV_INF info;
    s8 drive;
};

void OnCardInserted(s8) {
    sHasCard = true;
    sIsCardNew = true;
}

void OnCardRemoved(s8) {
    sHasCard = false;
}

void* QueryDevice(void* arg) {
    DeviceQuery* query = static_cast<DeviceQuery*>(arg);
    query->result = FASetupFSI(query->drive, 6);
    query->result = FAGetdev(query->drive, &query->info);
    return reinterpret_cast<void*>(query->result);
}

inline size_t CopyText(wchar_t* to, const wchar_t* from, size_t capacity) {
    wcsncpy(to, from, capacity - 1);
    to[capacity - 1] = L'\0';
    return wcslen(from);
}

inline void* AllocStack(u32 size, int alignment) throw() {
    return Memory::Alloc(size, alignment);
}

// The player needs time to read the picture with the progress
#define CLOSE_PROGRESS(layout)                                                                                         \
    {                                                                                                                  \
        for (int frame = 60; frame > 0; --frame) {                                                                     \
            CFiber::Yield();                                                                                           \
        }                                                                                                              \
        layout->GetLayout()->PlayMotion("end")->Wait();                                                                \
    }

#define OPEN_PROGRESS(layout, message)                                                                                 \
    layout->GetLayout()->PlayMotion("begin");                                                                          \
    layout->GetLayout()->EnqueueMotion("loop");                                                                        \
    layout->SetText("text", GetMessageOrEmpty(message));                                                               \
    layout->SetText("caution", GetMessageOrEmpty(MESSAGE_DO_NOT_REMOVE));

// The console shows the space in blocks of 128 KB
#define SET_SPACE_MESSAGE(clusters)                                                                                    \
    {                                                                                                                  \
        int blocks = ((clusters) * (query.info.sectorSize * query.info.clusterSectors) + 0x1FFFF) >> 17;               \
        if (blocks == 1) {                                                                                             \
            message = GetMessageOrEmpty(MESSAGE_NEEDS_BLOCK);                                                          \
        } else {                                                                                                       \
            std::wstring text = NIntl::FormatMessage(GetMessageOrEmpty(MESSAGE_NEEDS_BLOCKS), blocks);                 \
            CopyText(messageBuffer, text.c_str(), MESSAGE_LENGTH);                                                     \
            message = messageBuffer;                                                                                   \
        }                                                                                                              \
    }

void SavePhoto(IDlgMsgWin* msgWin, BUILayout* layout, const void* jpeg, u32 size) {
    std::tr1::shared_ptr<IDisconMsg::CDisable> disableDiscon;
    const wchar_t* message = NULL;
    std::tr1::shared_ptr<u8> buffers(static_cast<u8*>(Memory::Alloc(260 * FA_SECTOR_SIZE, 32)), Memory::Free);
    wchar_t messageBuffer[MESSAGE_LENGTH];
    PF_CACHE_PAGE pages[260] __attribute__((aligned(32)));
    PF_CACHE_SETTING cache = {pages, reinterpret_cast<u8(*)[FA_SECTOR_SIZE]>(buffers.get()), 256, 4, 64, 1};
    FADrvTbl drive = {NULL, &cache, '0', 0};
    CFiber::Yield();

    if (msgWin->Ask(GetMessageOrEmpty(MESSAGE_ASK_SAVE))) {
        message = GetMessageOrEmpty(MESSAGE_ERROR);
        if (!FARegistCB(0, OnCardInserted, OnCardRemoved) && !SdCard::Attach(0, NULL, 0, &drive) &&
            (drive.status & DRIVE_ATTACHED) && isupper(drive.drive)) {
            sHasCard = (drive.status & DRIVE_HAS_CARD) != 0;
            sIsCardNew = false;
            do {
                while (!sHasCard) {
                    msgWin->ShowMessage(GetMessageOrEmpty(MESSAGE_NO_CARD));
                    if (!msgWin->Ask(GetMessageOrEmpty(MESSAGE_ASK_SAVE))) {
                        message = NULL;
                        goto detach;
                    }
                }
                sIsCardNew = false;
                if (SdCard::Mount(drive.drive)) {
                    if (FAErrnum() == ERROR_IO) {
                        message = GetMessageOrEmpty(MESSAGE_CANNOT_READ);
                    } else if (FAErrnum() == ERROR_FORMAT) {
                        message = GetMessageOrEmpty(MESSAGE_BAD_FORMAT);
                    }
                    break;
                }
                s32 isProtected = FAIsWriteProtected(drive.drive);
                if (isProtected == -1) {
                    goto unmount;
                }
                if (isProtected == 1) {
                    message = GetMessageOrEmpty(MESSAGE_WRITE_PROTECTED);
                    goto unmount;
                }

                OPEN_PROGRESS(layout, MESSAGE_READING);
                message = GetMessageOrEmpty(MESSAGE_SAVE_ERROR);
                disableDiscon.reset(new IDisconMsg::CDisable(IGameSession::GetInstance()->GetDisconMsg()));

                do {
                    DeviceQuery query;
                    query.drive = drive.drive;
                    {
                        u8* stackStart = static_cast<u8*>(AllocStack(STACK_SIZE, 32));
                        std::tr1::shared_ptr<u8> stack(stackStart, Memory::Free);
                        OSThread thread;
                        if (!OSCreateThread(&thread, QueryDevice, &query, stack.get() + STACK_SIZE, STACK_SIZE, 24, 1)) {
                            CLOSE_PROGRESS(layout);
                            goto unmount;
                        }
                        OSResumeThread(&thread);
                        while (!OSIsThreadTerminated(&thread)) {
                            CFiber::Yield();
                        }
                    }
                    if (query.result) {
                        CLOSE_PROGRESS(layout);
                        break;
                    }

                    u32 clusters = (size + query.info.sectorSize * query.info.clusterSectors - 1) /
                                   (query.info.sectorSize * query.info.clusterSectors);
                    if (FABuffering(drive.drive, 1)) {
                        CLOSE_PROGRESS(layout);
                        break;
                    }

                    int folder;
                    int file;
                    char name[32];
                    PhotoPlaceResult place = FindPhotoPlace(&folder, &file, false);
                    switch (place) {
                    case PHOTO_PLACE_ERROR:
                        CLOSE_PROGRESS(layout);
                        message = GetMessageOrEmpty(MESSAGE_ERROR);
                        break;

                    case PHOTO_PLACE_FULL:
                        CLOSE_PROGRESS(layout);
                        message = GetMessageOrEmpty(MESSAGE_NO_MORE_NAMES);
                        break;

                    case PHOTO_PLACE_NO_ROOT:
                        if (query.info.freeClusters < clusters + 2) {
                            SET_SPACE_MESSAGE(clusters + 2);
                            CLOSE_PROGRESS(layout);
                            break;
                        }
                        if (SdCard::MakeDir("/DCIM")) {
                            CLOSE_PROGRESS(layout);
                            break;
                        }

                    case PHOTO_PLACE_NEW_FOLDER:
                        if (query.info.freeClusters < clusters + 1) {
                            SET_SPACE_MESSAGE(clusters + 1);
                            CLOSE_PROGRESS(layout);
                            break;
                        }
                        if (FAChdir("/DCIM")) {
                            CLOSE_PROGRESS(layout);
                            break;
                        }
                        snprintf(name, sizeof(name), "%03dNIN01", folder);
                        if (SdCard::MakeDir(name)) {
                            CLOSE_PROGRESS(layout);
                            break;
                        }

                    case PHOTO_PLACE_FOUND:
                        if (query.info.freeClusters < clusters) {
                            SET_SPACE_MESSAGE(clusters);
                            CLOSE_PROGRESS(layout);
                            break;
                        }
                        if (FAChdir("/DCIM")) {
                            CLOSE_PROGRESS(layout);
                            break;
                        }
                        snprintf(name, sizeof(name), "%03dNIN01", folder);
                        if (FAChdir(name)) {
                            CLOSE_PROGRESS(layout);
                            break;
                        }

                        CLOSE_PROGRESS(layout);
                        OPEN_PROGRESS(layout, MESSAGE_SAVING);
                        if (!sHasCard) {
                            CLOSE_PROGRESS(layout);
                            break;
                        }
                        if (sIsCardNew) {
                            CLOSE_PROGRESS(layout);
                            message = GetMessageOrEmpty(MESSAGE_CHANGED_BEFORE_SAVE);
                            break;
                        }

                        {
                            NResetMgr::CDisable disableReset;
                            snprintf(name, sizeof(name), "%.3s_%04d.JPG", OSGetAppGamename(), file);
                            FAFile* photo;
                            if (SdCard::Create(name, 0, &photo) || !photo) {
                                CLOSE_PROGRESS(layout);
                                break;
                            }
                            u32 done;
                            if (SdCard::Write(const_cast<void*>(jpeg), 1, size, photo, &done) || done != size) {
                                FAFclose(photo);
                                FARemove(name);
                                CLOSE_PROGRESS(layout);
                                break;
                            }
                            if (FAFclose(photo)) {
                                CLOSE_PROGRESS(layout);
                                break;
                            }
                        }
                        CLOSE_PROGRESS(layout);

                        {
                            wchar_t folderName[32];
                            wchar_t fileName[32];
                            // The Japanese font has a yen sign in the place of the backslash
                            if (GetGameLanguage() == LANGUAGE_JAPANESE) {
                                swprintf(folderName, 32, L"\x00a5" L"DCIM\x00a5" L"%03dNIN01", folder);
                            } else {
                                swprintf(folderName, 32, L"\\DCIM\\%03dNIN01", folder);
                            }
                            swprintf(fileName, 32, L"%.3s_%04d.JPG", OSGetAppGamename(), file);
                            std::wstring text = FormatText(GetMessageOrEmpty(MESSAGE_SAVED), folderName, fileName);
                            CopyText(messageBuffer, text.c_str(), MESSAGE_LENGTH);
                            message = messageBuffer;
                            PlaySE(SOUND_ACCEPT);
                        }
                        break;
                    }
                } while (false);

            unmount:
                FAUnmount(drive.drive, 0);
                disableDiscon.reset();
                CFiber::Yield();
            } while (false);

        detach:
            FADetach(drive.drive);
        }
    }

    if (message) {
        if (FAErrnum() == ERROR_LIBRARY) {
            message = GetMessageOrEmpty(MESSAGE_LIBRARY_ERROR);
        } else if (!sHasCard) {
            message = GetMessageOrEmpty(MESSAGE_NO_CARD);
        }
        msgWin->ShowMessage(message);
    }
}

std::wstring FormatText(const wchar_t* format, const wchar_t* folder, const wchar_t* file) {
    return (NIntl::basic_formatter<wchar_t>(format) % folder % file).str();
}

// Deletes all the photos of the game from the SD card
void DeletePhotos(IDlgMsgWin* msgWin, BUILayout* layout) {
    std::tr1::shared_ptr<IDisconMsg::CDisable> disableDiscon;
    const wchar_t* message = NULL;
    std::tr1::shared_ptr<u8> buffers(static_cast<u8*>(Memory::Alloc(8 * FA_SECTOR_SIZE, 32)), Memory::Free);
    PF_CACHE_PAGE pages[8] __attribute__((aligned(32)));
    wchar_t messageBuffer[MESSAGE_LENGTH];
    PF_CACHE_SETTING cache = {pages, reinterpret_cast<u8(*)[FA_SECTOR_SIZE]>(buffers.get()), 4, 4, 1, 1};
    FADrvTbl drive = {NULL, &cache, '0', 0};
    CFiber::Yield();

    msgWin->ShowMessage(GetMessageOrEmpty(MESSAGE_ABOUT_DELETE_1));
    msgWin->ShowMessage(GetMessageOrEmpty(MESSAGE_ABOUT_DELETE_2));
    msgWin->SetDefaultAnswer(false);
    if (msgWin->Ask(GetMessageOrEmpty(MESSAGE_ASK_SEARCH))) {
        message = GetMessageOrEmpty(MESSAGE_ERROR);
        if (!FARegistCB(0, OnCardInserted, OnCardRemoved) && !SdCard::Attach(0, NULL, 0, &drive) &&
            (drive.status & DRIVE_ATTACHED) && isupper(drive.drive)) {
            do {
                if (!(drive.status & DRIVE_HAS_CARD)) {
                    message = GetMessageOrEmpty(MESSAGE_NO_CARD);
                    break;
                }
                sHasCard = true;
                sIsCardNew = false;
                s32 mountResult = SdCard::Mount(drive.drive);
                if (!sHasCard) {
                    message = GetMessageOrEmpty(MESSAGE_NO_CARD);
                    break;
                }
                if (mountResult) {
                    if (FAErrnum() == ERROR_IO) {
                        message = GetMessageOrEmpty(MESSAGE_CANNOT_READ);
                    } else if (FAErrnum() == ERROR_FORMAT) {
                        message = GetMessageOrEmpty(MESSAGE_BAD_FORMAT);
                    }
                    break;
                }
                s32 isProtected = FAIsWriteProtected(drive.drive);
                if (isProtected == -1) {
                    goto unmount;
                }
                if (isProtected == 1) {
                    message = GetMessageOrEmpty(MESSAGE_WRITE_PROTECTED);
                    goto unmount;
                }
                if (FABuffering(drive.drive, 1)) {
                    goto unmount;
                }

                OPEN_PROGRESS(layout, MESSAGE_READING);
                disableDiscon.reset(new IDisconMsg::CDisable(IGameSession::GetInstance()->GetDisconMsg()));
                {
                    int photoCount = 0;
                    FADta folder;
                    FADta file;
                    FADta fileToDelete;
                    if (FAChdir("/DCIM")) {
                        CLOSE_PROGRESS(layout);
                        message = GetMessageOrEmpty(MESSAGE_NO_PHOTOS);
                        goto unmount;
                    }

                    int result = SdCard::FindFirst("???NIN01", ATTRIBUTE_FOLDER, &folder);
                    if (result && FAErrnum() != ERROR_NOT_FOUND) {
                        CLOSE_PROGRESS(layout);
                        goto unmount;
                    }
                    while (!result) {
                        if (!(folder.attribute & ATTRIBUTE_NOT_USABLE) && isdigit(folder.shortName[0]) &&
                            isdigit(folder.shortName[1]) && isdigit(folder.shortName[2])) {
                            if (FAChdir(folder.shortName)) {
                                CLOSE_PROGRESS(layout);
                                goto unmount;
                            }
                            char pattern[16];
                            snprintf(pattern, sizeof(pattern), "%.3s_????.JPG", OSGetAppGamename());
                            int fileResult = SdCard::FindFirst(pattern, ATTRIBUTE_ALL, &file);
                            if (fileResult && FAErrnum() != ERROR_NOT_FOUND) {
                                CLOSE_PROGRESS(layout);
                                goto unmount;
                            }
                            while (!fileResult) {
                                if (!(file.attribute & (ATTRIBUTE_NOT_USABLE | ATTRIBUTE_FOLDER)) &&
                                    isdigit(file.shortName[4]) && isdigit(file.shortName[5]) &&
                                    isdigit(file.shortName[6]) && isdigit(file.shortName[7])) {
                                    ++photoCount;
                                }
                                fileResult = SdCard::FindNext(&file);
                                if (fileResult && FAErrnum() != ERROR_NOT_FOUND) {
                                    CLOSE_PROGRESS(layout);
                                    goto unmount;
                                }
                            }
                            if (FAChdir("..")) {
                                CLOSE_PROGRESS(layout);
                                goto unmount;
                            }
                        }
                        CFiber::Yield();
                        result = SdCard::FindNext(&folder);
                        if (result && FAErrnum() != ERROR_NOT_FOUND) {
                            CLOSE_PROGRESS(layout);
                            goto unmount;
                        }
                    }
                    CLOSE_PROGRESS(layout);

                    if (!photoCount) {
                        for (int frame = 60; frame > 0; --frame) {
                            CFiber::Yield();
                        }
                        message = GetMessageOrEmpty(MESSAGE_NO_PHOTOS);
                        goto unmount;
                    }
                    const wchar_t* question;
                    if (photoCount == 1) {
                        question = GetMessageOrEmpty(MESSAGE_ASK_DELETE_ONE);
                    } else if (photoCount < 1000) {
                        std::wstring text = NIntl::FormatMessage(GetMessageOrEmpty(MESSAGE_ASK_DELETE), photoCount);
                        CopyText(messageBuffer, text.c_str(), MESSAGE_LENGTH);
                        question = messageBuffer;
                    } else {
                        question = GetMessageOrEmpty(MESSAGE_ASK_DELETE_MANY);
                    }
                    msgWin->SetDefaultAnswer(false);
                    disableDiscon.reset();
                    CFiber::Yield();
                    if (!msgWin->Ask(question)) {
                        message = NULL;
                        goto unmount;
                    }
                    if (!sHasCard) {
                        message = GetMessageOrEmpty(MESSAGE_NO_CARD);
                        goto unmount;
                    }
                    if (sIsCardNew) {
                        message = GetMessageOrEmpty(MESSAGE_CHANGED_BEFORE_DELETE);
                        goto unmount;
                    }

                    NResetMgr::CDisable disableReset;
                    OPEN_PROGRESS(layout, MESSAGE_DELETING);
                    disableDiscon.reset(new IDisconMsg::CDisable(IGameSession::GetInstance()->GetDisconMsg()));
                    message = GetMessageOrEmpty(MESSAGE_DELETE_ERROR);
                    if (FAChdir("/DCIM")) {
                        CLOSE_PROGRESS(layout);
                        goto unmount;
                    }

                    int deletedCount = 0;
                    int failedCount = 0;
                    result = SdCard::FindFirst("???NIN01", ATTRIBUTE_FOLDER, &folder);
                    if (result && FAErrnum() != ERROR_NOT_FOUND) {
                        CLOSE_PROGRESS(layout);
                        goto unmount;
                    }
                    while (!result) {
                        if (!(folder.attribute & ATTRIBUTE_NOT_USABLE) && isdigit(folder.shortName[0]) &&
                            isdigit(folder.shortName[1]) && isdigit(folder.shortName[2])) {
                            if (FAChdir(folder.shortName)) {
                                CLOSE_PROGRESS(layout);
                                goto unmount;
                            }
                            char pattern[16];
                            snprintf(pattern, sizeof(pattern), "%.3s_????.JPG", OSGetAppGamename());
                            int fileResult = SdCard::FindFirst(pattern, ATTRIBUTE_ALL, &fileToDelete);
                            if (fileResult && FAErrnum() != ERROR_NOT_FOUND) {
                                CLOSE_PROGRESS(layout);
                                goto unmount;
                            }
                            while (!fileResult) {
                                if (!(fileToDelete.attribute & (ATTRIBUTE_NOT_USABLE | ATTRIBUTE_FOLDER)) &&
                                    isdigit(fileToDelete.shortName[4]) && isdigit(fileToDelete.shortName[5]) &&
                                    isdigit(fileToDelete.shortName[6]) && isdigit(fileToDelete.shortName[7])) {
                                    s32 deleteResult;
                                    {
                                        NResetMgr::CDisable disableFileReset;
                                        deleteResult = SdCard::Remove(fileToDelete.shortName);
                                    }
                                    if (deleteResult == 0) {
                                        ++deletedCount;
                                    } else {
                                        if (!sHasCard || sIsCardNew) {
                                            CLOSE_PROGRESS(layout);
                                            goto unmount;
                                        }
                                        ++failedCount;
                                    }
                                }
                                fileResult = SdCard::FindNext(&fileToDelete);
                                if (fileResult && FAErrnum() != ERROR_NOT_FOUND) {
                                    CLOSE_PROGRESS(layout);
                                    goto unmount;
                                }
                            }
                            if (FAChdir("..")) {
                                CLOSE_PROGRESS(layout);
                                goto unmount;
                            }

                            // It fails if the folder has other files, and then it remains
                            s32 folderResult;
                            {
                                NResetMgr::CDisable disableFolderReset;
                                folderResult = SdCard::RemoveDir(folder.shortName);
                            }
                            if (folderResult && (!sHasCard || sIsCardNew)) {
                                CLOSE_PROGRESS(layout);
                                goto unmount;
                            }
                        }
                        CFiber::Yield();
                        result = SdCard::FindNext(&folder);
                        if (result && FAErrnum() != ERROR_NOT_FOUND) {
                            CLOSE_PROGRESS(layout);
                            goto unmount;
                        }
                    }
                    CLOSE_PROGRESS(layout);
                    if (photoCount == deletedCount) {
                        message = GetMessageOrEmpty(MESSAGE_DELETED);
                    }
                }

            unmount:
                SdCard::Unmount(drive.drive, 0);
                disableDiscon.reset();
                CFiber::Yield();
            } while (false);
            FADetach(drive.drive);
        }
    }

    if (message) {
        if (FAErrnum() == ERROR_LIBRARY) {
            message = GetMessageOrEmpty(MESSAGE_LIBRARY_ERROR);
        } else if (!sHasCard) {
            message = GetMessageOrEmpty(MESSAGE_NO_CARD);
        }
        msgWin->ShowMessage(message);
    }
}
