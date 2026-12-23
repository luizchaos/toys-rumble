#ifndef REVOLUTION_IPC_H
#define REVOLUTION_IPC_H

#include "revolution/ios.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef s32 IOSHeapId;

void IPCInit(void);
void IPCReInit(void);
u32 IPCReadReg(u32 index);
void IPCWriteReg(u32 index, u32 value);
void* IPCGetBufferHi(void);
void* IPCGetBufferLo(void);
void IPCSetBufferLo(void* lo);

IOSError IPCCltInit(void);
IOSError IPCCltReInit(void);

IOSHeapId iosCreateHeap(void* base, u32 size);
void* iosAlloc(IOSHeapId id, u32 size);
void* iosAllocAligned(IOSHeapId id, u32 size, u32 alignment);
IOSError iosFree(IOSHeapId id, void* ptr);

s32 IPCGetQueueStatus(u32 index);
void IPCiProfInit(void);
void IPCiProfQueueReq(void* request, s32 fd);
void IPCiProfAck(void);
void IPCiProfReply(void* request, s32 fd);

// Defined by the IPC client, not by the C library.
u32 strnlen(const u8* str, u32 max);

#ifdef __cplusplus
}
#endif

#endif
