#include "revolution/enc/ENCInternal.h"
#include "revolution/os/OSBoot.h"
#include "string.h"

static BOOL sRegistered = FALSE;

const char* __ENCVersion = "<< RVL_SDK - ENC \trelease build: Feb 27 2009 10:05:42 (0x4302_145) >>";

void ENCiRegisterVersion(void) {
    if (!sRegistered) {
        OSRegisterVersion(__ENCVersion);
        sRegistered = TRUE;
    }
}

ENCResult ENCiCheckParameters(BOOL hasDest, s32* destSize, s32* destMax, BOOL* writes, BOOL hasSrc, s32* srcSize,
                              s32* srcMax, BOOL* limited) {
    ENCResult result = ENC_OK;

    ENCiRegisterVersion();

    if (srcSize) {
        *srcMax = *srcSize;
    } else {
        *srcMax = -1;
    }

    if (destSize) {
        *destMax = *destSize;
    } else {
        *destMax = -1;
        result = ENC_ERR_INVALID_PARAM;
    }

    if (!hasSrc) {
        result = ENC_ERR_INVALID_PARAM;
    }

    if (!hasDest) {
        *writes = FALSE;
        *destMax = -1;
    }

    if (*srcMax < 0) {
        *limited = FALSE;
    }

    if (result != ENC_OK) {
        *destSize = 0;
        *srcSize = 0;
    }
    return result;
}

int ENCiCheckBreakType(u32 first, u32 second) {
    if (first == '\n') {
        return 1;
    } else if (first == '\r') {
        if (second == '\n') {
            return 2;
        } else {
            return 1;
        }
    }
    return 0;
}

int ENCiWriteBreakType(void* dest, int width, ENCBreakType breakType, BOOL writes) {
    if (writes) {
        memset(dest, 0, width - 1);

        switch (breakType) {
            case ENC_BR_CRLF:
                *((u8*)dest + width - 1) = '\r';
                memset((u8*)dest + width, 0, width - 1);
                *((u8*)dest + width * 2 - 1) = '\n';
                return 2;
            case ENC_BR_CR:
                *((u8*)dest + width - 1) = '\r';
                return 1;
            case ENC_BR_LF:
                *((u8*)dest + width - 1) = '\n';
                return 1;
            default:
                break;
        }
    } else {
        switch (breakType) {
            case ENC_BR_CRLF:
                return 2;
            case ENC_BR_CR:
                return 1;
            case ENC_BR_LF:
                return 1;
            default:
                break;
        }
    }
    return 0;
}
