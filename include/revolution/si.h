#ifndef REVOLUTION_SI_H
#define REVOLUTION_SI_H

#include "revolution/os/OSContext.h"
#include "revolution/os/OSInterrupt.h"
#include "revolution/os/OSTime.h"

#ifdef __cplusplus
extern "C" {
#endif

#define SI_MAX_CHAN 4

#define SI_ERROR_UNDER_RUN 0x01
#define SI_ERROR_OVER_RUN 0x02
#define SI_ERROR_COLLISION 0x04
#define SI_ERROR_NO_RESPONSE 0x08
#define SI_ERROR_RDST 0x20
#define SI_ERROR_BUSY 0x80

// Device types, as answered by the controllers
#define SI_TYPE_MASK 0x18000000
#define SI_TYPE_GC 0x08000000
#define SI_GC_WIRELESS 0x80000000
#define SI_GC_NOMOTOR 0x20000000
#define SI_GC_STANDARD 0x01000000
#define SI_GC_CONTROLLER (SI_TYPE_GC | SI_GC_STANDARD)
#define SI_WIRELESS_RECEIVED 0x40000000
#define SI_WIRELESS_IR 0x04000000
#define SI_WIRELESS_FIX_ID 0x00100000
#define SI_WIRELESS_CONT_MASK 0x00080000
#define SI_WIRELESS_LITE 0x00040000
#define SI_WIRELESS_ID_MASK 0x00CFFF00

typedef void (*SICallback)(s32 chan, u32 status, OSContext* context);
typedef void (*SITypeAndStatusCallback)(s32 chan, u32 type);

BOOL SIBusy(void);
BOOL SIIsChanBusy(s32 chan);
BOOL SIEnablePollingInterrupt(BOOL enable);
BOOL SIRegisterPollingHandler(__OSInterruptHandler handler);
BOOL SIUnregisterPollingHandler(__OSInterruptHandler handler);
void SIInit(void);
u32 SIGetStatus(s32 chan);
void SISetCommand(s32 chan, u32 command);
void SITransferCommands(void);
u32 SISetXY(u32 x, u32 y);
u32 SIEnablePolling(u32 poll);
u32 SIDisablePolling(u32 poll);
BOOL SIGetResponse(s32 chan, void* data);
BOOL SITransfer(s32 chan, void* output, u32 outputSize, void* input, u32 inputSize, SICallback callback, OSTime delay);
u32 SIGetType(s32 chan);
u32 SIGetTypeAsync(s32 chan, SITypeAndStatusCallback callback);

void SISetSamplingRate(u32 msec);
void SIRefreshSamplingRate(void);

#ifdef __cplusplus
}
#endif

#endif
