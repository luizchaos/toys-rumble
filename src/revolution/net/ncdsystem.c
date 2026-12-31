#include <string.h>

#include "revolution/ios.h"
#include "revolution/ipc.h"
#include "revolution/ncd.h"
#include "revolution/os.h"
#include "revolution/os/OSAddress.h"
#include "revolution/os/OSBoot.h"
#include "revolution/os/OSError.h"
#include "revolution/os/OSMutex.h"

#define IOCTLV_GET_WIRELESS_MAC_ADDRESS 8

#define BUFFER_SIZE 0x1B60

#define STATE_INITIALIZED 1

static const char* sVersion = "<< RVL_SDK - NCD \trelease build: Jun  9 2009 11:59:48 (0x4199_60831) >>";

static u8* sBuffer;
static u32 sState;

static IOSIoVector sVectors[4] __attribute__((aligned(32)));
static s32 sReply[8] __attribute__((aligned(32)));
static OSMutex sMutex;

static void Lock(void) {
    BOOL enabled = OSDisableInterrupts();
    u8* buffer;

    if (!(sState & STATE_INITIALIZED)) {
        OSRegisterVersion(sVersion);
        OSInitMutex(&sMutex);
        buffer = (u8*)OSRoundUp32B(IPCGetBufferLo());
        if ((u32)((u8*)IPCGetBufferHi() - buffer) < BUFFER_SIZE) {
            OSPanic("ncdsystem.c", 1500, "Could not reserve heap for NCD library from IPC arena");
        }
        IPCSetBufferLo(buffer + BUFFER_SIZE);
        sBuffer = buffer;
        memset(buffer, 0, BUFFER_SIZE);
        memset(sReply, 0, sizeof(sReply));
        memset(sVectors, 0, sizeof(sVectors));
        sState |= STATE_INITIALIZED;
    }
    OSRestoreInterrupts(enabled);
    OSLockMutex(&sMutex);
}

s32 NCDiGetWirelessMacAddress(u8* address) {
    s32 result = NCD_ERROR_OK;
    s32 file;

    if (address == NULL) {
        return NCD_ERROR_INVALID;
    }
    if (!OSGetCurrentThread()) {
        return NCD_ERROR_NO_THREAD;
    }

    Lock();
    file = IOS_Open("/dev/net/ncd/manage", 0);
    if (file < 0) {
        if (file == IOS_ERROR_NOEXISTS) {
            result = NCD_ERROR_BUSY;
        } else {
            result = NCD_ERROR_UNKNOWN;
        }
    } else {
        sVectors[0].base = (u8*)sReply;
        sVectors[0].length = sizeof(sReply);
        sVectors[1].base = sBuffer;
        sVectors[1].length = NCD_MAC_ADDRESS_SIZE;
        if (IOS_Ioctlv(file, IOCTLV_GET_WIRELESS_MAC_ADDRESS, 0, 2, sVectors) < 0) {
            result = NCD_ERROR_UNKNOWN;
        } else {
            result = sReply[0];
            if (result == NCD_ERROR_OK) {
                memcpy(address, sBuffer, NCD_MAC_ADDRESS_SIZE);
            }
        }
        if (IOS_Close(file) < 0) {
            result = NCD_ERROR_FATAL;
        }
    }
    OSUnlockMutex(&sMutex);
    return result;
}
