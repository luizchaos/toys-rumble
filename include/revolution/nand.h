#ifndef REVOLUTION_NAND_H
#define REVOLUTION_NAND_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define NAND_RESULT_OK 0
#define NAND_RESULT_BUSY -3
#define NAND_RESULT_EXISTS -6
#define NAND_RESULT_MAXFILES -8
#define NAND_RESULT_NOTREADY -10
#define NAND_RESULT_NOEXISTS -12

#define NAND_ACCESS_READ 1
#define NAND_ACCESS_WRITE 2
#define NAND_ACCESS_RW 3

#define NAND_SEEK_SET 0

#define NAND_PERM_ALL 0x3F

#define NAND_TYPE_FILE 1
#define NAND_TYPE_DIR 2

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

typedef struct NANDCommandBlock NANDCommandBlock;
typedef void (*NANDCallback)(s32 result, NANDCommandBlock* block);

struct NANDCommandBlock {
    void* userData;
    NANDCallback callback;
    u8 reserved[0xB4];
};

s32 NANDInit(void);
s32 NANDOpen(const char* path, NANDFileInfo* info, u8 accType);
s32 NANDPrivateOpen(const char* path, NANDFileInfo* info, u8 accType);
s32 NANDClose(NANDFileInfo* info);
s32 NANDRead(NANDFileInfo* info, void* buf, u32 length);
s32 NANDWrite(NANDFileInfo* info, const void* buf, u32 length);
s32 NANDOpenAsync(const char* path, NANDFileInfo* info, u8 accType, NANDCallback callback, NANDCommandBlock* block);
s32 NANDCloseAsync(NANDFileInfo* info, NANDCallback callback, NANDCommandBlock* block);
s32 NANDReadAsync(NANDFileInfo* info, void* buf, u32 length, NANDCallback callback, NANDCommandBlock* block);
s32 NANDWriteAsync(NANDFileInfo* info, const void* buf, u32 length, NANDCallback callback, NANDCommandBlock* block);
s32 NANDSeekAsync(NANDFileInfo* info, s32 offset, s32 whence, NANDCallback callback, NANDCommandBlock* block);
s32 NANDDelete(const char* path);
s32 NANDPrivateDelete(const char* path);
s32 NANDPrivateCreate(const char* path, u8 perm, u8 attr);
s32 NANDPrivateGetStatus(const char* path, NANDStatus* stat);
s32 NANDPrivateOpenAsync(const char* path, NANDFileInfo* info, u8 accType, NANDCallback callback,
                         NANDCommandBlock* block);
s32 NANDPrivateCreateAsync(const char* path, u8 perm, u8 attr, NANDCallback callback, NANDCommandBlock* block);
s32 NANDPrivateCreateDirAsync(const char* path, u8 perm, u8 attr, NANDCallback callback, NANDCommandBlock* block);
s32 NANDPrivateDeleteAsync(const char* path, NANDCallback callback, NANDCommandBlock* block);
s32 NANDPrivateGetTypeAsync(const char* path, u8* type, NANDCallback callback, NANDCommandBlock* block);
s32 NANDPrivateGetStatusAsync(const char* path, NANDStatus* stat, NANDCallback callback, NANDCommandBlock* block);

#ifdef __cplusplus
}
#endif

#endif
