#include "revolution/vi/vi3in1.h"

#include "revolution/os/OSError.h"
#include "revolution/vi.h"
#include "revolution/vi/i2c.h"

#define ENCODER_ADDRESS 0xE0

#define ENC_TIMING 0x00
#define ENC_VIDEO_MODE 0x01
#define ENC_VBI_CONTROL 0x02
#define ENC_TRAP_FILTER 0x03
#define ENC_CGMS 0x05
#define ENC_WSS 0x08
#define ENC_RGB_OVERDRIVE 0x0A
#define ENC_GAMMA 0x10
#define ENC_MACROVISION 0x40
#define ENC_OVERSAMPLING 0x65
#define ENC_CC_SELECT 0x6A
#define ENC_EURGB60_FILTER 0x6E
#define ENC_VOLUME 0x71
#define ENC_CLOSED_CAPTION 0x7A

#define DISABLE 0
#define ENABLE 1

// TV format chosen by the system, in low memory
#define BOOT_TV_FORMAT (*(u32*)0x800000CC)

#define ENCODER_WAIT 2

#define SEND(buffer)                                                                                                   \
    __VISendI2CData(ENCODER_ADDRESS, buffer, sizeof(buffer));                                                          \
    WaitMicroTime(ENCODER_WAIT)

typedef enum EncoderRegion {
    REGION_NTSC,
    REGION_MPAL,
    REGION_PAL,
    REGION_RGB,
} EncoderRegion;

typedef enum MacrovisionType {
    MACROVISION_OFF = 1,
    MACROVISION_TYPE1,
    MACROVISION_TYPE2,
    MACROVISION_TYPE3,
} MacrovisionType;

typedef struct GammaCurve {
    u16 slope[6];
    u8 in[7];
    u16 out[7];
} GammaCurve;

typedef struct MacrovisionPreset {
    u8 values[26];
} MacrovisionPreset;

EncoderRegion Vdac_Flag_Region;
volatile u32 Vdac_Flag_Changed = 0;
MacrovisionType __type;
u32 __tvType = 0xFF;

// Encoder presets, extracted from the DOL
GammaCurve gammaSet[] = {
#include "assets/revolution/vi/gammaSet.typed.inc"
};

MacrovisionPreset VINtscACPType1 = {
#include "assets/revolution/vi/VINtscACPType1.inc"
};

MacrovisionPreset VINtscACPType2 = {
#include "assets/revolution/vi/VINtscACPType2.inc"
};

MacrovisionPreset VINtscACPType3 = {
#include "assets/revolution/vi/VINtscACPType3.inc"
};

MacrovisionPreset VIPalACPType1 = {
#include "assets/revolution/vi/VIPalACPType1.inc"
};

MacrovisionPreset VIPalACPType2 = {
#include "assets/revolution/vi/VIPalACPType2.inc"
};

MacrovisionPreset VIPalACPType3 = {
#include "assets/revolution/vi/VIPalACPType3.inc"
};

MacrovisionPreset VIEurgb60ACPType1 = {
#include "assets/revolution/vi/VIEurgb60ACPType1.inc"
};

MacrovisionPreset VIEurgb60ACPType2 = {
#include "assets/revolution/vi/VIEurgb60ACPType2.inc"
};

MacrovisionPreset VIEurgb60ACPType3 = {
#include "assets/revolution/vi/VIEurgb60ACPType3.inc"
};

MacrovisionPreset VIMpalACPType1 = {
#include "assets/revolution/vi/VIMpalACPType1.inc"
};

MacrovisionPreset VIMpalACPType2 = {
#include "assets/revolution/vi/VIMpalACPType2.inc"
};

MacrovisionPreset VIMpalACPType3 = {
#include "assets/revolution/vi/VIMpalACPType3.inc"
};

MacrovisionPreset VIProgressiveACPType = {
#include "assets/revolution/vi/VIProgressiveACPType.inc"
};

MacrovisionPreset VIZeroACPType = {0};

void __VISetYUVSEL(u8 component) {
    u8 buffer[2];
    u32 format = BOOT_TV_FORMAT;

    switch (format) {
        case VI_PAL:
        case VI_EURGB60:
            Vdac_Flag_Region = REGION_PAL;
            break;
        case VI_MPAL:
            Vdac_Flag_Region = REGION_MPAL;
            break;
        case VI_NTSC:
            Vdac_Flag_Region = REGION_NTSC;
            break;
        default:
            Vdac_Flag_Region = REGION_NTSC;
            break;
    }

    buffer[0] = ENC_VIDEO_MODE;
    buffer[1] = (component << 5) | Vdac_Flag_Region;
    SEND(buffer);
}

static void SetTiming(u8 timing) {
    u8 buffer[2];

    buffer[0] = ENC_TIMING;
    buffer[1] = timing;
    SEND(buffer);
}

void __VISetFilter4EURGB60(u8 enable) {
    u8 buffer[2];

    buffer[0] = ENC_EURGB60_FILTER;
    buffer[1] = enable;
    SEND(buffer);
}

static void SetVbiControl(u8 cgms, u8 wss, u8 closedCaption) {
    u8 buffer[2];

    buffer[0] = ENC_VBI_CONTROL;
    buffer[1] = ((~wss & 1) << 2) | ((~cgms & 1) << 1) | (~closedCaption & 1);
    SEND(buffer);
}

u8 __wd0 = 0xFF;
u8 __wd1 = 0xFF;
u8 __wd2 = 0xFF;

void __VISetCGMS(void) {
    u8 buffer[3];

    buffer[0] = ENC_CGMS;
    buffer[1] = ((__wd1 & 0xF) << 2) | (__wd0 & 3);
    buffer[2] = __wd2;
    SEND(buffer);
}

static void ClearCGMS(void) {
    __wd0 = 0;
    __wd1 = 0;
    __wd2 = 0;
    __VISetCGMS();
}

// The linker drops this one, but its strings are in the DOL
void VISetCGMS(u8 word0, u8 word1, u8 word2) {
    if (VIGetScanMode() == VI_PROGRESSIVE && (word2 & 0xC) != 0) {
        OSPanic("vi3in1.c", 0,
                "VISetCGMS(): Tried to set APS Trigger bit(WORD2[3:2]) \n"
                "when the scan is progressive in DTV mode, which is forbidden\n");
    }

    __wd0 = word0;
    __wd1 = word1;
    __wd2 = word2;
    Vdac_Flag_Changed |= VDAC_CGMS;
}

u8 __gp1 = 0xFF;
u8 __gp2 = 0xFF;
u8 __gp3 = 0xFF;
u8 __gp4 = 0xFF;

void __VISetWSS(void) {
    u8 buffer[3];

    buffer[0] = ENC_WSS;
    buffer[1] = ((__gp2 & 0xF) << 4) | (__gp1 & 0xF);
    buffer[2] = ((__gp4 & 7) << 3) | (__gp3 & 7);
    SEND(buffer);
}

void VISetWSS(u8 aspect, u8 enhanced, u8 subtitle, u8 reserved) {
    if (__gp1 == aspect && __gp2 == enhanced && __gp3 == subtitle && __gp4 == reserved) {
        return;
    }

    __gp1 = aspect;
    __gp2 = enhanced;
    __gp3 = subtitle;
    __gp4 = reserved;
    Vdac_Flag_Changed |= VDAC_WSS;
}

u8 __cc1 = 0xFF;
u8 __cc2 = 0xFF;
u8 __cc3 = 0xFF;
u8 __cc4 = 0xFF;

void __VISetClosedCaption(void) {
    u8 buffer[5];

    buffer[0] = ENC_CLOSED_CAPTION;
    buffer[1] = __cc1 & 0x7F;
    buffer[2] = __cc2 & 0x7F;
    buffer[3] = __cc3 & 0x7F;
    buffer[4] = __cc4 & 0x7F;
    SEND(buffer);
}

void VISetClosedCaption(u8 cc1, u8 cc2, u8 cc3, u8 cc4) {
    if (__cc1 == cc1 && __cc2 == cc2 && __cc3 == cc3 && __cc4 == cc4) {
        return;
    }

    __cc1 = cc1;
    __cc2 = cc2;
    __cc3 = cc3;
    __cc4 = cc4;
    Vdac_Flag_Changed |= VDAC_CLOSED_CAPTION;
}

static void SetMacrovision(MacrovisionPreset* preset) {
    u8 i;
    u8 buffer[1 + sizeof(MacrovisionPreset)];

    buffer[0] = ENC_MACROVISION;
    for (i = 1; i < sizeof(buffer); i++) {
        buffer[i] = preset->values[i - 1];
    }
    SEND(buffer);
}

void __VISetMacrovision(void) {
    switch (__type) {
        case MACROVISION_TYPE1:
            switch (__tvType) {
                case VI_NTSC:
                    SetMacrovision(&VINtscACPType1);
                    break;
                case VI_PAL:
                    SetMacrovision(&VIPalACPType1);
                    break;
                case VI_MPAL:
                    SetMacrovision(&VIMpalACPType1);
                    break;
                case VI_EURGB60:
                    SetMacrovision(&VIEurgb60ACPType1);
                    break;
            }
            break;
        case MACROVISION_TYPE2:
            switch (__tvType) {
                case VI_NTSC:
                    SetMacrovision(&VINtscACPType2);
                    break;
                case VI_PAL:
                    SetMacrovision(&VIPalACPType2);
                    break;
                case VI_MPAL:
                    SetMacrovision(&VIMpalACPType2);
                    break;
                case VI_EURGB60:
                    SetMacrovision(&VIEurgb60ACPType2);
                    break;
            }
            break;
        case MACROVISION_TYPE3:
            switch (__tvType) {
                case VI_NTSC:
                    SetMacrovision(&VINtscACPType3);
                    break;
                case VI_PAL:
                    SetMacrovision(&VIPalACPType3);
                    break;
                case VI_MPAL:
                    SetMacrovision(&VIMpalACPType3);
                    break;
                case VI_EURGB60:
                    SetMacrovision(&VIEurgb60ACPType3);
                    break;
            }
            break;
        case MACROVISION_OFF:
            SetMacrovision(&VIZeroACPType);
            break;
    }
}

void __VISetGammaImm(GammaCurve* curve) {
    u8 pos;
    u8 i;
    u8 buffer[34];

    buffer[0] = ENC_GAMMA;
    pos = 1;
    for (i = 0; i < 6; i++) {
        buffer[pos] = (curve->slope[i] >> 8) & 0xFF;
        buffer[pos + 1] = curve->slope[i];
        pos += 2;
    }
    for (i = 0; i < 7; i++) {
        buffer[pos] = curve->in[i];
        pos++;
    }
    for (i = 0; i < 7; i++) {
        buffer[pos] = (curve->out[i] >> 8) & 0xFF;
        buffer[pos + 1] = curve->out[i] & 0xC0;
        pos += 2;
    }
    SEND(buffer);
}

void __VISetGamma1_0(void) {
    __VISetGammaImm(&gammaSet[VI_GAMMA_1_0]);
}

u32 __gamma;

void __VISetGamma(void) {
    __VISetGammaImm(&gammaSet[__gamma]);
}

u8 __filter = 0xFF;

void __VISetTrapFilter(void) {
    u8 buffer[2];

    buffer[0] = ENC_TRAP_FILTER;
    if (__filter == ENABLE) {
        buffer[1] = 0;
    } else {
        buffer[1] = 1;
    }
    SEND(buffer);
}

static void SetTrapFilterNow(u8 filter) {
    u8 buffer[2];

    buffer[0] = ENC_TRAP_FILTER;
    if (filter == ENABLE) {
        buffer[1] = 0;
    } else {
        buffer[1] = 1;
    }
    SEND(buffer);
}

void VISetTrapFilter(u8 enable) {
    if (__filter == enable) {
        return;
    }

    __filter = enable;
    Vdac_Flag_Changed |= VDAC_TRAP_FILTER;
}

u32 __level;

void __VISetRGBOverDrive(void) {
    u8 buffer[2];

    if (Vdac_Flag_Region == REGION_RGB) {
        buffer[0] = ENC_RGB_OVERDRIVE;
        buffer[1] = (__level << 1) | ENABLE;
        SEND(buffer);
    } else {
        buffer[0] = ENC_RGB_OVERDRIVE;
        buffer[1] = DISABLE;
        SEND(buffer);
    }
}

void VISetRGBOverDrive(u32 level) {
    if (__level == level) {
        return;
    }

    __level = level;
    Vdac_Flag_Changed |= VDAC_RGB_OVERDRIVE;
}

void VISetRGBModeImm(void) {
    Vdac_Flag_Changed |= VDAC_RGB_MODE;
}

static void SetVideoMode(EncoderRegion region, u8 component) {
    u8 buffer[2];

    Vdac_Flag_Region = region;
    buffer[0] = ENC_VIDEO_MODE;
    buffer[1] = (component << 5) | Vdac_Flag_Region;
    SEND(buffer);
}

static void EnableClosedCaptionSelect(void) {
    u8 buffer[2];

    buffer[0] = ENC_CC_SELECT;
    buffer[1] = ENABLE;
    SEND(buffer);
}

static void EnableOversampling(void) {
    u8 buffer[2];

    buffer[0] = ENC_OVERSAMPLING;
    buffer[1] = ENABLE;
    SEND(buffer);
}

static void SetVolume(u8 left, u8 right) {
    u8 buffer[3];

    buffer[0] = ENC_VOLUME;
    buffer[1] = left;
    buffer[2] = right;
    SEND(buffer);
}

void __VISetRGBModeImm(void) {
    SetVideoMode(REGION_RGB, DISABLE);
}

u32 gEncoderState;

void __VISetRevolutionModeSimple(void) {
    u32 component;

    EnableClosedCaptionSelect();
    EnableOversampling();
    component = VIGetDTVStatus();
    __VISetYUVSEL(component);
    SetTiming(0);
    SetVolume(0x8E, 0x8E);
    SetVbiControl(DISABLE, DISABLE, DISABLE);
    ClearCGMS();
    VISetWSS(0, 0, 0, 0);
    __VISetWSS();
    VISetClosedCaption(0, 0, 0, 0);
    __VISetClosedCaption();
    SetMacrovision(&VIZeroACPType);
    VISetRGBOverDrive(0);
    __VISetRGBOverDrive();
    SetTrapFilterNow(DISABLE);
    __VISetGammaImm(&gammaSet[VI_GAMMA_1_0]);
    gEncoderState = 0;
}
