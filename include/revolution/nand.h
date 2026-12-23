#ifndef REVOLUTION_NAND_H
#define REVOLUTION_NAND_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define NAND_RESULT_OK 0
#define NAND_RESULT_ACCESS -1
#define NAND_RESULT_ALLOC_FAILED -2
#define NAND_RESULT_BUSY -3
#define NAND_RESULT_CORRUPT -4
#define NAND_RESULT_ECC_CRIT -5
#define NAND_RESULT_EXISTS -6
#define NAND_RESULT_INVALID -8
#define NAND_RESULT_MAXBLOCKS -9
#define NAND_RESULT_MAXFD -10
#define NAND_RESULT_MAXFILES -11
#define NAND_RESULT_NOEXISTS -12
#define NAND_RESULT_NOTEMPTY -13
#define NAND_RESULT_OPENFD -14
#define NAND_RESULT_AUTHENTICATION -15
#define NAND_RESULT_MAXDEPTH -16
#define NAND_RESULT_UNKNOWN -64
#define NAND_RESULT_FATAL_ERROR -128

#define NAND_ACCESS_READ 1
#define NAND_ACCESS_WRITE 2
#define NAND_ACCESS_RW 3

#define NAND_SEEK_SET 0
#define NAND_SEEK_CUR 1
#define NAND_SEEK_END 2

#define NAND_PERM_OWNER_READ 0x10
#define NAND_PERM_OWNER_WRITE 0x20
#define NAND_PERM_GROUP_READ 0x04
#define NAND_PERM_GROUP_WRITE 0x08
#define NAND_PERM_OTHERS_READ 0x01
#define NAND_PERM_OTHERS_WRITE 0x02
#define NAND_PERM_ALL 0x3F

#define NAND_TYPE_FILE 1
#define NAND_TYPE_DIR 2

#define NAND_MAX_PATH 64

// Answers of NANDCheckAsync
#define NAND_CHECK_HOME_NO_SPACE 0x01
#define NAND_CHECK_HOME_NO_INODES 0x02
#define NAND_CHECK_USER_NO_SPACE 0x04
#define NAND_CHECK_USER_NO_INODES 0x08

#define NAND_BANNER_MAGIC 0x5749424E // "WIBN"
#define NAND_BANNER_TITLE_LENGTH 32

typedef struct NANDFileInfo {
    s32 fileDescriptor;
    s32 origFd;
    char origPath[NAND_MAX_PATH];
    char tmpPath[NAND_MAX_PATH];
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
    void* fileInfo;
    void* bytes;
    void* inodes;
    void* status;
    u32 ownerId;
    u16 groupId;
    u8 nextStage;
    u32 attr;
    u32 owner;
    u32 group;
    u32 others;
    u32 count;
    char absPath[NAND_MAX_PATH];
    u32* length;
    u32* pos;
    int state;
    void* copyBuf;
    u32 copyBufLength;
    u8* type;
    u32 uniqueNumber;
    u32 requiredBlocks;
    u32 requiredInodes;
    u32* answer;
    u32 homeBlocks;
    u32 homeInodes;
    u32 userBlocks;
    u32 userInodes;
    u32 workBlocks;
    u32 workInodes;
    const char** dir;
    BOOL simpleFlag;
};

typedef struct NANDBanner {
    u32 magic;
    u32 flags;
    u16 iconSpeed;
    u8 reserved[22];
    u16 title[2][NAND_BANNER_TITLE_LENGTH];
    u8 bannerTexture[192 * 64 * 2];
    u8 iconTexture[8][48 * 48 * 2];
} NANDBanner;

s32 NANDInit(void);
s32 NANDCreate(const char* path, u8 perm, u8 attr);
s32 NANDCreateAsync(const char* path, u8 perm, u8 attr, NANDCallback callback, NANDCommandBlock* block);
s32 NANDDelete(const char* path);
s32 NANDDeleteAsync(const char* path, NANDCallback callback, NANDCommandBlock* block);
s32 NANDOpen(const char* path, NANDFileInfo* info, const u8 accType);
s32 NANDOpenAsync(const char* path, NANDFileInfo* info, const u8 accType, NANDCallback callback,
                  NANDCommandBlock* block);
s32 NANDClose(NANDFileInfo* info);
s32 NANDCloseAsync(NANDFileInfo* info, NANDCallback callback, NANDCommandBlock* block);
s32 NANDRead(NANDFileInfo* info, void* buf, u32 length);
s32 NANDReadAsync(NANDFileInfo* info, void* buf, u32 length, NANDCallback callback, NANDCommandBlock* block);
s32 NANDWrite(NANDFileInfo* info, const void* buf, u32 length);
s32 NANDWriteAsync(NANDFileInfo* info, const void* buf, u32 length, NANDCallback callback, NANDCommandBlock* block);
s32 NANDSeek(NANDFileInfo* info, s32 offset, s32 whence);
s32 NANDSeekAsync(NANDFileInfo* info, s32 offset, s32 whence, NANDCallback callback, NANDCommandBlock* block);
s32 NANDTell(NANDFileInfo* info, u32* pos);
s32 NANDGetLength(NANDFileInfo* info, u32* length);
s32 NANDGetStatus(const char* path, NANDStatus* stat);
s32 NANDCreateDir(const char* path, u8 perm, u8 attr);
s32 NANDCreateDirAsync(const char* path, u8 perm, u8 attr, NANDCallback callback, NANDCommandBlock* block);
s32 NANDMoveAsync(const char* path, const char* destDir, NANDCallback callback, NANDCommandBlock* block);
s32 NANDChangeDir(const char* path);
s32 NANDGetCurrentDir(char* path);
s32 NANDGetHomeDir(char* path);
s32 NANDGetHomeDirUsageAsync(u32* blocks, u32* inodes, NANDCallback callback, NANDCommandBlock* block);
s32 NANDCheckAsync(u32 blocks, u32 inodes, u32* answer, NANDCallback callback, NANDCommandBlock* block);
void NANDInitBanner(NANDBanner* banner, const u32 flags, const u16* title, const u16* comment);

// These accept paths under /shared2, which the functions above refuse
s32 NANDPrivateCreate(const char* path, u8 perm, u8 attr);
s32 NANDPrivateCreateAsync(const char* path, u8 perm, u8 attr, NANDCallback callback, NANDCommandBlock* block);
s32 NANDPrivateCreateDirAsync(const char* path, u8 perm, u8 attr, NANDCallback callback, NANDCommandBlock* block);
s32 NANDPrivateDelete(const char* path);
s32 NANDPrivateDeleteAsync(const char* path, NANDCallback callback, NANDCommandBlock* block);
s32 NANDPrivateOpen(const char* path, NANDFileInfo* info, const u8 accType);
s32 NANDPrivateOpenAsync(const char* path, NANDFileInfo* info, const u8 accType, NANDCallback callback,
                         NANDCommandBlock* block);
s32 NANDPrivateGetTypeAsync(const char* path, u8* type, NANDCallback callback, NANDCommandBlock* block);
s32 NANDPrivateGetStatus(const char* path, NANDStatus* stat);
s32 NANDPrivateGetStatusAsync(const char* path, NANDStatus* stat, NANDCallback callback, NANDCommandBlock* block);

s32 NANDSecretGetUsage(const char* path, u32* blocks, u32* inodes);

#ifdef __cplusplus
}
#endif

#endif
