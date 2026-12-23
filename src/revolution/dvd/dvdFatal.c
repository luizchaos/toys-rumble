#include "revolution/dvd.h"
#include "revolution/os/OSFatal.h"
#include "revolution/os/OSFont.h"
#include "revolution/os/OSInterrupt.h"
#include "revolution/sc.h"

#define REGION_EUROPE 2
#define REGION_KOREA 4
#define REGION_CHINA 5

static void (*FatalFunc)(void) = NULL;

// Extracted from the DOL
static u8 ErrorMessageJapanese[] = {
#include "assets/revolution/dvd/ErrorMessageJapanese.inc"
};
static u8 ErrorMessageEnglish[] = {
#include "assets/revolution/dvd/ErrorMessageEnglish.inc"
};
static u8 ErrorMessageGerman[] = {
#include "assets/revolution/dvd/ErrorMessageGerman.inc"
};
static u8 ErrorMessageFrench[] = {
#include "assets/revolution/dvd/ErrorMessageFrench.inc"
};
static u8 ErrorMessageSpanish[] = {
#include "assets/revolution/dvd/ErrorMessageSpanish.inc"
};
static u8 ErrorMessageItalian[] = {
#include "assets/revolution/dvd/ErrorMessageItalian.inc"
};
static u8 ErrorMessageDutch[] = {
#include "assets/revolution/dvd/ErrorMessageDutch.inc"
};
static u8 EuropeErrorMessageEnglish[] = {
#include "assets/revolution/dvd/EuropeErrorMessageEnglish.inc"
};
static u8 EuropeErrorMessageFrench[] = {
#include "assets/revolution/dvd/EuropeErrorMessageFrench.inc"
};
static u8 EuropeErrorMessageSpanish[] = {
#include "assets/revolution/dvd/EuropeErrorMessageSpanish.inc"
};
static u8 Error104MessageJapanese[] = {
#include "assets/revolution/dvd/Error104MessageJapanese.inc"
};
static u8 Error104MessageEnglish[] = {
#include "assets/revolution/dvd/Error104MessageEnglish.inc"
};

const char* const __DVDErrorMessageDefault[] = {
    (const char*)ErrorMessageJapanese,
    (const char*)ErrorMessageEnglish,
    (const char*)ErrorMessageGerman,
    (const char*)ErrorMessageFrench,
    (const char*)ErrorMessageSpanish,
    (const char*)ErrorMessageItalian,
    (const char*)ErrorMessageDutch,
};

const char* const __DVDErrorMessageEurope[] = {
    (const char*)ErrorMessageJapanese,
    (const char*)EuropeErrorMessageEnglish,
    (const char*)ErrorMessageGerman,
    (const char*)EuropeErrorMessageFrench,
    (const char*)EuropeErrorMessageSpanish,
    (const char*)ErrorMessageItalian,
    (const char*)ErrorMessageDutch,
};

const char* __DVDErrorMessage104[] = {
    (const char*)Error104MessageJapanese,
    (const char*)Error104MessageEnglish,
};

void __DVDShowFatalMessage(void) {
    const char* message;
    const char* const* messages;
    GXColor background = {0, 0, 0, 0};
    GXColor foreground = {255, 255, 255, 0};

    if (SCGetLanguage() == SC_LANG_JAPANESE) {
        OSSetFontEncode(OS_FONT_ENCODE_SJIS);
    } else {
        OSSetFontEncode(OS_FONT_ENCODE_ANSI);
    }

    switch (SCGetProductGameRegion()) {
        default:
            messages = __DVDErrorMessageDefault;
            break;
        case REGION_EUROPE:
            messages = __DVDErrorMessageEurope;
            break;
        case REGION_KOREA:
        case REGION_CHINA:
            messages = __DVDErrorMessage104;
            break;
    }
    if (SCGetLanguage() > SC_LANG_DUTCH) {
        message = messages[SC_LANG_ENGLISH];
    } else {
        message = messages[SCGetLanguage()];
    }
    OSFatal(foreground, background, message);
}

BOOL DVDSetAutoFatalMessaging(BOOL enable) {
    BOOL enabled, prev;

    enabled = OSDisableInterrupts();
    prev = FatalFunc ? TRUE : FALSE;
    FatalFunc = enable ? __DVDShowFatalMessage : NULL;
    OSRestoreInterrupts(enabled);
    return prev;
}

BOOL __DVDGetAutoFatalMessaging(void) {
    return FatalFunc ? TRUE : FALSE;
}

void __DVDPrintFatalMessage(void) {
    if (FatalFunc) {
        FatalFunc();
    }
}
