#ifndef REVOLUTION_DVD_H
#define REVOLUTION_DVD_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define DVD_STATE_END 0
#define DVD_STATE_BUSY 1
#define DVD_STATE_WAITING 2

#define DVD_LOW_INT_TC 1

typedef struct DVDCommandBlock DVDCommandBlock;
typedef void (*DVDCallback)(s32 result, DVDCommandBlock* block);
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
    void* id;
    DVDCallback callback;
    void* userData;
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

extern u32 __DVDLongFileNameFlag;
extern u32 __DVDLayoutFormat;
extern DVDCommandBlock __DVDStopMotorCommandBlock;

void DVDInit(void);
void DVDResume(void);
BOOL DVDSetAutoInvalidation(BOOL enable);
s32 DVDReadAbsAsyncPrio(DVDCommandBlock* block, void* addr, s32 length, u32 offset, DVDCallback callback, s32 prio);
s32 DVDInquiryAsync(DVDCommandBlock* block, DVDDriveInfo* info, DVDCallback callback);
s32 DVDGetCommandBlockStatus(const DVDCommandBlock* block);
BOOL __DVDCheckDevice(void);
void __DVDPrepareResetAsync(DVDCallback callback);
BOOL __DVDStopMotorAsync(DVDCommandBlock* block, DVDCallback callback);
void __DVDRestartMotor(void);

BOOL DVDLowInit(void);
BOOL DVDLowFinalize(void);
BOOL DVDLowReadDiskID(DVDDiskID* id, DVDLowCallback callback);
BOOL DVDLowOpenPartition(u32 offset, const void* ticket, u32 certificateSize, const void* certificates, void* tmd,
                         DVDLowCallback callback);
BOOL DVDLowOpenPartitionWithTmdAndTicketView(u32 offset, const void* view, u32 tmdSize, const void* tmd,
                                             u32 certificateSize, const void* certificates, DVDLowCallback callback);
BOOL DVDLowClosePartition(DVDLowCallback callback);
BOOL DVDLowUnencryptedRead(void* addr, u32 length, u32 offset, DVDLowCallback callback);

#ifdef __cplusplus
}
#endif

#endif
