#ifndef REVOLUTION_FS_H
#define REVOLUTION_FS_H

#include "revolution/ios.h"

#ifdef __cplusplus
extern "C" {
#endif

#define ISFS_ERROR_OK 0
#define ISFS_ERROR_INVALID -101
#define ISFS_ERROR_ACCESS -102
#define ISFS_ERROR_CORRUPT -103
#define ISFS_ERROR_NOTREADY -104
#define ISFS_ERROR_EXISTS -105
#define ISFS_ERROR_NOEXISTS -106
#define ISFS_ERROR_MAXFILES -107
#define ISFS_ERROR_MAXBLOCKS -108
#define ISFS_ERROR_MAXFD -109
#define ISFS_ERROR_MAXDEPTH -110
#define ISFS_ERROR_OPENFD -111
#define ISFS_ERROR_BADBLOCK -112
#define ISFS_ERROR_ECC -113
#define ISFS_ERROR_ECC_CRIT -114
#define ISFS_ERROR_NOTEMPTY -115
#define ISFS_ERROR_HMAC -116
#define ISFS_ERROR_UNKNOWN -117
#define ISFS_ERROR_BUSY -118
#define ISFS_ERROR_SHUTDOWN -119

#define ISFS_SEEK_SET 0
#define ISFS_SEEK_CUR 1
#define ISFS_SEEK_END 2

#define ISFS_MAX_NAME 12

typedef s32 ISFSError;
typedef void (*ISFSCallback)(ISFSError result, void* arg);

typedef struct ISFSStats {
    u32 blockSize;
    u32 freeBlocks;
    u32 usedBlocks;
    u32 badBlocks;
    u32 reservedBlocks;
    u32 freeInodes;
    u32 usedInodes;
} ISFSStats;

typedef struct ISFSFileStats {
    u32 size;
    u32 offset;
} ISFSFileStats;

ISFSError ISFS_OpenLib(void);
ISFSError ISFS_ShutdownAsync(ISFSCallback callback, void* arg);

ISFSError ISFS_CreateFile(const u8* path, u32 attr, u32 owner, u32 group, u32 others);
ISFSError ISFS_CreateFileAsync(const u8* path, u32 attr, u32 owner, u32 group, u32 others, ISFSCallback callback,
                               void* arg);
ISFSError ISFS_CreateDir(const u8* path, u32 attr, u32 owner, u32 group, u32 others);
ISFSError ISFS_CreateDirAsync(const u8* path, u32 attr, u32 owner, u32 group, u32 others, ISFSCallback callback,
                              void* arg);
ISFSError ISFS_Delete(const u8* path);
ISFSError ISFS_DeleteAsync(const u8* path, ISFSCallback callback, void* arg);
ISFSError ISFS_Rename(const u8* from, const u8* to);
ISFSError ISFS_RenameAsync(const u8* from, const u8* to, ISFSCallback callback, void* arg);
ISFSError ISFS_ReadDir(const u8* path, u8* names, u32* count);
ISFSError ISFS_ReadDirAsync(const u8* path, u8* names, u32* count, ISFSCallback callback, void* arg);
ISFSError ISFS_GetAttr(const u8* path, u32* ownerId, u16* groupId, u32* attr, u32* owner, u32* group, u32* others);
ISFSError ISFS_GetAttrAsync(const u8* path, u32* ownerId, u16* groupId, u32* attr, u32* owner, u32* group, u32* others,
                            ISFSCallback callback, void* arg);
ISFSError ISFS_GetUsage(const u8* path, u32* blocks, u32* inodes);
ISFSError ISFS_GetUsageAsync(const u8* path, u32* blocks, u32* inodes, ISFSCallback callback, void* arg);

IOSFd ISFS_Open(const u8* path, u32 access);
ISFSError ISFS_OpenAsync(const u8* path, u32 access, ISFSCallback callback, void* arg);
ISFSError ISFS_Close(IOSFd fd);
ISFSError ISFS_CloseAsync(IOSFd fd, ISFSCallback callback, void* arg);
ISFSError ISFS_Read(IOSFd fd, u8* buf, u32 length);
ISFSError ISFS_ReadAsync(IOSFd fd, u8* buf, u32 length, ISFSCallback callback, void* arg);
ISFSError ISFS_Write(IOSFd fd, const u8* buf, u32 length);
ISFSError ISFS_WriteAsync(IOSFd fd, const u8* buf, u32 length, ISFSCallback callback, void* arg);
ISFSError ISFS_Seek(IOSFd fd, s32 offset, u32 whence);
ISFSError ISFS_SeekAsync(IOSFd fd, s32 offset, u32 whence, ISFSCallback callback, void* arg);
ISFSError ISFS_GetFileStats(IOSFd fd, ISFSFileStats* stats);
ISFSError ISFS_GetFileStatsAsync(IOSFd fd, ISFSFileStats* stats, ISFSCallback callback, void* arg);

#ifdef __cplusplus
}
#endif

#endif
