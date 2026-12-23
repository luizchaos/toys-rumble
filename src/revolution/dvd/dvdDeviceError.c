#include "revolution/dvd.h"
#include "revolution/os/OSBoot.h"
#include "revolution/os/OSFatal.h"
#include "revolution/os/OSFont.h"
#include "revolution/os/OSMemory.h"
#include "revolution/sc.h"

#define DEVELOPMENT_MEM2_SIZE 0x8000000

#define DUAL_LAYER_DISC 0x81
#define SINGLE_LAYER_END 0x460A0000
#define DUAL_LAYER_END 0x7ED40000

volatile u8 __OSDeviceCheckCode : 0x8000319C;

static u8 CheckBuffer[32] __attribute__((aligned(32)));
static volatile BOOL lowDone = TRUE;
static volatile u32 lowIntType = 0;

static void ShowDeviceErrorMessage(void);

static void lowCallback(u32 intType) {
    lowIntType = intType;
    lowDone = TRUE;
}

/*
 * Sends two commands that a real drive must refuse, a read past the end of
 * the disc and a DVD-Video key report, and checks the errors it gives.
 */
BOOL __DVDCheckDevice(void) {
    u32 endOffset = SINGLE_LAYER_END;
    u32 readError = 0xFFFFFFFF;
    u32 reportKeyError = 0xFFFFFFFF;
    OSIOSRev iosRev;

    if (OSGetPhysicalMem2Size() == DEVELOPMENT_MEM2_SIZE) {
        return TRUE;
    }
    __OSGetIOSRev(&iosRev);
    if (iosRev.major < 30 || iosRev.major >= 254) {
        return TRUE;
    }

    if (__OSDeviceCheckCode == DUAL_LAYER_DISC) {
        endOffset = DUAL_LAYER_END;
    }

    lowDone = FALSE;
    DVDLowUnencryptedRead((void*)CheckBuffer, sizeof(CheckBuffer), endOffset, lowCallback);
    while (!lowDone) {
    }
    switch (lowIntType) {
        case DVD_LOW_INT_DE:
            break;
        case DVD_LOW_INT_TC:
            goto invalid;
        default:
            goto fatal;
    }

    lowDone = FALSE;
    DVDLowRequestError(lowCallback);
    while (!lowDone) {
    }
    readError = DVDLowGetImmBufferReg();
    switch (lowIntType) {
        case DVD_LOW_INT_TC:
            if ((DVDLowGetImmBufferReg() & 0xFF000000) != 0) {
                goto recover;
            }
            switch (DVDLowGetImmBufferReg() & 0xFFFFFF) {
                case 0x52100:
                    break;
                default:
                    goto invalid;
            }
            break;
        default:
            goto fatal;
    }

    lowDone = FALSE;
    DVDLowReportKey((DVDVideoReportKey*)CheckBuffer, 0x40000, 0, lowCallback);
    while (!lowDone) {
    }
    switch (lowIntType) {
        case DVD_LOW_INT_DE:
            break;
        case DVD_LOW_INT_TC:
            goto invalid;
        default:
            goto fatal;
    }

    lowDone = FALSE;
    DVDLowRequestError(lowCallback);
    while (!lowDone) {
    }
    reportKeyError = DVDLowGetImmBufferReg();
    switch (lowIntType) {
        case DVD_LOW_INT_TC:
            if ((DVDLowGetImmBufferReg() & 0xFF000000) != 0) {
                goto recover;
            }
            switch (DVDLowGetImmBufferReg() & 0xFFFFFF) {
                case 0x53100:
                case 0x52000:
                    break;
                default:
                    goto invalid;
            }
            break;
        default:
            goto fatal;
    }
    return TRUE;

invalid:
    ShowDeviceErrorMessage();
    return FALSE;

recover:
    return FALSE;

fatal:
    __DVDShowFatalMessage();
    return FALSE;
}

// Extracted from the DOL
static u8 DeviceErrorMessageJapanese[] = {
#include "assets/revolution/dvd/DeviceErrorMessageJapanese.inc"
};
static u8 DeviceErrorMessageEnglish[] = {
#include "assets/revolution/dvd/DeviceErrorMessageEnglish.inc"
};
static u8 DeviceErrorMessageGerman[] = {
#include "assets/revolution/dvd/DeviceErrorMessageGerman.inc"
};
static u8 DeviceErrorMessageFrench[] = {
#include "assets/revolution/dvd/DeviceErrorMessageFrench.inc"
};
static u8 DeviceErrorMessageSpanish[] = {
#include "assets/revolution/dvd/DeviceErrorMessageSpanish.inc"
};
static u8 DeviceErrorMessageItalian[] = {
#include "assets/revolution/dvd/DeviceErrorMessageItalian.inc"
};
static u8 DeviceErrorMessageDutch[] = {
#include "assets/revolution/dvd/DeviceErrorMessageDutch.inc"
};

const char* const __DVDDeviceErrorMessage[] = {
    (const char*)DeviceErrorMessageJapanese,
    (const char*)DeviceErrorMessageEnglish,
    (const char*)DeviceErrorMessageGerman,
    (const char*)DeviceErrorMessageFrench,
    (const char*)DeviceErrorMessageSpanish,
    (const char*)DeviceErrorMessageItalian,
    (const char*)DeviceErrorMessageDutch,
};

static void ShowDeviceErrorMessage(void) {
    const char* message;
    const char* const* messages;
    GXColor background = {0, 0, 0, 0};
    GXColor foreground = {255, 255, 255, 0};

    if (SCGetLanguage() == SC_LANG_JAPANESE) {
        OSSetFontEncode(OS_FONT_ENCODE_SJIS);
    } else {
        OSSetFontEncode(OS_FONT_ENCODE_ANSI);
    }

    messages = __DVDDeviceErrorMessage;
    if (SCGetLanguage() > SC_LANG_DUTCH) {
        message = messages[SC_LANG_ENGLISH];
    } else {
        message = messages[SCGetLanguage()];
    }
    OSFatal(foreground, background, message);
}
