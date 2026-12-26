#include "game/io/SaveData.h"

#include "game/core/Memory.h"
#include "game/io/CFileData.h"
#include "game/io/Nand.h"
#include "game/io/l10n_files.h"
#include "game/text/ArgumentFormatter.h"
#include "game/text/Format.h"
#include "game/text/Message.h"
#include "game/ui/NErrMsg.h"
#include "revolution/net.h"
#include "revolution/tpl.h"
#include <memory>

enum BannerStep {
    BANNER_ALL,
    BANNER_WRITE, // To a temporary file
    BANNER_COMMIT,
};

enum {
    ICON_SPEED_END,
    ICON_SPEED_FAST,
};

enum {
    MESSAGE_TITLE = 0x00001,
    MESSAGE_NEED_BLOCKS = 0x10018,
    MESSAGE_NEED_BLOCK = 0x10019,
    MESSAGE_NEED_INODES = 0x1001A,
    MESSAGE_CORRUPT = 0x1001D,
    MESSAGE_CANNOT_USE = 0x1001F,
    MESSAGE_BROKEN = 0x10020,
    MESSAGE_SUBTITLE = 0x600D3,
};

static const u32 SAVE_FILE_SIZE = 0x34000;
static const u16 SAVE_VERSION = 4;
static const int SLOT_COUNT = 3;

// What the files of the game need in the console
static const u32 NEEDED_BLOCKS = 30; // Of 16 KB. The player sees blocks of 128 KB.
static const u32 NEEDED_INODES = 5;

#define PERMISSION_OWNER (NAND_PERM_OWNER_READ | NAND_PERM_OWNER_WRITE)
#define PERMISSION_GROUP (NAND_PERM_GROUP_READ | NAND_PERM_GROUP_WRITE)

struct SaveFileHeader {
    u8 digest[NET_SHA1_DIGEST_SIZE]; // Of everything after it
    u16 version;
    u16 dataSize;
};

SaveListKind SD_PiiPersonalData::sLists[1] = {SAVE_LIST_END};
SaveListKind SD_BattleRoyalData::sLists[1] = {SAVE_LIST_END};
SaveListKind SD_StatisticValue::sLists[1] = {SAVE_LIST_END};
SaveListKind SD_PiiCollectionData::sLists[1] = {SAVE_LIST_END};
SaveListKind UsedPassword::sLists[1] = {SAVE_LIST_END};
SaveListKind SlotData::sLists[8] = {
    SAVE_LIST_TOYS,       SAVE_LIST_BATTLE_ROYALS, SAVE_LIST_SYSTEM_NUMBERS, SAVE_LIST_NUMBERS,
    SAVE_LIST_USED_MOVES, SAVE_LIST_SPECIES,       SAVE_LIST_PASSWORDS,      SAVE_LIST_END,
};
SaveListKind SaveData::sLists[2] = {SAVE_LIST_SLOTS, SAVE_LIST_END};

static std::tr1::shared_ptr<SaveData> sSaveData;

static inline void ShowNandError(s32 result) {
    switch (result) {
        case NAND_RESULT_CORRUPT:
            NErrMsg::Show(GetMessageOrEmpty(MESSAGE_CORRUPT), NErrMsg::EXIT_NONE);
            break;
        case NAND_RESULT_FATAL_ERROR:
        case NAND_RESULT_MAXFILES:
        case NAND_RESULT_MAXBLOCKS:
        case NAND_RESULT_INVALID:
        case NAND_RESULT_BUSY:
        case NAND_RESULT_ALLOC_FAILED:
            NErrMsg::Show(GetMessageOrEmpty(MESSAGE_CANNOT_USE), NErrMsg::EXIT_MENU);
            break;
        case NAND_RESULT_UNKNOWN:
            NErrMsg::Show(GetMessageOrEmpty(MESSAGE_BROKEN), NErrMsg::EXIT_NONE);
            break;
    }
}

// Without a buffer, the functions only calculate the size

static inline void WriteU8(u8* buffer, u32 offset, u8 value) {
    if (buffer != NULL) {
        buffer[offset] = value;
    }
}

static inline void WriteU16(u8* buffer, u32 offset, u16 value) {
    if (buffer != NULL) {
        *reinterpret_cast<u16*>(buffer + offset) = value;
    }
}

template <typename T> u32 WriteRecord(T& record, u32 size, u8* buffer, u32 offset, u8* digests);

// Returns the offset of the end. `digests` receives the digest of each record.
template <typename T> u32 WriteList(std::vector<T>& list, u8* buffer, u32 offset, u8* digests) {
    WriteU16(buffer, offset, sizeof(typename T::Data));
    WriteU16(buffer, offset + 2, list.size());
    offset += 4;

    u32 index = 0;
    u8* digest;
    for (T* record = &*list.begin(); record != &*list.end(); ++record) {
        u32 start = offset;
        offset = WriteRecord(*record, sizeof(typename T::Data), buffer, offset, NULL);
        if (digests != NULL) {
            NETSHA1Context context;
            digest = &digests[index++ * NET_SHA1_DIGEST_SIZE];
            NETSHA1Init(&context);
            NETSHA1Update(&context, buffer + start, offset - start);
            NETSHA1GetDigest(&context, digest);
        }
    }
    return offset;
}

template <typename T> u32 WriteRecord(T& record, u32 size, u8* buffer, u32 offset, u8* digests) {
    if (buffer != NULL) {
        memcpy(buffer + offset, &record.data_, size);
    }
    offset += size;

    for (int i = 0; i < static_cast<int>(sizeof(T::sLists) / sizeof(T::sLists[0])); i++) {
        WriteU8(buffer, offset, T::sLists[i]);
        offset++;

        switch (T::sLists[i]) {
            case SAVE_LIST_BATTLE_ROYALS:
                offset = WriteList(*record.GetBattleRoyals(), buffer, offset, NULL);
                break;
            case SAVE_LIST_TOYS:
                offset = WriteList(*record.GetToys(), buffer, offset, NULL);
                break;
            case SAVE_LIST_SPECIES:
                offset = WriteList(*record.GetSpecies(), buffer, offset, NULL);
                break;
            case SAVE_LIST_SLOTS:
                offset = WriteList(*record.GetSlots(), buffer, offset, digests);
                break;
            case SAVE_LIST_SYSTEM_NUMBERS:
                offset = WriteList(*record.GetSystemNumbers(), buffer, offset, NULL);
                break;
            case SAVE_LIST_NUMBERS:
                offset = WriteList(*record.GetNumbers(), buffer, offset, NULL);
                break;
            case SAVE_LIST_USED_MOVES:
                offset = WriteList(*record.GetUsedMoves(), buffer, offset, NULL);
                break;
            case SAVE_LIST_PASSWORDS:
                offset = WriteList(*record.GetPasswords(), buffer, offset, NULL);
                break;
        }
    }
    return offset;
}

static inline void SetIconSpeed(NANDBanner* banner, int index, int speed) {
    banner->iconSpeed = (speed << (index * 2)) | (banner->iconSpeed & ~(3 << (index * 2)));
}

static inline TPLPalette* GetPalette(const std::tr1::shared_ptr<FileList>& files) {
    return static_cast<TPLPalette*>(files->front()->GetData());
}

static inline void InitBanner(NANDBanner* banner, const u16* title, const u16* subtitle) {
    NANDInitBanner(banner, 1, title, subtitle);
}

// The banner is what the menu of the console shows for the saved data
bool WriteBanner(int step) {
    if (step != BANNER_COMMIT) {
        s32 result = Nand::Create("/tmp/banner.bin", PERMISSION_OWNER, 0);
        if (result != NAND_RESULT_OK && result != NAND_RESULT_EXISTS) {
            ShowNandError(result);
            return false;
        }

        NANDFileInfo file;
        result = Nand::Open("/tmp/banner.bin", &file, NAND_ACCESS_RW);
        if (result != NAND_RESULT_OK) {
            ShowNandError(result);
            return false;
        }

        std::tr1::shared_ptr<NANDBanner> banner(static_cast<NANDBanner*>(Memory::Alloc(sizeof(NANDBanner), 64)),
                                                Memory::Free);
        InitBanner(banner.get(), reinterpret_cast<const u16*>(GetMessageOrEmpty(MESSAGE_TITLE)),
                   reinterpret_cast<const u16*>(GetMessageOrEmpty(MESSAGE_SUBTITLE)));

        std::list<std::tr1::shared_ptr<FileList> > loaded;
        std::tr1::shared_ptr<FileList> files =
            LoadLocalizedFiles(NULL, "savebanner.arc/arc/timg/banner.tpl", 0, true, NULL);
        if (!files) {
            return false;
        }
        loaded.push_back(files);

        TPLPalette* palette = GetPalette(files);
        TPLBind(palette);
        memcpy(banner->bannerTexture, TPLGet(palette, 0)->textureHeader->data, sizeof(banner->bannerTexture));

        int icon;
        for (icon = 0;; icon++) {
            files = LoadOptionalLocalizedFiles(
                NULL, FormatString("savebanner.arc/arc/timg/icon%02d.tpl", icon + 1).c_str(), 0, true, NULL);
            if (!files) {
                break;
            }
            loaded.push_back(files);

            palette = GetPalette(files);
            TPLBind(palette);
            memcpy(banner->iconTexture[icon], TPLGet(palette, 0)->textureHeader->data, sizeof(banner->iconTexture[0]));
            SetIconSpeed(banner.get(), icon, ICON_SPEED_FAST);
        }
        SetIconSpeed(banner.get(), icon, ICON_SPEED_END);
        loaded.clear();

        u32 size = offsetof(NANDBanner, iconTexture) + icon * sizeof(banner->iconTexture[0]);
        u32 written = Nand::Write(&file, banner.get(), size);
        if (written != size) {
            Nand::Close(&file);
            ShowNandError(NAND_RESULT_UNKNOWN);
            return false;
        }

        result = Nand::Close(&file);
        if (result != NAND_RESULT_OK) {
            ShowNandError(result);
            return false;
        }
    }

    if (step == BANNER_WRITE) {
        return true;
    }

    s32 result = Nand::Move("/tmp/banner.bin", "./");
    if (result != NAND_RESULT_OK) {
        ShowNandError(result);
    }
    return true;
}

static inline s32 MoveToBackup(const char* path) {
    s32 result = Nand::MakeDir("backup/", PERMISSION_OWNER | PERMISSION_GROUP, 0);
    if (result == NAND_RESULT_OK || result == NAND_RESULT_EXISTS) {
        result = Nand::Move(path, "backup/");
    }
    return result;
}

bool Save(int step) {
    if (step != SAVE_COMMIT) {
        WriteRecord(*sSaveData, sizeof(SaveData::Data), NULL, 0, NULL);

        std::tr1::shared_ptr<u8> file(static_cast<u8*>(Memory::AllocFromMEM2(SAVE_FILE_SIZE, 64)), Memory::Free);
        memset(file.get(), 0, SAVE_FILE_SIZE);

        SaveFileHeader* header = reinterpret_cast<SaveFileHeader*>(file.get());
        WriteRecord(*sSaveData, sizeof(SaveData::Data), reinterpret_cast<u8*>(header + 1), 0,
                    reinterpret_cast<u8*>(sSaveData->data_.slotDigests));
        header->version = SAVE_VERSION;
        header->dataSize = sizeof(SaveData::Data);

        NETSHA1Context context;
        NETSHA1Init(&context);
        NETSHA1Update(&context, &header->version, SAVE_FILE_SIZE - NET_SHA1_DIGEST_SIZE);
        NETSHA1GetDigest(&context, header->digest);

        // Hides the data: each 16 bytes receive the ones before them, rotated
        int shift;
        u8* out;
        u8* block;
        u8* data = file.get();
        u32 offset;
        for (offset = 16, shift = 1; offset < SAVE_FILE_SIZE; shift++, offset += 16) {
            block = data + offset;
            out = block;
            for (int i = 0; i < 16 && offset + i < SAVE_FILE_SIZE; i++) {
                *out++ += block[(shift + i) % 16 - 16];
            }
        }

        s32 result = Nand::Create("/tmp/savedata.bin", PERMISSION_OWNER | PERMISSION_GROUP, 0);
        if (result != NAND_RESULT_OK && result != NAND_RESULT_EXISTS) {
            ShowNandError(result);
            return false;
        }

        NANDFileInfo info;
        result = Nand::Open("/tmp/savedata.bin", &info, NAND_ACCESS_RW);
        if (result != NAND_RESULT_OK) {
            ShowNandError(result);
            return false;
        }

        if (Nand::Write(&info, file.get(), SAVE_FILE_SIZE) != SAVE_FILE_SIZE) {
            Nand::Close(&info);
            ShowNandError(NAND_RESULT_UNKNOWN);
            return false;
        }

        result = Nand::Close(&info);
        if (result != NAND_RESULT_OK) {
            ShowNandError(result);
            return false;
        }

        WriteBanner(BANNER_WRITE);
    }

    if (step == SAVE_WRITE) {
        return true;
    }

    bool needsBackup = false;
    if (step != SAVE_WITHOUT_BACKUP) {
        s32 result = MoveToBackup("savedata.bin");
        if (result == NAND_RESULT_NOEXISTS && step == SAVE_ALL) {
            needsBackup = true;
        } else if (result != NAND_RESULT_OK) {
            ShowNandError(result);
            return false;
        }
    }

    s32 result = Nand::Move("/tmp/savedata.bin", "./");
    if (result != NAND_RESULT_OK) {
        ShowNandError(result);
        return false;
    }

    if (needsBackup) {
        Save(SAVE_AGAIN);
    }
    if (step == SAVE_AGAIN) {
        return true;
    }
    WriteBanner(BANNER_COMMIT);
    return true;
}

template <typename T> const u8* ReadRecord(T& record, u16 size, const u8* data);

// Return the end of what they read
template <typename T> const u8* ReadList(std::vector<T>& list, const u8* data) {
    u16 count = reinterpret_cast<const u16*>(data)[1];
    const u16 size = reinterpret_cast<const u16*>(data)[0];
    data += 4;

    list.resize(count);
    for (typename std::vector<T>::iterator record = list.begin(); record != list.end(); ++record) {
        data = ReadRecord(*record, size, data);
    }
    return data;
}

// An older version can have less data
template <typename T> const u8* ReadRecord(T& record, u16 size, const u8* data) {
    if (size < T::GetDataSize()) {
        record.Clear();
    }
    memcpy(&record.data_, data, size);
    data += size;

    for (;;) {
        switch (*data++) {
            case SAVE_LIST_BATTLE_ROYALS:
                data = ReadList(*record.GetBattleRoyals(), data);
                break;
            case SAVE_LIST_TOYS:
                data = ReadList(*record.GetToys(), data);
                break;
            case SAVE_LIST_SPECIES:
                data = ReadList(*record.GetSpecies(), data);
                break;
            case SAVE_LIST_SLOTS:
                data = ReadList(*record.GetSlots(), data);
                break;
            case SAVE_LIST_SYSTEM_NUMBERS:
                data = ReadList(*record.GetSystemNumbers(), data);
                break;
            case SAVE_LIST_NUMBERS:
                data = ReadList(*record.GetNumbers(), data);
                break;
            case SAVE_LIST_USED_MOVES:
                data = ReadList(*record.GetUsedMoves(), data);
                break;
            case SAVE_LIST_PASSWORDS:
                data = ReadList(*record.GetPasswords(), data);
                break;
            case SAVE_LIST_END:
                return data;
        }
    }
}

// The opposite of what Save does, from the last block to the first
static inline void ShowData(int size, u8* data) {
    int i;
    int offset;
    u8* block;
    u8* out;
    int shift;
    offset = (size - 1) / 16 * 16;
    shift = offset / 16;
    for (; offset > 0; shift--, offset -= 16) {
        block = data + offset;
        out = block;
        for (i = 0; i < 16 && offset + i < size; i++) {
            *out++ -= block[(shift + i) % 16 - 16];
        }
    }
}

static inline int GetFileSize(const std::tr1::shared_ptr<CFileData>& file) {
    return file->GetSize();
}

int Load(bool isBackup) {
    sSaveData.reset(new SaveData);
    sSaveData->slots_.resize(SLOT_COUNT);

    std::string path = std::string("nand:") + (!isBackup ? "savedata.bin" : "backup/savedata.bin");
    std::tr1::shared_ptr<CFileData> file = LoadResourceFile(path.c_str(), 0x10000, true);
    if (!file || !file->IsLoaded()) {
        return LOAD_NO_FILE;
    }

    int size = GetFileSize(file);
    if (size == 0) {
        return LOAD_EMPTY_FILE;
    }
    if (static_cast<u32>(size) < sizeof(SaveFileHeader)) {
        return LOAD_SHORT_FILE;
    }

    u8* data = static_cast<u8*>(file->GetData());
    ShowData(size, data);

    SaveFileHeader* header = reinterpret_cast<SaveFileHeader*>(data);
    NETSHA1Context context;
    u8 digest[NET_SHA1_DIGEST_SIZE];
    NETSHA1Init(&context);
    NETSHA1Update(&context, &header->version, size - NET_SHA1_DIGEST_SIZE);
    NETSHA1GetDigest(&context, digest);
    if (memcmp(digest, header->digest, NET_SHA1_DIGEST_SIZE) != 0) {
        return LOAD_BAD_DIGEST;
    }

    if (header->version != SAVE_VERSION) {
        return LOAD_OTHER_VERSION;
    }

    ReadRecord(*sSaveData, header->dataSize, reinterpret_cast<u8*>(header + 1));
    return LOAD_OK;
}

void DeleteSaveFiles() {
    Nand::Remove("banner.bin");
    Nand::Remove("savedata.bin");
    Nand::Remove("backup/");
}

// The flags are the first bits of the data
bool IsGameFlagSet(int flag) {
    SlotData& slot = sSaveData->slots_[sSaveData->data_.slot];
    return (reinterpret_cast<u8*>(&slot.data_)[flag >> 3] & (1 << (flag & 7))) != 0;
}

void SetGameFlag(int flag, int value) {
    SlotData& slot = sSaveData->slots_[sSaveData->data_.slot];
    u8& flags = reinterpret_cast<u8*>(&slot.data_)[flag >> 3];
    int bit = flag & 7;
    flags = (flags & ~(1 << bit)) | (value << bit);
}

void ResetSaveSlot(int index) {
    sSaveData->slots_[index] = SlotData();
}

SlotData* GetSaveSlot(int index) {
    if (index != -1) {
        return &sSaveData->slots_[index];
    }
    return &sSaveData->slots_[sSaveData->data_.slot];
}

int GetSlotIndex() {
    return sSaveData->data_.slot;
}

void SetSlotIndex(int index) {
    sSaveData->data_.slot = index;
}

int GetSavedOption() {
    return sSaveData->data_.option;
}

void SetSavedOption(int option) {
    sSaveData->data_.option = option;
}

template <typename T> static std::wstring FormatText(const wchar_t* format, const T& value) {
    NIntl::basic_formatter<wchar_t> formatter(format);
    return (formatter % value).str();
}

bool CheckSaveSpace() {
    u32 blocks;
    u32 inodes;
    s32 result = Nand::GetHomeDirUsage(&blocks, &inodes);
    if (result != NAND_RESULT_OK) {
        ShowNandError(result);
        return false;
    }

    // What the game already has does not need more space
    blocks = NEEDED_BLOCKS - blocks;
    inodes = NEEDED_INODES - inodes;
    u32 answer;
    result = Nand::CheckSpace(blocks, inodes, &answer);
    if (result != NAND_RESULT_OK) {
        ShowNandError(result);
        return false;
    }

    if ((answer & (NAND_CHECK_HOME_NO_SPACE | NAND_CHECK_USER_NO_SPACE)) != 0) {
        u32 shownBlocks = (blocks + 7) >> 3;
        if (shownBlocks > 1) {
            std::wstring text = FormatText(GetMessageOrEmpty(MESSAGE_NEED_BLOCKS), shownBlocks);
            NErrMsg::Show(text.c_str(), NErrMsg::EXIT_DATA_MANAGER);
        } else {
            NErrMsg::Show(GetMessageOrEmpty(MESSAGE_NEED_BLOCK), NErrMsg::EXIT_DATA_MANAGER);
        }
        return false;
    }
    if ((answer & (NAND_CHECK_HOME_NO_INODES | NAND_CHECK_USER_NO_INODES)) != 0) {
        NErrMsg::Show(GetMessageOrEmpty(MESSAGE_NEED_INODES), NErrMsg::EXIT_DATA_MANAGER);
        return false;
    }
    return true;
}
