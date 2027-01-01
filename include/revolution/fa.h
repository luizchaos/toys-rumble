#ifndef REVOLUTION_FA_H
#define REVOLUTION_FA_H

#include <types.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct PF_FILE PF_FILE;
typedef struct PF_DIR PF_DIR;
typedef struct PF_DTA PF_DTA;
typedef struct PF_DIRENT PF_DIRENT;
typedef struct PF_STAT PF_STAT;
typedef struct PF_INFO PF_INFO;
typedef struct PF_DEV_INF PF_DEV_INF;
typedef struct PF_VOL_INF PF_VOL_INF;
typedef struct PF_VOL_CFG PF_VOL_CFG;
typedef struct PF_CLUSTER_LINK PF_CLUSTER_LINK;
typedef struct PF_CHARCODE PF_CHARCODE;
typedef struct PF_TAIL_BUF PF_TAIL_BUF;

int PFAPI_convertError(int err);
int PFAPI_convertDriverError(int err);
int PFAPI_convertReturnValue(int err);
int PFAPI_convertReturnValue4feof(int err);
int PFAPI_convertReturnValue4unmount(int err);

int PFFILE_fadjust(PF_FILE* file);
int PFFILE_fappend(PF_FILE* file, u32 count, u32* appended);
int PFFILE_fclose(PF_FILE* file);
int PFFILE_feof(PF_FILE* file);
int PFFILE_ferror(PF_FILE* file);
int PFFILE_finfo(PF_FILE* file, PF_INFO* info);
int PFFILE_flock(PF_FILE* file, u32 mode);
int PFFILE_fread(void* buf, u32 size, u32 count, PF_FILE* file, u32* done);
int PFFILE_fseek(PF_FILE* file, s32 offset, int origin);
int PFFILE_fsetclstlink(PF_FILE* file, u32 mode, PF_CLUSTER_LINK* link);
int PFFILE_fsync(PF_FILE* file);
int PFFILE_fwrite(void* buf, u32 size, u32 count, PF_FILE* file, u32* done);

int PFDIR_closedir(PF_DIR* dir);
int PFDIR_fchdir(PF_DIR* dir);
int PFDIR_fsexec(PF_DTA* dta, u32 mode, u8 attr);
int PFDIR_fsnext(PF_DTA* dta);
int PFDIR_readdir(PF_DIR* dir, PF_DIRENT* entry);
int PFDIR_seekdir(PF_DIR* dir, u32 offset);
int PFDIR_telldir(PF_DIR* dir, u32* offset);

int PFVOL_buffering(s8 drive, u8 mode);
int PFVOL_derrnum(s8 drive);
int PFVOL_detach(s8 drive);
int PFVOL_errnum(void);
int PFVOL_format(s8 drive, u8* param);
int PFVOL_getdev(s8 drive, PF_DEV_INF* info);
int PFVOL_getvol(s8 drive, PF_VOL_INF* info);
int PFVOL_getvolcfg(s8 drive, PF_VOL_CFG* cfg);
int PFVOL_mount(char drive);
int PFVOL_regctx(void);
int PFVOL_rmvvol(char drive);
int PFVOL_setclstlink(char drive, u32 mode, PF_CLUSTER_LINK* link);
int PFVOL_setcode(PF_CHARCODE* code);
int PFVOL_setencode(u32 mode);
int PFVOL_settailbuf(char drive, u32 size, PF_TAIL_BUF* buf);
int PFVOL_setupfsi(char drive, u16 flags);
int PFVOL_setvolcfg(char drive, PF_VOL_CFG* cfg);
int PFVOL_sync(char drive, u32 mode);
int PFVOL_unmount(char drive, u32 mode);
int PFVOL_unregctx(void);

// Files of the SD card. The functions return 0 or an error of the library.

typedef PF_FILE FAFile;

#define FA_SECTOR_SIZE 512

struct PF_DEV_INF {
    u32 clusters;
    u32 freeClusters;
    u32 sectorSize;
    u32 clusterSectors;
};

struct PF_VOL_INF {
    s8 name[12];
    u8 attributes;
    u32 writeDate;
    u32 writeTime;
};

struct PF_VOL_CFG {
    u32 flags;
    u32 fileFlags;
    u32 tableBufferSize;
    u32 dataBufferSize;
};

struct PF_CLUSTER_LINK {
    u32* clusters;
    u32 count;
    u16 interval;
};

struct PF_DIRENT {
    s8 longName[512];
    s8 shortName[13];
};

struct PF_STAT {
    u32 fileSize;
    u16 accessDate;
    u16 writeTime;
    u16 writeDate;
    u16 createTime;
    u16 createDate;
    u16 createTimeMs;
    u8 attributes;
};

struct PF_INFO {
    u32 fileSize;
    u32 position;
    u32 freeSize; // That it can have without other clusters
    u32 unusedSize;
    u32 lockMode;
    PF_FILE* lockOwner;
    u32 lockCount;
    u32 totalLockCount;
};

typedef struct PF_CACHE_PAGE {
    u16 flags;
    u16 options;
    u8* buffer;
    u8* data;
    u8* changedStart;
    u8* changedEnd;
    u32 size;
    u32 sector;
    void* owner; // The file whose data it has
    struct PF_CACHE_PAGE* next;
    struct PF_CACHE_PAGE* previous;
} PF_CACHE_PAGE;

typedef struct PF_CACHE_SETTING {
    PF_CACHE_PAGE* pages;
    u8 (*buffers)[FA_SECTOR_SIZE];
    u16 fatPages;
    u16 dataPages;
    u32 fatBufferSize;
    u32 dataBufferSize;
} PF_CACHE_SETTING;

typedef struct PF_DRV_TBL {
    void* partition;
    PF_CACHE_SETTING* cache;
    s8 drive;
    u8 status;
} FADrvTbl;

typedef struct FACommandBlock {
    void* userData;
    u32 work[70];
    char nandPath[78];
    u32 nandSize;
} FACommandBlock;

typedef struct FADta {
    FAFile* file;
    u8 search[544];
    u16 time;
    u16 date;
    u32 fileSize;
    u8 attribute;
    char shortName[13];
    char longName[522];
} FADta;

typedef void (*FACallback)(s32 result, FACommandBlock* block);

s32 FAChdir(const char* path);
s32 FASetupFSI(s8 drive, s16 flags);
s32 FAGetdev(s8 drive, PF_DEV_INF* info);
s32 FARegistCB(u8 device, void (*inserted)(s8), void (*removed)(s8));
s32 FADetach(s8 drive);
s32 FAUnmount(s8 drive, u32 mode);
s32 FAIsWriteProtected(s8 drive); // -1 for an error
s32 FABuffering(s8 drive, s32 mode);
s32 FAFclose(FAFile* file);
s32 FARemove(const char* path);
s32 FAErrnum(void); // The error of the last function

s32 FAAttachAsync(u8 device, s8* nandPath, u32 nandSize, FADrvTbl* drivers, FACallback callback,
                  FACommandBlock* block);
s32 FAMountAsync(s8 drive, FACallback callback, FACommandBlock* block);
s32 FAUnmountAsync(s8 drive, u32 mode, FACallback callback, FACommandBlock* block);
s32 FACreateAsync(const char* path, s32 mode, FAFile** file, FACallback callback, FACommandBlock* block);
s32 FAFwriteAsync(void* buf, u32 size, u32 count, FAFile* file, u32* done, FACallback callback,
                  FACommandBlock* block);
s32 FAFsfirstAsync(const char* path, u8 attributes, FADta* dta, FACallback callback, FACommandBlock* block);
s32 FAFsnextAsync(FADta* dta, FACallback callback, FACommandBlock* block);
s32 FARemoveAsync(const char* path, FACallback callback, FACommandBlock* block);
s32 FAMkdirAsync(const char* path, FACallback callback, FACommandBlock* block);
s32 FARmdirAsync(const char* path, FACallback callback, FACommandBlock* block);

#ifdef __cplusplus
}
#endif

#endif
