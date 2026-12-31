#ifndef REVOLUTION_DVD_H
#define REVOLUTION_DVD_H

#include "revolution/es.h"
#include "revolution/os/OSAddress.h"
#include "revolution/os/OSAlarm.h"
#include "revolution/os/OSThread.h"
#include "stdbool.h"
#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define DVD_STATE_FATAL_ERROR -1
#define DVD_STATE_END 0
#define DVD_STATE_BUSY 1
#define DVD_STATE_WAITING 2
#define DVD_STATE_COVER_CLOSED 3
#define DVD_STATE_NO_DISK 4
#define DVD_STATE_COVER_OPEN 5
#define DVD_STATE_WRONG_DISK 6
#define DVD_STATE_MOTOR_STOPPED 7
#define DVD_STATE_PAUSING 8
#define DVD_STATE_IGNORED 9
#define DVD_STATE_CANCELED 10
#define DVD_STATE_RETRY 11
#define DVD_STATE_NO_INPUT 12

#define DVD_RESULT_GOOD 0
#define DVD_RESULT_FATAL_ERROR -1
#define DVD_RESULT_IGNORED -2
#define DVD_RESULT_CANCELED -3
#define DVD_RESULT_COVER_CLOSED -4

// Bits given to a DVDLowCallback
#define DVD_LOW_INT_TC 0x01
#define DVD_LOW_INT_DE 0x02
#define DVD_LOW_INT_COVER 0x04
#define DVD_LOW_INT_BREAK 0x08
#define DVD_LOW_INT_TIMEOUT 0x10
#define DVD_LOW_INT_SECURITY_ERROR 0x20

#define DVD_LOW_COVER_OPENED 0x1
#define DVD_LOW_COVER_CHANGED 0x4

#define DVD_COVER_UNKNOWN 0
#define DVD_COVER_OPENED 1
#define DVD_COVER_CLOSED 2

#define DVD_QUEUE_COUNT 4
#define DVD_ERROR_COMMANDS 5

typedef struct DVDCommandBlock DVDCommandBlock;
typedef void (*DVDCBCallback)(s32 result, DVDCommandBlock* block);
typedef void (*DVDLowCallback)(u32 intType);

struct DVDCommandBlock {
    DVDCommandBlock* next;
    DVDCommandBlock* prev;
    u32 command;
    s32 state;
    u32 offset;
    u32 length;
    void* addr;
    u32 currTransferSize;
    u32 transferredSize;
    struct DVDDiskID* id;
    DVDCBCallback callback;
    void* userData;
};

typedef struct DVDFileInfo DVDFileInfo;
typedef void (*DVDCallback)(s32 result, DVDFileInfo* info);

struct DVDFileInfo {
    DVDCommandBlock block;
    u32 startAddr;
    u32 length;
    DVDCallback callback;
};

typedef struct DVDDriveInfo {
    u16 revisionLevel;
    u16 deviceCode;
    u32 releaseDate;
    u8 padding[24];
} DVDDriveInfo;

typedef struct DVDDiskID {
    char gameName[4];
    char company[2];
    u8 diskNumber;
    u8 gameVersion;
    u8 streaming;
    u8 streamingBufSize;
    u8 padding[22];
} DVDDiskID;

typedef struct DVDPartition {
    u32 offset;
    u32 type;
} DVDPartition;

typedef struct DVDPartitionTable {
    u32 count;
    u32 offset;
} DVDPartitionTable;

// Follows the disk header, at 0x420 of the partition
typedef struct DVDBB2 {
    u32 bootFilePosition;
    u32 fstPosition;
    u32 fstLength;
    u32 fstMaxLength;
    void* fstAddress;
    u32 userPosition;
    u32 userLength;
    u32 padding;
} DVDBB2;

// What booting from a partition takes, with every buffer 32-byte aligned
typedef struct DVDPartitionParams {
    ESTicket ticket;
    u8 padding0[OSRoundUp32B(sizeof(ESTicket)) - sizeof(ESTicket)];
    ESTicketView ticketView;
    u8 padding1[OSRoundUp32B(sizeof(ESTicketView)) - sizeof(ESTicketView)];
    u32 tmdSize;
    u8 padding2[28];
    ESTitleMeta tmd;
    u8 padding3[OSRoundUp32B(sizeof(ESTitleMeta)) - sizeof(ESTitleMeta)];
    u32 certificateSize;
    u8 padding4[28];
    u8 certificates[0x1000];
    u32 dataOffset;
    u8 padding5[28];
    u8 h3Hash[0x18000];
} DVDPartitionParams;

typedef struct DVDCommandInfo {
    u32 command;
    u32 offset;
    u32 length;
    u32 intType;
    u32 tick;
} DVDCommandInfo;

typedef struct DVDErrorInfo {
    char gameName[4];
    u8 diskNumber;
    u8 gameVersion;
    u8 reserved[2];
    u32 error;
    u32 dateTime;
    u32 status;
    u32 control;
    u32 nextOffset;
    DVDCommandInfo lastCommand[DVD_ERROR_COMMANDS];
} DVDErrorInfo;

typedef struct DVDVideoPhysical {
    u8 data[0x800];
} DVDVideoPhysical;

typedef struct DVDVideoDiscKey {
    u8 data[0x800];
} DVDVideoDiscKey;

typedef struct DVDVideoReportKey {
    u8 data[32];
} DVDVideoReportKey;

typedef struct DVDDiskBca {
    u8 data[64];
} DVDDiskBca;

typedef struct DVDLowDriveSer {
    u8 data[32];
} DVDLowDriveSer;

extern u32 __DVDLongFileNameFlag;
extern volatile u32 __DVDLayoutFormat;
extern DVDErrorInfo __ErrorInfo;
extern OSThreadQueue __DVDThreadQueue;
extern DVDCommandBlock __DVDStopMotorCommandBlock;

void DVDInit(void);
void DVDPause(void);
void DVDResume(void);
BOOL DVDSetAutoInvalidation(BOOL enable);
BOOL DVDSetAutoFatalMessaging(BOOL enable);
s32 DVDReadAbsAsyncPrio(DVDCommandBlock* block, void* addr, s32 length, u32 offset, DVDCBCallback callback, s32 prio);
s32 DVDInquiryAsync(DVDCommandBlock* block, DVDDriveInfo* info, DVDCBCallback callback);
s32 DVDGetCommandBlockStatus(const DVDCommandBlock* block);
s32 DVDGetDriveStatus(void);
BOOL DVDCancelAsync(DVDCommandBlock* block, DVDCBCallback callback);
s32 DVDCancel(DVDCommandBlock* block);
BOOL DVDCancelAllAsync(DVDCBCallback callback);
DVDDiskID* DVDGetCurrentDiskID(void);
BOOL DVDCompareDiskID(const DVDDiskID* lhs, const DVDDiskID* rhs);

s32 DVDConvertPathToEntrynum(const char* path);
BOOL DVDFastOpen(s32 entryNum, DVDFileInfo* info);
BOOL DVDClose(DVDFileInfo* info);
s32 DVDReadPrio(DVDFileInfo* info, void* addr, s32 length, s32 offset, s32 prio);
void* DVDGetFSTLocation(void);

void __DVDFSInit(void);
BOOL __DVDCheckDevice(void);
u32 __DVDGetCoverStatus(void);
void __DVDResetWithNoSpinup(void);
void __DVDPrepareResetAsync(DVDCBCallback callback);
void __DVDPrepareReset(void);
BOOL __DVDTestAlarm(const OSAlarm* alarm);
BOOL __DVDStopMotorAsync(DVDCommandBlock* block, DVDCBCallback callback);
void __DVDRestartMotor(void);

void __DVDClearWaitingQueue(void);
BOOL __DVDPushWaitingQueue(s32 prio, DVDCommandBlock* block);
DVDCommandBlock* __DVDPopWaitingQueue(void);
BOOL __DVDCheckWaitingQueue(void);
DVDCommandBlock* __DVDGetNextWaitingQueue(void);
BOOL __DVDDequeueWaitingQueue(DVDCommandBlock* block);

void __DVDStoreErrorCode(u32 error, DVDCBCallback callback);
void __DVDShowFatalMessage(void);
void __DVDPrintFatalMessage(void);
BOOL __DVDGetAutoFatalMessaging(void);

bool DVDLowInit(void);
bool DVDLowFinalize(void);
bool DVDLowReadDiskID(DVDDiskID* id, DVDLowCallback callback);
bool DVDLowOpenPartition(const u32 offset, const ESTicket* const ticket, const u32 certificateSize,
                         const u8* const certificates, ESTitleMeta* tmd, DVDLowCallback callback);
bool DVDLowOpenPartitionWithTmdAndTicketView(const u32 offset, const ESTicketView* const view, const u32 tmdSize,
                                             const ESTitleMeta* const tmd, const u32 certificateSize,
                                             const u8* const certificates, DVDLowCallback callback);
bool DVDLowGetNoDiscBufferSizes(const u32 offset, u32* tmdSize, u32* certificateSize, DVDLowCallback callback);
bool DVDLowGetNoDiscOpenPartitionParams(const u32 offset, ESTicket* ticket, u32* tmdSize, ESTitleMeta* tmd,
                                        u32* certificateSize, u8* certificates, u32* dataOffset, u8* h3Hash,
                                        DVDLowCallback callback);
bool DVDLowClosePartition(DVDLowCallback callback);
bool DVDLowUnencryptedRead(void* addr, u32 length, u32 offset, DVDLowCallback callback);
bool DVDLowRead(void* addr, u32 length, u32 offset, DVDLowCallback callback);
bool DVDLowSeek(u32 offset, DVDLowCallback callback);
bool DVDLowStopMotor(bool eject, bool saving, DVDLowCallback callback);
bool DVDLowInquiry(DVDDriveInfo* info, DVDLowCallback callback);
bool DVDLowRequestError(DVDLowCallback callback);
bool DVDLowReportKey(DVDVideoReportKey* key, u32 format, u32 sector, DVDLowCallback callback);
bool DVDLowSetSpinupFlag(u32 spinup);
bool DVDLowReset(DVDLowCallback callback);
bool DVDLowAudioBufferConfig(BOOL enable, u32 size, DVDLowCallback callback);
bool DVDLowSetMaximumRotation(u32 speed, DVDLowCallback callback);
bool DVDLowPrepareCoverRegister(DVDLowCallback callback);
BOOL DVDLowPrepareStatusRegister(DVDLowCallback callback);
BOOL DVDLowPrepareControlRegister(DVDLowCallback callback);
u32 DVDLowGetCoverRegister(void);
u32 DVDLowGetStatusRegister(void);
u32 DVDLowGetControlRegister(void);
u32 DVDLowGetImmBufferReg(void);
bool DVDLowUnmaskStatusInterrupts(void);
bool DVDLowMaskCoverInterrupt(void);
bool DVDLowClearCoverInterrupt(DVDLowCallback callback);
BOOL __DVDLowTestAlarm(const OSAlarm* alarm);

#ifdef __cplusplus
}
#endif

#endif
