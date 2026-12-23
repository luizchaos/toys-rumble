#ifndef REVOLUTION_IOS_H
#define REVOLUTION_IOS_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define IOS_OPEN_NONE 0
#define IOS_OPEN_READ 1
#define IOS_OPEN_WRITE 2

#define IOS_ERROR_OK 0
#define IOS_ERROR_ACCESS -1
#define IOS_ERROR_EXISTS -2
#define IOS_ERROR_INTR -3
#define IOS_ERROR_INVALID -4
#define IOS_ERROR_MAX -5
#define IOS_ERROR_NOEXISTS -6
#define IOS_ERROR_QEMPTY -7
#define IOS_ERROR_QFULL -8
#define IOS_ERROR_UNKNOWN -9
#define IOS_ERROR_NOTREADY -10
#define IOS_ERROR_ECC -11
#define IOS_ERROR_ECC_CRIT -12
#define IOS_ERROR_BADBLOCK -13
#define IOS_ERROR_INVALID_OBJTYPE -14
#define IOS_ERROR_INVALID_RNG -15
#define IOS_ERROR_INVALID_FLAG -16
#define IOS_ERROR_INVALID_FORMAT -17
#define IOS_ERROR_INVALID_VERSION -18
#define IOS_ERROR_INVALID_SIGNER -19
#define IOS_ERROR_FAIL_CHECKVALUE -20
#define IOS_ERROR_FAIL_INTERNAL -21
#define IOS_ERROR_FAIL_ALLOC -22
#define IOS_ERROR_INVALID_SIZE -23

typedef s32 IOSFd;
typedef s32 IOSError;
typedef IOSError (*IOSIpcCallback)(IOSError result, void* arg);

typedef struct IOSIoVector {
    void* base;
    u32 length;
} IOSIoVector;

IOSFd IOS_Open(const char* path, u32 flags);
IOSError IOS_OpenAsync(const char* path, u32 flags, IOSIpcCallback callback, void* arg);
IOSError IOS_Close(IOSFd fd);
IOSError IOS_CloseAsync(IOSFd fd, IOSIpcCallback callback, void* arg);
IOSError IOS_Read(IOSFd fd, void* buf, u32 length);
IOSError IOS_ReadAsync(IOSFd fd, void* buf, u32 length, IOSIpcCallback callback, void* arg);
IOSError IOS_Write(IOSFd fd, void* buf, u32 length);
IOSError IOS_WriteAsync(IOSFd fd, void* buf, u32 length, IOSIpcCallback callback, void* arg);
IOSError IOS_Seek(IOSFd fd, s32 offset, u32 whence);
IOSError IOS_SeekAsync(IOSFd fd, s32 offset, u32 whence, IOSIpcCallback callback, void* arg);
IOSError IOS_Ioctl(IOSFd fd, s32 command, void* in, u32 inSize, void* out, u32 outSize);
IOSError IOS_IoctlAsync(IOSFd fd, s32 command, void* in, u32 inSize, void* out, u32 outSize, IOSIpcCallback callback,
                        void* arg);
IOSError IOS_Ioctlv(IOSFd fd, s32 command, u32 inCount, u32 outCount, IOSIoVector* vectors);
IOSError IOS_IoctlvAsync(IOSFd fd, s32 command, u32 inCount, u32 outCount, IOSIoVector* vectors,
                         IOSIpcCallback callback, void* arg);
IOSError IOS_IoctlvReboot(IOSFd fd, s32 command, u32 inCount, u32 outCount, IOSIoVector* vectors);

#ifdef __cplusplus
}
#endif

#endif
