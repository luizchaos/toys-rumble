#ifndef REVOLUTION_IOS_H
#define REVOLUTION_IOS_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define IOS_OPEN_NONE 0
#define IOS_OPEN_READ 1
#define IOS_OPEN_WRITE 2

typedef s32 IOSFd;
typedef s32 IOSError;
typedef IOSError (*IOSIpcCallback)(IOSError result, void* arg);

IOSFd IOS_Open(const char* path, u32 flags);
IOSError IOS_Close(IOSFd fd);
IOSError IOS_Ioctl(IOSFd fd, s32 command, void* in, u32 inSize, void* out, u32 outSize);
IOSError IOS_IoctlAsync(IOSFd fd, s32 command, void* in, u32 inSize, void* out, u32 outSize, IOSIpcCallback callback,
                        void* arg);

#ifdef __cplusplus
}
#endif

#endif
