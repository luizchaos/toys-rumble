#ifndef REVOLUTION_ARC_H
#define REVOLUTION_ARC_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define ARC_MAGIC 0x55AA382D

// Start of an archive file. The offsets count from the header itself.
typedef struct ARCHeader {
    u32 magic;
    s32 fstOffset;
    s32 fstSize;
    s32 dataOffset;
    s32 reserved[4];
} ARCHeader;

typedef struct ARCHandle {
    void* archiveStart;
    void* fstStart;
    void* dataStart;
    u32 entryCount;
    char* nameStart;
    u32 fstSize;
    u32 currentDir;
} ARCHandle;

typedef struct ARCFileInfo {
    ARCHandle* handle;
    u32 startOffset;
    u32 length;
} ARCFileInfo;

// Position inside a directory: the entries go from `entryNum + 1` up to `end`, exclusive
typedef struct ARCDir {
    ARCHandle* handle;
    u32 entryNum;
    u32 location;
    u32 end;
} ARCDir;

typedef struct ARCDirEntry {
    ARCHandle* handle;
    u32 entryNum;
    BOOL isDir;
    char* name;
} ARCDirEntry;

BOOL ARCInitHandle(void* archive, ARCHandle* handle);
BOOL ARCOpen(ARCHandle* handle, const char* path, ARCFileInfo* info);
BOOL ARCFastOpen(ARCHandle* handle, s32 entryNum, ARCFileInfo* info);
s32 ARCConvertPathToEntrynum(ARCHandle* handle, const char* path);
BOOL ARCGetCurrentDir(ARCHandle* handle, char* path, u32 maxLength);
void* ARCGetStartAddrInMem(ARCFileInfo* info);
u32 ARCGetLength(ARCFileInfo* info);
BOOL ARCClose(ARCFileInfo* info);
BOOL ARCChangeDir(ARCHandle* handle, const char* path);
BOOL ARCOpenDir(ARCHandle* handle, const char* path, ARCDir* dir);
BOOL ARCReadDir(ARCDir* dir, ARCDirEntry* entry);
BOOL ARCCloseDir(ARCDir* dir);

#ifdef __cplusplus
}
#endif

#endif
