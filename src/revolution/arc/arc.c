#include "ctype.h"
#include "revolution/arc.h"
#include "revolution/os/OSError.h"

#define SOURCE_FILE "arc.c"

#define FST_DIR_MASK 0xFF000000
#define FST_NAME_MASK 0x00FFFFFF

#define ARC_MAX_PATH 128

// Same table as on a disc. For a directory, the second word is the parent and the third is the entry after its last
// child; for a file, they are the position and the length.
typedef struct FSTEntry {
    u32 typeAndNameOffset;
    u32 parentOrPosition;
    u32 nextEntryOrLength;
} FSTEntry;

#define ENTRY_IS_DIR(fst, i) ((((fst)[i].typeAndNameOffset & FST_DIR_MASK) == 0) ? FALSE : TRUE)
#define ENTRY_NAME(handle, fst, i) ((handle)->nameStart + ((fst)[i].typeAndNameOffset & FST_NAME_MASK))

BOOL ARCInitHandle(void* archive, ARCHandle* handle) {
    ARCHeader* header = (ARCHeader*)archive;
    FSTEntry* fst;

    if (header->magic != ARC_MAGIC) {
        OSPanic(SOURCE_FILE, 74, "ARCInitHandle: bad archive format");
    }

    handle->archiveStart = archive;
    fst = (FSTEntry*)((u32)archive + header->fstOffset);
    handle->fstStart = fst;
    handle->dataStart = (void*)((u32)archive + header->dataOffset);

    // The first entry is the root directory, and the names follow the last one
    handle->entryCount = fst[0].nextEntryOrLength;
    handle->nameStart = (char*)&fst[handle->entryCount];
    handle->fstSize = (u32)header->fstSize;
    handle->currentDir = 0;
    return TRUE;
}

BOOL ARCOpen(ARCHandle* handle, const char* path, ARCFileInfo* info) {
    s32 entryNum;
    char currentDir[ARC_MAX_PATH];
    FSTEntry* fst = (FSTEntry*)handle->fstStart;

    entryNum = ARCConvertPathToEntrynum(handle, path);
    if (entryNum < 0) {
        ARCGetCurrentDir(handle, currentDir, sizeof(currentDir));
        OSReport("Warning: ARCOpen(): file '%s' was not found under %s in the archive.\n", path, currentDir);
        return FALSE;
    }
    if (entryNum < 0 || ENTRY_IS_DIR(fst, entryNum)) {
        return FALSE;
    }

    info->handle = handle;
    info->startOffset = fst[entryNum].parentOrPosition;
    info->length = fst[entryNum].nextEntryOrLength;
    return TRUE;
}

BOOL ARCFastOpen(ARCHandle* handle, s32 entryNum, ARCFileInfo* info) {
    FSTEntry* fst = (FSTEntry*)handle->fstStart;

    if (entryNum < 0 || entryNum >= handle->entryCount || ENTRY_IS_DIR(fst, entryNum)) {
        return FALSE;
    }

    info->handle = handle;
    info->startOffset = fst[entryNum].parentOrPosition;
    info->length = fst[entryNum].nextEntryOrLength;
    return TRUE;
}

// Compares the first part of a path with an entry name, ignoring case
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

s32 ARCConvertPathToEntrynum(ARCHandle* handle, const char* path) {
    const char* end;
    char* name;
    BOOL wantsDir;
    s32 length;
    u32 dir;
    u32 i;
    FSTEntry* fst;

    dir = handle->currentDir;
    fst = (FSTEntry*)handle->fstStart;

    while (TRUE) {
        if (*path == '\0') {
            return (s32)dir;
        } else if (*path == '/') {
            dir = 0;
            path++;
            continue;
        } else if (*path == '.') {
            if (path[1] == '.') {
                if (path[2] == '/') {
                    dir = fst[dir].parentOrPosition;
                    path += 3;
                    continue;
                } else if (path[2] == '\0') {
                    return (s32)fst[dir].parentOrPosition;
                }
            } else if (path[1] == '/') {
                path += 2;
                continue;
            } else if (path[1] == '\0') {
                return (s32)dir;
            }
        }

        for (end = path; *end != '\0' && *end != '/'; end++) {}

        // Only a directory can have something after it
        wantsDir = (*end == '\0') ? FALSE : TRUE;
        length = (s32)(end - path);
        end = path;

        // Goes over the children of the directory, jumping over what is inside each subdirectory
        for (i = dir + 1; i < fst[dir].nextEntryOrLength;
             i = ENTRY_IS_DIR(fst, i) ? fst[i].nextEntryOrLength : (i + 1)) {
        check:
            if (ENTRY_IS_DIR(fst, i) == FALSE && wantsDir == TRUE) {
                continue;
            }

            name = ENTRY_NAME(handle, fst, i);

            // Some archives have a "." directory at the top: its children count as children of the root
            if (name[0] == '.' && name[1] == '\0') {
                i++;
                goto check;
            }

            if (isSame(end, name) == TRUE) {
                goto found;
            }
        }
        return -1;

    found:
        if (!wantsDir) {
            return (s32)i;
        }
        dir = i;
        path += length + 1;
    }
}

// Copies a name without the terminator and returns how many characters fit
static u32 copyName(char* dst, char* src, u32 maxLength) {
    u32 left = maxLength;

    while (left > 0 && *src != '\0') {
        *dst++ = *src++;
        left--;
    }
    return maxLength - left;
}

static u32 entryToPath(ARCHandle* handle, u32 entryNum, char* path, u32 maxLength) {
    char* name;
    u32 length;
    FSTEntry* fst = (FSTEntry*)handle->fstStart;

    if (entryNum == 0) {
        return 0;
    }

    name = ENTRY_NAME(handle, fst, entryNum);
    length = entryToPath(handle, fst[entryNum].parentOrPosition, path, maxLength);
    if (length == maxLength) {
        return length;
    }

    path[length++] = '/';
    length += copyName(path + length, name, maxLength - length);
    return length;
}

static BOOL convertEntrynumToPath(ARCHandle* handle, s32 entryNum, char* path, u32 maxLength) {
    u32 length;
    FSTEntry* fst = (FSTEntry*)handle->fstStart;

    length = entryToPath(handle, (u32)entryNum, path, maxLength);
    if (length == maxLength) {
        path[maxLength - 1] = '\0';
        return FALSE;
    }

    if (ENTRY_IS_DIR(fst, entryNum)) {
        if (length == maxLength - 1) {
            path[length] = '\0';
            return FALSE;
        }
        path[length++] = '/';
    }

    path[length] = '\0';
    return TRUE;
}

BOOL ARCGetCurrentDir(ARCHandle* handle, char* path, u32 maxLength) {
    return convertEntrynumToPath(handle, (s32)handle->currentDir, path, maxLength);
}

void* ARCGetStartAddrInMem(ARCFileInfo* info) {
    ARCHandle* handle = info->handle;

    return (void*)((u32)handle->archiveStart + info->startOffset);
}

u32 ARCGetLength(ARCFileInfo* info) {
    return info->length;
}

BOOL ARCClose(ARCFileInfo* info) {
    return TRUE;
}

BOOL ARCChangeDir(ARCHandle* handle, const char* path) {
    s32 entryNum;
    FSTEntry* fst;

    entryNum = ARCConvertPathToEntrynum(handle, path);
    fst = (FSTEntry*)handle->fstStart;
    if (entryNum < 0 || ENTRY_IS_DIR(fst, entryNum) == FALSE) {
        return FALSE;
    }

    handle->currentDir = (u32)entryNum;
    return TRUE;
}

BOOL ARCOpenDir(ARCHandle* handle, const char* path, ARCDir* dir) {
    s32 entryNum;
    FSTEntry* fst;

    entryNum = ARCConvertPathToEntrynum(handle, path);
    fst = (FSTEntry*)handle->fstStart;
    if (entryNum < 0 || ENTRY_IS_DIR(fst, entryNum) == FALSE) {
        return FALSE;
    }

    dir->handle = handle;
    dir->entryNum = (u32)entryNum;
    dir->location = (u32)entryNum + 1;
    dir->end = fst[entryNum].nextEntryOrLength;
    return TRUE;
}

BOOL ARCReadDir(ARCDir* dir, ARCDirEntry* entry) {
    u32 location;
    FSTEntry* fst;
    ARCHandle* handle;

    handle = dir->handle;
    fst = (FSTEntry*)handle->fstStart;
    location = dir->location;

retry:
    if (location <= dir->entryNum || dir->end <= location) {
        return FALSE;
    }

    entry->handle = handle;
    entry->entryNum = location;
    entry->isDir = ENTRY_IS_DIR(fst, location);
    entry->name = ENTRY_NAME(handle, fst, location);
    if (entry->name[0] == '.' && entry->name[1] == '\0') {
        location++;
        goto retry;
    }

    dir->location = ENTRY_IS_DIR(fst, location) ? fst[location].nextEntryOrLength : (location + 1);
    return TRUE;
}

BOOL ARCCloseDir(ARCDir* dir) {
    return TRUE;
}
