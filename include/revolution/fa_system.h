#ifndef REVOLUTION_FA_SYSTEM_H
#define REVOLUTION_FA_SYSTEM_H

#include "revolution/fa_internal.h"
#include "revolution/os.h"

// What connects the FAT file system to the console: the thread that does the requests, the functions that the library
// needs from the system, and the drivers of the devices.

#ifdef __cplusplus
extern "C" {
#endif

// System

typedef struct FaThreadParam {
    void* (*func)(void* arg);
    void* arg;
    u32 stackSize;
    u8* stack;
    OSPriority priority;
    OSThread* thread;
} FaThreadParam;

typedef struct FaQueueParam {
    OSMessageQueue* queue;
    OSMessage* messages;
    s32 count;
} FaQueueParam;

typedef struct FaSemaphoreParam {
    u32 count;
    u32 maxCount;
    OSSemaphore* semaphore;
} FaSemaphoreParam;

OSThread* FaCreateThread(FaThreadParam* param);
s32 FaStartThread(OSThread* thread);
s32 FaGetThread(OSThread** thread); // The current one
OSMessageQueue* FaCreateQueue(FaQueueParam* param);
s32 FaReceive(OSMessageQueue* queue, OSMessage* message);
s32 FaSend(OSMessageQueue* queue, OSMessage message);
OSSemaphore* FaCreateSemaphore(FaSemaphoreParam* param);
s32 FaDeleteSemaphore(OSSemaphore* semaphore);
s32 FaWaitSemaphore(OSSemaphore* semaphore);
s32 FaSignalSemaphore(OSSemaphore* semaphore);

#define FA_MAX_REQUESTS 20

typedef struct FaSystem {
    u32 isInitialized;
    OSThread* thread;
    OSMessageQueue* queue;
    u8 stack[0x2000];
    OSThread threadData;
    OSMessageQueue queueData;
    OSMessage messages[FA_MAX_REQUESTS];
    u32 fileLocks;
} FaSystem;

extern FaSystem gFaSystem;

// Requests

typedef enum FaCommand {
    FA_COMMAND_INVALID = -1,
    FA_COMMAND_CREATE = 0,
    FA_COMMAND_OPEN = 1,
    FA_COMMAND_CLOSE = 2,
    FA_COMMAND_READ = 3,
    FA_COMMAND_WRITE = 4,
    FA_COMMAND_SEEK = 5,
    FA_COMMAND_NONE = 6,
    FA_COMMAND_REMOVE = 7,
    FA_COMMAND_RENAME = 8,
    FA_COMMAND_MKDIR = 9,
    FA_COMMAND_RMDIR = 10,
    FA_COMMAND_CHDIR = 11,
    FA_COMMAND_STAT = 12,
    FA_COMMAND_CHMOD = 13,
    FA_COMMAND_MOUNT = 14,
    FA_COMMAND_FORMAT = 15,
    FA_COMMAND_BUFFERING = 16,
    FA_COMMAND_FERROR = 17,
    FA_COMMAND_FEOF = 18,
    FA_COMMAND_ERRNUM = 19,
    FA_COMMAND_GETDEV = 20,
    FA_COMMAND_SETVOL = 21,
    FA_COMMAND_GETVOL = 22,
    FA_COMMAND_RMVVOL = 23,
    FA_COMMAND_CHDMOD = 24,
    FA_COMMAND_CONCAT = 25,
    FA_COMMAND_ATTACH = 27,
    FA_COMMAND_FSFIRST = 28,
    FA_COMMAND_FSNEXT = 29,
    FA_COMMAND_SETUPFSI = 30,
    FA_COMMAND_SETCLSTLINK = 31,
    FA_COMMAND_FSETCLSTLINK = 32,
    FA_COMMAND_SYNC = 33,
    FA_COMMAND_FSYNC = 34,
    FA_COMMAND_APPEND = 35,
    FA_COMMAND_SETTAILBUF = 36,
    FA_COMMAND_DERRNUM = 37,
    FA_COMMAND_FSEXEC = 38,
    FA_COMMAND_UNMOUNT = 39,
    FA_COMMAND_COMBINE = 40,
    FA_COMMAND_DETACH = 41,
    FA_COMMAND_DIVIDE = 42,
    FA_COMMAND_XDIVIDE = 43,
    FA_COMMAND_ADJUST = 44,
    FA_COMMAND_INFO = 45,
    FA_COMMAND_MOVE = 46,
    FA_COMMAND_CINSERT = 47,
    FA_COMMAND_INSERT = 48,
    FA_COMMAND_CDELETE = 49,
    FA_COMMAND_CUT = 50,
    FA_COMMAND_SETVOLCFG = 51,
    FA_COMMAND_GETVOLCFG = 52,
    FA_COMMAND_SETCODE = 53,
    FA_COMMAND_OPENDIR = 54,
    FA_COMMAND_CLOSEDIR = 55,
    FA_COMMAND_READDIR = 56,
    FA_COMMAND_TELLDIR = 57,
    FA_COMMAND_SEEKDIR = 58,
    FA_COMMAND_REWINDDIR = 59,
    FA_COMMAND_FCHDIR = 60,
    FA_COMMAND_REGCTX = 61,
    FA_COMMAND_UNREGCTX = 62,
    FA_COMMAND_LOCK = 63,
    FA_COMMAND_SETENCODE = 64,
    FA_COMMAND_CREATEDIR = 65,
    FA_COMMAND_ISWRITEPROTECTED = 80,
    // With paths of Unicode
    FA_COMMAND_WIDE_CREATE = 100,
    FA_COMMAND_WIDE_OPEN = 101,
    FA_COMMAND_WIDE_REMOVE = 102,
    FA_COMMAND_WIDE_RENAME = 103,
    FA_COMMAND_WIDE_MKDIR = 104,
    FA_COMMAND_WIDE_RMDIR = 105,
    FA_COMMAND_WIDE_CHDIR = 106,
    FA_COMMAND_WIDE_STAT = 107,
    FA_COMMAND_WIDE_CHMOD = 108,
    FA_COMMAND_WIDE_CHDMOD = 109,
    FA_COMMAND_WIDE_CONCAT = 110,
    FA_COMMAND_WIDE_FSFIRST = 111,
    FA_COMMAND_WIDE_FSNEXT = 112,
    FA_COMMAND_WIDE_FSEXEC = 113,
    FA_COMMAND_WIDE_COMBINE = 114,
    FA_COMMAND_WIDE_DIVIDE = 115,
    FA_COMMAND_WIDE_XDIVIDE = 116,
    FA_COMMAND_WIDE_MOVE = 117,
    FA_COMMAND_WIDE_CINSERT = 118,
    FA_COMMAND_WIDE_INSERT = 119,
    FA_COMMAND_WIDE_CDELETE = 120,
    FA_COMMAND_WIDE_CUT = 121,
    FA_COMMAND_WIDE_OPENDIR = 122,
    // With paths of Unicode
    FA_COMMAND_WIDE_CREATEDIR = 123,
} FaCommand;

typedef struct FaRequest {
    s32 context; // The thread that asks
    FaCommand command;
    s8 drive;
    s32 param;
    s32 param2;
    void* data;
    void* data2;
    FADrvTbl* drivers[2];
    OSSemaphore* semaphore;
    s32* resultAddress;
    FaDisk* disk;
    FaPartition* partition;
    void (*callback)(s32 result, void* arg);
    void* callbackArg;
    s32 result;
} FaRequest;

typedef struct FaNandFile {
    char path[78];
    u32 size;
} FaNandFile;

void FaRequestInit(void);
void* FaRequestThread(void* arg);
s32 FaRequestSend(FaRequest* request);
s32 FaRequestGetResult(FaRequest* request);
void FaRequestCall(FaRequest* request);
void FaRequestCallWide(FaRequest* request);

s32 FaRequestAttach(FACommandBlock* block);
s32 FaRequestBuffering(s8 drive, u32 mode);
s32 FaRequestChdir(const char* path);
s32 FaRequestCreate(FACommandBlock* block);
s32 FaRequestDetach(s8 drive);
s32 FaRequestErrnum(void);
s32 FaRequestClose(PF_FILE* file);
s32 FaRequestFsfirst(FACommandBlock* block);
s32 FaRequestFsnext(FACommandBlock* block);
s32 FaRequestWrite(FACommandBlock* block);
s32 FaRequestGetdev(s8 drive, PF_DEV_INF* info);
s32 FaRequestIsWriteProtected(s8 drive);
s32 FaRequestMkdir(FACommandBlock* block);
s32 FaRequestMount(FACommandBlock* block);
s32 FaRequestRemove(const char* path);
s32 FaRequestRemoveAsync(FACommandBlock* block);
s32 FaRequestRmdir(FACommandBlock* block);
s32 FaRequestSetupFsi(s8 drive, u32 flags);
s32 FaRequestUnmount(s8 drive, u32 mode);
s32 FaRequestUnmountAsync(FACommandBlock* block);
s32 FaRequestInitLibrary(s32 config, void* param);

// What the requests call

void* PFAPI_convertReturnValue2NULL(int err, void* result);
u32 FaParseMode(const char* mode);
u32 FaParseWideMode(const u16* mode);
s32 FaVolumeIsProtected(s8 drive, u32* isProtected);

int pf2_attach(FADrvTbl** drivers, const FaNandFile* nandFile);
int pf2_buffering(s8 drive, int mode);
u32 pf2_cdelete(const char* path, u32 index, u32 count);
int pf2_chdir(const char* path);
int pf2_chdmod(const char* path, int attributes);
int pf2_chmod(const char* path, int attributes);
u32 pf2_cinsert(const char* path, u32 index, u32 count);
int pf2_closedir(PF_DIR* dir);
int pf2_combine(const char* path, const char* addedPath);
PF_FILE* pf2_create(const char* path, int mode);
int pf2_createdir(const char* path, s32 mode, PF_DTA* dta);
int pf2_cut(const char* path, u32 index);
int pf2_derrnum(s8 drive);
int pf2_detach(s8 drive);
int pf2_divide(const char* path, const char* newPath, u32 offset);
int pf2_errnum(void);
s32 pf2_fadjust(PF_FILE* file);
u32 pf2_fappend(PF_FILE* file, u32 count);
s32 pf2_fchdir(PF_DIR* dir);
s32 pf2_fclose(PF_FILE* file);
int pf2_fconcat(const char* path, const char* addedPath);
s32 pf2_feof(PF_FILE* file);
s32 pf2_ferror(PF_FILE* file);
s32 pf2_finfo(PF_FILE* file, PF_INFO* info);
s32 pf2_flock(PF_FILE* file, u32 mode);
PF_FILE* pf2_fopen(const char* path, const char* mode);
s32 pf2_format(s8 drive, const char* param);
u32 pf2_fread(void* buf, u32 size, u32 count, PF_FILE* file);
s32 pf2_fseek(PF_FILE* file, s32 offset, int origin);
s32 pf2_fsetclstlink(PF_FILE* file, u32 mode, PF_CLUSTER_LINK* link);
s32 pf2_fsexec(PF_DTA* dta, u32 mode, u8 attr);
int pf2_fsfirst(const char* path, u8 attributes, PF_DTA* dta);
s32 pf2_fsnext(PF_DTA* dta);
int pf2_fstat(const char* path, PF_STAT* stat);
s32 pf2_fsync(PF_FILE* file);
u32 pf2_fwrite(void* buf, u32 size, u32 count, PF_FILE* file);
s32 pf2_devinf(s8 drive, PF_DEV_INF* info);
s32 pf2_getvol(s8 drive, PF_VOL_INF* info);
s32 pf2_getvolcfg(s8 drive, PF_VOL_CFG* cfg);
int pf2_init_prfile2(s32 config, void* param);
int pf2_insert(const char* path, u32 count);
int pf2_iswriteprotected(s8 drive);
int pf2_mkdir(const char* path);
int pf2_mount(char drive);
int pf2_move(const char* path, const char* newPath);
PF_DIR* pf2_opendir(const char* path);
int pf2_readdir(PF_DIR* dir, PF_DIRENT* entry);
int pf2_regctx(void);
int pf2_remove(const char* path);
int pf2_rename(const char* path, const char* newPath);
int pf2_rewinddir(PF_DIR* dir);
int pf2_rmdir(const char* path);
int pf2_rmvvol(char drive);
int pf2_seekdir(PF_DIR* dir, u32 offset);
int pf2_setclstlink(char drive, u32 mode, PF_CLUSTER_LINK* link);
int pf2_setcode(PF_CHARCODE* code);
int pf2_setencode(u32 mode);
int pf2_settailbuf(char drive, u32 size, PF_TAIL_BUF* buf);
int pf2_setupfsi(char drive, u32 flags);
int pf2_setvol(char drive, const char* name);
int pf2_setvolcfg(char drive, PF_VOL_CFG* cfg);
int pf2_sync(char drive, u32 mode);
int pf2_telldir(PF_DIR* dir, u32* offset);
int pf2_unmount(char drive, u32 mode);
int pf2_unregctx(void);
u32 pf2_w_cdelete(const u16* path, u32 index, u32 count);
int pf2_w_chdir(const u16* path);
int pf2_w_chdmod(const u16* path, int attributes);
int pf2_w_chmod(const u16* path, int attributes);
u32 pf2_w_cinsert(const u16* path, u32 index, u32 count);
int pf2_w_combine(const u16* path, const u16* addedPath);
PF_FILE* pf2_w_create(const u16* path, int mode);
int pf2_w_createdir(const u16* path, s32 mode, PF_DTA* dta);
int pf2_w_cut(const u16* path, u32 index);
int pf2_w_divide(const u16* path, const u16* newPath, u32 offset);
int pf2_w_fconcat(const u16* path, const u16* addedPath);
PF_FILE* pf2_w_fopen(const u16* path, const u16* mode);
s32 pf2_w_fsexec(PF_DTA* dta, u32 mode, u8 attr);
int pf2_w_fsfirst(const u16* path, u8 attributes, PF_DTA* dta);
s32 pf2_w_fsnext(PF_DTA* dta);
int pf2_w_fstat(const u16* path, PF_STAT* stat);
int pf2_w_insert(const u16* path, u32 count);
int pf2_w_mkdir(const u16* path);
int pf2_w_move(const u16* path, const u16* newPath);
PF_DIR* pf2_w_opendir(const u16* path);
int pf2_w_remove(const u16* path);
int pf2_w_rename(const u16* path, const u16* newPath);
int pf2_w_rmdir(const u16* path);
int pf2_w_xdivide(const u16* path, const u16* newPath, u32 offset);
int pf2_xdivide(const char* path, const char* newPath, u32 offset);

// Devices

enum {
    FA_DEVICE_SD,
    FA_DEVICE_USB,
    FA_DEVICE_NAND,
    FA_DEVICE_USER,
    FA_DEVICE_COUNT,
};

#define FA_DRIVE_INSERTED 0x10

typedef void (*FaDriveCallback)(s8 drive);
typedef void (*FaSdCallback)(char drive);

extern FaDisk* gFaOpenDisks[FA_MAX_DISKS];
extern FaPartition* gFaOpenPartitions[FA_MAX_DISKS];

s32 FAInit(long config);
void FaNotifySdInsert(s8 drive);
void FaNotifySdEject(s8 drive);
void FaNotifyUsbInsert(s8 drive);
void FaNotifyUsbEject(s8 drive);

// The letters of the volumes of a disk. Gives how many they are.
u8 FaDiskGetLetters(FaDisk* disk, char* letters, u8 maxCount);

s32 FaSdGetDriver(FaDiskDriver* driver, u32 param);
s32 FaSdSetCallbacks(FaSdCallback inserted, FaSdCallback ejected);
u32 FaSdIsInserted(void);

s32 FaUsbGetDriver(FaDiskDriver* driver, u32 param);
s32 FaUsbSetCallbacks(FaDriveCallback inserted, FaDriveCallback ejected);
s32 FaUsbIsInserted(FaDisk* disk);

s32 FaNandGetDriver(FaDiskDriver* driver, u32 param);

// USB

typedef struct FaUsbPacket {
    void* unit;
    u8* sense;
    u32 _8;
    void* data;
    u32 _10;
    u32 sector;
    u16 _18;
    u16 count;
    u32 _1C[2];
    void* disk;
} FaUsbPacket;

typedef struct FaUsbMessage {
    u32 command;
    s32 semaphore;
    s32* result;
    FaUsbPacket packet;
    u32 _34[2];
} FaUsbMessage;

#define FA_USB_COMMAND_INIT 0x01010005
#define FA_USB_COMMAND_FINALIZE 0x01010006
#define FA_USB_COMMAND_READ 0x01010A00
#define FA_USB_COMMAND_WRITE 0x01010B00

#define FA_USB_SENSE_CHANGED 34 // Another media

extern void* gFaUsbHeap;

s32 FaUsbRead(void* unit, u32 sector, u16 count, void* data, u8* sense);
s32 FaUsbWrite(void* unit, u32 sector, u16 count, void* data, u8* sense);
s32 FaUsbGetQueue(void);
s32 FaUsbParseSense(u8* sense);
s32 FaUsbBlockIsInserted(FaDisk* disk);

void* FaUsbAlloc(void* heap, u32 size, int alignment);
s32 FaUsbFree(void* heap, void* block);
BOOL FaUsbCanTransfer(const void* data);
s32 FaUsbSend(int queue, OSMessage message, s32 options);
// The semaphores are numbers from 1
s32 FaUsbCreateSemaphore(u32 count, int attribute);
s32 FaUsbDeleteSemaphore(int semaphore);
s32 FaUsbWaitSemaphore(int semaphore);

// SD card. The functions give 0 or a negative error.

typedef struct FaSdCard {
    s32 fd;
    u32 _4[3];
    u32 address; // That the card gave
    u32 _14;
    u32 blockSectors;
    u32 blocks;
    u32 sectors;
    u32 state;
} FaSdCard;

#define FA_SD_EVENT_INSERT 1
#define FA_SD_EVENT_REMOVE 2

#define FA_SD_STATUS_INSERTED 0x1
#define FA_SD_STATUS_REMOVED 0x2
#define FA_SD_STATUS_PROTECTED 0x4
#define FA_SD_STATUS_MEMORY 0x10000
#define FA_SD_STATUS_LARGE 0x100000

// Commands of the card
#define FA_SD_RESET 4
#define FA_SD_GET_ADDRESS 3
#define FA_SD_SET_WIDTH 6
#define FA_SD_SELECT 7
#define FA_SD_GET_CSD 9
#define FA_SD_GET_CID 10
#define FA_SD_SET_BLOCK_SIZE 16
#define FA_SD_READ 18
#define FA_SD_WRITE 25
#define FA_SD_ERASE 38
#define FA_SD_GET_OCR 41
#define FA_SD_GET_SCR 51
#define FA_SD_APPLICATION 55
#define FA_SD_SET_CALLBACK 64
#define FA_SD_CLEAR_CALLBACK 65

typedef s32 (*FaSdEventCallback)(s32 event, void* arg);
typedef void (*FaSdIpcCallback)(s32 result, void* arg);

s32 FaSdCardInit(void);
s32 FaSdCardMount(u32 slot, FaSdCard** card);
s32 FaSdCardUnmount(FaSdCard* card);
s32 FaSdCardGetStatus(FaSdCard* card, u32* status);
s32 FaSdCardReset(FaSdCard* card);
s32 FaSdCardReadRegister(FaSdCard* card, u32 command, u32* data, u32 size);
s32 FaSdCardGetSize(FaSdCard* card, u32* sectors, u32* blocks, u32* sectorSize);
s32 FaSdCardSetCallback(FaSdCard* card, FaSdEventCallback callback, u32* event);
s32 FaSdCardClearCallback(FaSdCard* card);
s32 FaSdCardReadOne(FaSdCard* card, u32 sector, u8* data, u32 count);
s32 FaSdCardWriteOne(FaSdCard* card, u32 sector, u8* data, u32 count);
s32 FaSdCardRead(FaSdCard* card, u32 sector, u8* data, u32 count);
s32 FaSdCardWrite(FaSdCard* card, u32 sector, u8* data, u32 count);
s32 FaSdCardReadAsync(FaSdCard* card, u32 sector, u8* data, u32 count, FaSdIpcCallback callback, void* arg);
s32 FaSdCardWriteAsync(FaSdCard* card, u32 sector, u8* data, u32 count, FaSdIpcCallback callback, void* arg);

#ifdef __cplusplus
}
#endif

#endif
