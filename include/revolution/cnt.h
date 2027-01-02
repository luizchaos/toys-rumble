#ifndef REVOLUTION_CNT_H
#define REVOLUTION_CNT_H

#include "revolution/arc.h"
#include "revolution/dvd.h"
#include "revolution/mem.h"
#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

// The contents of a channel are archives with files. In development, they can be folders of a disc.

#define CNT_TYPE_NAND 1
#define CNT_TYPE_DVD 2

#define CNT_RESULT_OK 0
#define CNT_RESULT_ALLOC_FAILED -5001
#define CNT_RESULT_FATAL -5003
#define CNT_RESULT_CLOSE_FAILED -5005
#define CNT_RESULT_NOT_FOUND -5009
#define CNT_RESULT_CORRUPT -5011
#define CNT_RESULT_ECC_CRIT -5012
#define CNT_RESULT_AUTHENTICATION -5013
#define CNT_RESULT_DVD_CANCELED -5014
#define CNT_RESULT_UNKNOWN -5063

typedef struct CNTHandleNAND {
    ARCHandle archive;
    s32 file;
    MEMAllocator* allocator;
} CNTHandleNAND;

typedef struct CNTHandleDVD {
    u32 index;
    s32 rootDir;
    s32 currentDir;
    u8 reserved[24];
} CNTHandleDVD;

typedef struct CNTHandle {
    union {
        CNTHandleNAND nand;
        CNTHandleDVD dvd;
    };
    u8 type;
} CNTHandle;

typedef struct CNTFileInfoNAND {
    CNTHandleNAND* handle;
    u32 startOffset;
    u32 length;
    s32 readOffset;
} CNTFileInfoNAND;

typedef struct CNTFileInfoDVD {
    DVDFileInfo file;
    s32 readOffset;
} CNTFileInfoDVD;

typedef struct CNTFileInfo {
    union {
        CNTFileInfoNAND nand;
        CNTFileInfoDVD dvd;
    };
    u8 type;
} CNTFileInfo;

void CNTInit(void);
s32 CNTShutdown(void);

s32 CNTInitHandle(s32 content, CNTHandle* handle, MEMAllocator* allocator);
s32 CNTReleaseHandle(CNTHandle* handle);

s32 CNTOpen(CNTHandle* handle, const char* path, CNTFileInfo* info);
s32 CNTReadAt(CNTFileInfo* info, void* buffer, s32 length, s32 offset); // The bytes read, or an error
u32 CNTGetLength(CNTFileInfo* info);
s32 CNTClose(CNTFileInfo* info);

#ifdef __cplusplus
}
#endif

#endif
