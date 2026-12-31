#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include "revolution/cnt.h"
#include "revolution/es.h"
#include "revolution/nand/NANDInternal.h"
#include "revolution/os.h"
#include "revolution/os/OSAddress.h"
#include "revolution/os/OSBoot.h"
#include "revolution/os/OSInterrupt.h"

#define PATH_LENGTH 128

#define ROOT_ENTRY 0

// The list of files of the disc. The first entry is the root, and its `nextOrLength` is the number of entries.
typedef struct FSTEntry {
    u32 typeAndNameOffset;
    u32 parentOrPosition;
    u32 nextOrLength;
} FSTEntry;

#define ENTRY_IS_DIR(fst, i) ((((fst)[i].typeAndNameOffset & 0xFF000000) == 0) ? FALSE : TRUE)
#define ENTRY_NAME_OFFSET(fst, i) ((fst)[i].typeAndNameOffset & 0x00FFFFFF)
#define DIR_PARENT(fst, i) ((fst)[i].parentOrPosition)
#define DIR_NEXT(fst, i) ((fst)[i].nextOrLength)

static BOOL sInitialized;
static const char* sVersion = "<< RVL_SDK - CNT \trelease build: Feb 27 2009 10:05:46 (0x4302_145) >>";

static s32 contentConvertErrorCode(s32 error);
static u32 entryToPathDVD(CNTHandleDVD* handle, u32 entry, char* path, u32 length);
static BOOL contentGetCurrentDirDVD(CNTHandleDVD* handle, char* path, u32 length);

void CNTInit(void) {
    if (!sInitialized) {
        BOOL enabled;

        ESP_InitLib();
        enabled = OSDisableInterrupts();
        sInitialized = TRUE;
        OSRestoreInterrupts(enabled);
        OSRegisterVersion(sVersion);
    }
}

s32 CNTShutdown(void) {
    return ESP_CloseLib();
}

// Only the list of files stays in memory
static s32 contentInitHandleNAND(s32 content, CNTHandleNAND* handle, MEMAllocator* allocator) {
    ARCHeader header __attribute__((aligned(32)));
    ARCHandle archive;
    void* start;
    u32 startSize;
    s32 result;
    s32 file;

    file = ESP_OpenContentFile((u32)content);
    if (file < 0) {
        return contentConvertErrorCode(file);
    }
    result = ESP_ReadContentFile(file, &header, sizeof(header));
    if (result < 0) {
        return contentConvertErrorCode(result);
    }
    startSize = OSRoundUp32B(header.dataOffset);
    result = ESP_SeekContentFile(file, 0, 0);
    if (result < 0) {
        return contentConvertErrorCode(result);
    }
    start = MEMAllocFromAllocator(allocator, startSize);
    if (start == NULL) {
        return CNT_RESULT_ALLOC_FAILED;
    }
    result = ESP_ReadContentFile(file, start, startSize);
    if (result < 0) {
        MEMFreeToAllocator(allocator, start);
        return contentConvertErrorCode(result);
    }
    ARCInitHandle(start, &archive);
    memcpy(&handle->archive, &archive, sizeof(ARCHandle));
    handle->file = file;
    handle->allocator = allocator;
    return CNT_RESULT_OK;
}

// `path` can go on with other names
static BOOL isSame(const char* path, const char* name) {
    while (*name != '\0') {
        if (tolower(*path++) != tolower(*name++)) {
            return FALSE;
        }
    }
    if (*path == '/' || *path == '\0') {
        return TRUE;
    }
    return FALSE;
}

s32 contentConvertPathToEntrynumDVD(CNTHandleDVD* handle, const char* path) {
    const char* p;
    char* name;
    BOOL isDir;
    s32 length;
    s32 dir;
    u32 i;
    FSTEntry* fst;
    char* names;

    dir = handle->currentDir;
    fst = (FSTEntry*)DVDGetFSTLocation();
    names = (char*)&fst[DIR_NEXT(fst, ROOT_ENTRY)];
    while (TRUE) {
        if (*path == '\0') {
            return dir;
        } else if (*path == '/') {
            dir = handle->rootDir;
            path++;
            continue;
        } else if (*path == '.') {
            if (*(path + 1) == '.') {
                if (*(path + 2) == '/') {
                    if (dir == handle->rootDir) {
                        return -1;
                    }
                    dir = DIR_PARENT(fst, dir);
                    path += 3;
                    continue;
                } else if (*(path + 2) == '\0') {
                    return (s32)DIR_PARENT(fst, dir);
                }
            } else if (*(path + 1) == '/') {
                path += 2;
                continue;
            } else if (*(path + 1) == '\0') {
                return dir;
            }
        }

        for (p = path; *p != '\0' && *p != '/'; p++) {
        }
        isDir = (*p == '\0') ? FALSE : TRUE;
        length = (s32)(p - path);
        p = path;
        for (i = (u32)dir + 1; i < DIR_NEXT(fst, dir); i = ENTRY_IS_DIR(fst, i) ? DIR_NEXT(fst, i) : (i + 1)) {
        checkEntry:
            if (ENTRY_IS_DIR(fst, i) == FALSE && isDir == TRUE) {
                continue;
            }
            name = names + ENTRY_NAME_OFFSET(fst, i);
            // The files of a folder "." are in its parent too
            if (*name == '.' && *(name + 1) == '\0') {
                i++;
                goto checkEntry;
            }
            if (isSame(p, name) == TRUE) {
                goto nextName;
            }
        }
        return -1;

    nextName:
        if (!isDir) {
            return (s32)i;
        }
        dir = i;
        path += length + 1;
    }
}

s32 contentInitHandleDVD(s32 content, CNTHandleDVD* handle) {
    char path[PATH_LENGTH];
    s32 entry;

    sprintf(path, "/content%d", content);
    entry = DVDConvertPathToEntrynum(path);
    if (entry < 0) {
        OSReport("Warning: CNTInitHandle(): directory '%s' is not found under '/'\n", path);
        return CNT_RESULT_NOT_FOUND;
    }
    handle->index = (u32)content;
    handle->rootDir = entry;
    handle->currentDir = entry;
    return CNT_RESULT_OK;
}

s32 contentInitHandleTitleDVD(const char* title, s32 content, CNTHandleDVD* handle) {
    char path[PATH_LENGTH];
    s32 entry;

    sprintf(path, "/datatitle/%s/content%d", title, content);
    entry = DVDConvertPathToEntrynum(path);
    if (entry < 0) {
        OSReport("Warning: CNTInitHandleTitle(): directory '%s' is not found under '/'\n", path);
        return CNT_RESULT_NOT_FOUND;
    }
    handle->index = (u32)content;
    handle->rootDir = entry;
    handle->currentDir = entry;
    return CNT_RESULT_OK;
}

s32 contentOpenDVD(CNTHandleDVD* handle, const char* path, CNTFileInfoDVD* info) {
    s32 entry;

    entry = contentConvertPathToEntrynumDVD(handle, path);
    if (entry < 0) {
        char currentDir[PATH_LENGTH];
        contentGetCurrentDirDVD(handle, currentDir, sizeof(currentDir));
        OSReport("CNTOpen(): '%s' was not found under %s.\n", path, currentDir);
        return CNT_RESULT_NOT_FOUND;
    }
    if (!DVDFastOpen(entry, &info->file)) {
        return CNT_RESULT_NOT_FOUND;
    }
    info->readOffset = 0;
    return CNT_RESULT_OK;
}

static s32 contentConvertErrorCode(s32 error) {
    // Each error of the system, and then the one of this library
    s32 errors[] = {
        0, 0, -1001, -5063, -1002, -5063, -1003, -5063, -1004, -5063, -1005, -5063, -1006, -5063, -1007, -5063,
        -1008, -5063, -1009, -5063, -1010, -5063, -1011, -5063, -1012, -5063, -1013, -5063, -1014, -5063, -1015, -5063,
        -1016, -5000, -1017, -5009, -1018, -5063, -1019, -5063, -1020, -5063, -1021, -5063, -1022, -5063, -1023, -5063,
        -1024, -5008, -1025, -5009, -1026, -5010, -1027, -5063, -1028, -5009, -1029, -5010, -1030, -5063, -1031, -5063,
        -1032, -5063, -1033, -5063, -1034, -5063, -1035, -5063, -1036, -5063, -1037, -5063, -1038, -5063, 0, 0,
        -102, -5010, -103, -5011, -114, -5012, -105, -5063, -116, -5013, -101, -5009, -108, -5063, -109, -5000,
        -107, -5063, -106, -5009, -115, -5063, -104, -5063, -111, -5063, -117, -5063, -118, -5008, -119, -5127,
        -1, -5010, -2, -5063, -3, -5063, -4, -5009, -5, -5063, -6, -5009, -7, -5063, -8, -5008,
        -9, -5063, -10, -5063, -11, -5063, -12, -5012, -13, -5063, -14, -5063, -15, -5063, -16, -5063,
        -17, -5063, -18, -5063, -19, -5063, -20, -5063, -21, -5063, -22, -5008, -23, -5063,
    };
    int i = 0;

    if (error >= 0) {
        return error;
    }
    for (; i < (int)(sizeof(errors) / sizeof(errors[0])); i += 2) {
        if (error == errors[i]) {
            // The serious ones go to the log of the console
            if (error == -114 || error == -116 || error == -117 || error == -9 || error == -12) {
                char message[128] __attribute__((aligned(64)));
                sprintf(message, "ES error code: %d", error);
                NANDLoggingAddMessageAsync(NULL, message);
            }
            return errors[i + 1];
        }
    }

    OSReport("CAUTION!  Unexpected error code [%d] was found.\n", error);
    {
        char message[128] __attribute__((aligned(64)));
        sprintf(message, "ES unexpected error code: %d", error);
        NANDLoggingAddMessageAsync(NULL, message);
    }
    return CNT_RESULT_UNKNOWN;
}

static u32 myStrncpy(char* to, char* from, u32 length) {
    u32 i = length;

    while (i > 0 && *from != '\0') {
        *to++ = *from++;
        i--;
    }
    return length - i;
}

static u32 entryToPathDVD(CNTHandleDVD* handle, u32 entry, char* path, u32 length) {
    char* name;
    u32 position;
    FSTEntry* fst = (FSTEntry*)DVDGetFSTLocation();
    char* names = (char*)&fst[DIR_NEXT(fst, ROOT_ENTRY)];

    if (entry == handle->rootDir) {
        return 0;
    }
    name = names + ENTRY_NAME_OFFSET(fst, entry);
    position = entryToPathDVD(handle, DIR_PARENT(fst, entry), path, length);
    if (position == length) {
        return position;
    }
    path[position++] = '/';
    position += myStrncpy(path + position, name, length - position);
    return position;
}

static BOOL contentConvertEntrynumToPathDVD(CNTHandleDVD* handle, s32 entry, char* path, u32 length) {
    u32 position;
    FSTEntry* fst = (FSTEntry*)DVDGetFSTLocation();

    position = entryToPathDVD(handle, (u32)entry, path, length);
    if (position == length) {
        path[length - 1] = '\0';
        return FALSE;
    }
    if (ENTRY_IS_DIR(fst, entry)) {
        if (position == length - 1) {
            path[position] = '\0';
            return FALSE;
        }
        path[position++] = '/';
    }
    path[position] = '\0';
    return TRUE;
}

static BOOL contentGetCurrentDirDVD(CNTHandleDVD* handle, char* path, u32 length) {
    return contentConvertEntrynumToPathDVD(handle, handle->currentDir, path, length);
}

s32 CNTInitHandle(s32 content, CNTHandle* handle, MEMAllocator* allocator) {
    handle->type = CNT_TYPE_NAND;
    return contentInitHandleNAND(content, &handle->nand, allocator);
}

s32 CNTReleaseHandle(CNTHandle* handle) {
    switch (handle->type) {
    case CNT_TYPE_NAND:
        MEMFreeToAllocator(handle->nand.allocator, handle->nand.archive.archiveStart);
        return contentConvertErrorCode(ESP_CloseContentFile(handle->nand.file));
    case CNT_TYPE_DVD:
        return CNT_RESULT_OK;
    default:
        return CNT_RESULT_UNKNOWN;
    }
}

s32 CNTOpen(CNTHandle* handle, const char* path, CNTFileInfo* info) {
    s32 entry;
    ARCFileInfo file;

    switch (handle->type) {
    case CNT_TYPE_NAND:
        info->type = CNT_TYPE_NAND;
        entry = ARCConvertPathToEntrynum(&handle->nand.archive, path);
        if (entry < 0) {
            char currentDir[PATH_LENGTH];
            if (ARCGetCurrentDir(&handle->nand.archive, currentDir, sizeof(currentDir))) {
                if (strncmp(currentDir, "/./", 3) == 0) {
                    char* to = currentDir;
                    char* from = currentDir + 2;
                    while (*from != '\0') {
                        *to++ = *from++;
                    }
                    *to = '\0';
                }
            }
            OSReport("CNTOpen(): '%s' was not found under %s.\n", path, currentDir);
            return CNT_RESULT_NOT_FOUND;
        }
        if (!ARCFastOpen(&handle->nand.archive, entry, &file)) {
            return CNT_RESULT_NOT_FOUND;
        }
        info->nand.handle = &handle->nand;
        info->nand.startOffset = file.startOffset;
        info->nand.length = file.length;
        info->nand.readOffset = 0;
        return CNT_RESULT_OK;
    case CNT_TYPE_DVD:
        info->type = CNT_TYPE_DVD;
        return contentOpenDVD(&handle->dvd, path, &info->dvd);
    default:
        return CNT_RESULT_UNKNOWN;
    }
}

static s32 contentReadDVD(CNTFileInfoDVD* info, void* buffer, s32 length, s32 offset) {
    s32 result = DVDReadPrio(&info->file, buffer, length, offset + info->readOffset, 2);

    if (result < 0) {
        switch (result) {
        case -3:
            return CNT_RESULT_DVD_CANCELED;
        default:
            return CNT_RESULT_FATAL;
        }
    }
    return result;
}

s32 CNTReadAt(CNTFileInfo* info, void* buffer, s32 length, s32 offset) {
    s32 result;
    s32 position;

    switch (info->type) {
    case CNT_TYPE_NAND:
        position = info->nand.readOffset + offset;
        if (position < 0 || position > info->nand.length) {
            return CNT_RESULT_NOT_FOUND;
        }
        result = ESP_SeekContentFile(info->nand.handle->file, (s32)(info->nand.startOffset + position), 0);
        if (result < 0) {
            return contentConvertErrorCode(result);
        }
        return contentConvertErrorCode(ESP_ReadContentFile(info->nand.handle->file, buffer, (u32)length));
    case CNT_TYPE_DVD:
        return contentReadDVD(&info->dvd, buffer, length, offset);
    default:
        return CNT_RESULT_UNKNOWN;
    }
}

u32 CNTGetLength(CNTFileInfo* info) {
    switch (info->type) {
    case CNT_TYPE_NAND:
        return info->nand.length;
    case CNT_TYPE_DVD:
        return info->dvd.file.length;
    default:
        return 0;
    }
}

s32 CNTClose(CNTFileInfo* info) {
    switch (info->type) {
    case CNT_TYPE_NAND:
        return CNT_RESULT_OK;
    case CNT_TYPE_DVD:
        if (!DVDClose(&info->dvd.file)) {
            return CNT_RESULT_CLOSE_FAILED;
        }
        return CNT_RESULT_OK;
    default:
        return CNT_RESULT_UNKNOWN;
    }
}
