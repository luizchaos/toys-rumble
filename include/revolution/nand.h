#ifndef REVOLUTION_NAND_H
#define REVOLUTION_NAND_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define NAND_RESULT_OK 0
#define NAND_RESULT_NOEXISTS -12

#define NAND_ACCESS_READ 1
#define NAND_ACCESS_WRITE 2

typedef struct NANDFileInfo {
    s32 fileDescriptor;
    s32 origFd;
    char origPath[64];
    char tmpPath[64];
    u8 accType;
    u8 stage;
    u8 mark;
} NANDFileInfo;

typedef struct NANDStatus {
    u32 ownerId;
    u16 groupId;
    u8 attribute;
    u8 permission;
} NANDStatus;

s32 NANDOpen(const char* path, NANDFileInfo* info, u8 accType);
s32 NANDPrivateOpen(const char* path, NANDFileInfo* info, u8 accType);
s32 NANDClose(NANDFileInfo* info);
s32 NANDRead(NANDFileInfo* info, void* buf, u32 length);
s32 NANDWrite(NANDFileInfo* info, const void* buf, u32 length);
s32 NANDDelete(const char* path);
s32 NANDPrivateDelete(const char* path);
s32 NANDPrivateCreate(const char* path, u8 perm, u8 attr);
s32 NANDPrivateGetStatus(const char* path, NANDStatus* stat);

#ifdef __cplusplus
}
#endif

#endif
