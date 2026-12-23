#include "revolution/vi.h"

#include "revolution/dvd.h"
#include "revolution/os/OSBoot.h"
#include "revolution/os/OSContext.h"
#include "revolution/os/OSError.h"
#include "revolution/os/OSInterrupt.h"
#include "revolution/os/OSReset.h"
#include "revolution/os/OSStateTM.h"
#include "revolution/os/OSThread.h"
#include "revolution/sc.h"
#include "revolution/vi/vi3in1.h"

// Indexes of the 16-bit video interface registers
#define VTR 0x00     // Vertical timing
#define DCR 0x01     // Display configuration
#define HTR0_HI 0x02 // Horizontal timing 0
#define HTR0_LO 0x03
#define HTR1_HI 0x04 // Horizontal timing 1
#define HTR1_LO 0x05
#define VTO_HI 0x06 // Odd field vertical timing
#define VTO_LO 0x07
#define VTE_HI 0x08 // Even field vertical timing
#define VTE_LO 0x09
#define BBO_HI 0x0A // Odd field burst blanking
#define BBO_LO 0x0B
#define BBE_HI 0x0C // Even field burst blanking
#define BBE_LO 0x0D
#define TFBL_HI 0x0E // Top field base, left image
#define TFBL_LO 0x0F
#define TFBR_HI 0x10 // Top field base, right image
#define TFBR_LO 0x11
#define BFBL_HI 0x12 // Bottom field base, left image
#define BFBL_LO 0x13
#define BFBR_HI 0x14 // Bottom field base, right image
#define BFBR_LO 0x15
#define DPV 0x16 // Current vertical position
#define DPH 0x17 // Current horizontal position
#define DI0_HI 0x18 // Display interrupts 0 to 3
#define DI0_LO 0x19
#define DI1_HI 0x1A
#define DI1_LO 0x1B
#define DI2_HI 0x1C
#define DI3_HI 0x1E
#define HSW 0x24 // Framebuffer stride and width
#define HSR 0x25 // Horizontal scaling
#define FCT0_HI 0x26 // Anti-alias filter coefficients
#define FCT0_LO 0x27
#define FCT1_HI 0x28
#define FCT1_LO 0x29
#define FCT2_HI 0x2A
#define FCT2_LO 0x2B
#define FCT3_HI 0x2C
#define FCT3_LO 0x2D
#define FCT4_HI 0x2E
#define FCT4_LO 0x2F
#define FCT5_HI 0x30
#define FCT5_LO 0x31
#define FCT6_HI 0x32
#define FCT6_LO 0x33
#define VICLK 0x36  // Clock select
#define VISEL 0x37  // Cable detection
#define HSCALE 0x38 // Horizontal size before scaling
#define HBE 0x39    // Border for the CCIR 656 encoder
#define HBS 0x3A

#define NUM_REGS 59

// Declared at its address instead of through a pointer: the compiler then knows that writing a
// register cannot change the tables in memory
volatile u16 __VIRegs[NUM_REGS] : 0xCC002000;

#define DCR_ENABLE (1 << 0)
#define DI_STATUS (1 << 15)
#define VICLK_54MHZ (1 << 0)
#define VISEL_COMPONENT (1 << 0)
#define VISEL_MASK 3

#define FIELD(value, shift) ((u32)(value) << (shift))
#define SET_FIELD(reg, mask, value, shift) (((u32)(reg) & ~(mask)) | FIELD(value, shift))

#define REG_BIT(index) (1ull << (63 - (index)))
#define SET_REG(index, value)                                                                                          \
    regs[index] = (value);                                                                                             \
    changed |= REG_BIT(index)

#define MAX_WIDTH 720
#define DEFAULT_WIDTH 640
#define DEFAULT_STRIDE 40
#define MAX_HEIGHT_PAL 574

#define VI_INTERRUPT 24
#define SHUTDOWN_PRIORITY 127

#define NUM_IDLE_DEVICES 10

// Retraces before the screen dims or the disc stops
#define MINUTES_50HZ(minutes) ((minutes) * 60 * 50)
#define MINUTES_60HZ(minutes) ((minutes) * 60 * 60)
#define DVD_STOP_MINUTES 30

#define DIM_LUMA 2
#define DIM_CHROMA 2

#define UNKNOWN_STATE 999

// TV format chosen by the system, in low memory
#define BOOT_TV_FORMAT (*(u32*)0x800000CC)

#define PHYSICAL(addr) ((u32)(addr) & 0x3FFFFFFF)
#define IN_LOW_16MB(addr) ((addr) < 16 * 1024 * 1024)

#define MAX(a, b) (((a) > (b)) ? (a) : (b))
#define MIN(a, b) (((a) < (b)) ? (a) : (b))
#define CLAMP(value, low, high) (((value) > (high)) ? (high) : (((value) < (low)) ? (low) : (value)))

typedef struct Timing {
    u8 equ;
    u16 acv;
    u16 prbOdd;
    u16 prbEven;
    u16 psbOdd;
    u16 psbEven;
    u8 bs1;
    u8 bs2;
    u8 bs3;
    u8 bs4;
    u16 be1;
    u16 be2;
    u16 be3;
    u16 be4;
    u16 nhlines;
    u16 hlw;
    u8 hsy;
    u8 hcs;
    u8 hce;
    u8 hbe640;
    u16 hbs640;
    u8 hbeCCIR656;
    u16 hbsCCIR656;
} Timing;

typedef struct DisplayState {
    u16 dispPosX;
    u16 dispPosY;
    u16 dispSizeX;
    u16 dispSizeY;
    u16 adjustedDispPosX;
    u16 adjustedDispPosY;
    u16 adjustedDispSizeY;
    u16 adjustedPanPosY;
    u16 adjustedPanSizeY;
    u16 fbSizeX;
    u16 fbSizeY;
    u16 panPosX;
    u16 panPosY;
    u16 panSizeX;
    u16 panSizeY;
    u32 fbMode;
    u32 scanMode;
    u32 tv;
    u8 wordsPerLine;
    u8 stride;
    u8 width;
    u32 bufAddr;
    u32 topField;
    u32 bottomField;
    u8 xOffset;
    BOOL black;
    BOOL threeD;
    u32 rightBufAddr;
    u32 rightTopField;
    u32 rightBottomField;
    Timing* timing;
} DisplayState;

void SIRefreshSamplingRate(void);

static u32 getCurrentFieldEvenOdd(void);
static void GetCurrentDisplayPosition(u32* hct, u32* vct);
static BOOL OnShutdown(BOOL final, u32 event);

const char* __VIVersion = "<< RVL_SDK - VI \trelease build: Feb 27 2009 10:04:46 (0x4302_145) >>";

static BOOL IsInitialized = FALSE;
static volatile u32 vsync_timing_err_cnt = 0;
static volatile u32 vsync_timing_test_flag = 0;
static volatile BOOL __VIDimming_All_Clear = FALSE;
static volatile u32 THD_TIME_TO_DIMMING = 0;
static volatile u32 NEW_TIME_TO_DIMMING = 0;
static volatile u32 THD_TIME_TO_DVD_STOP = 0;
static volatile u32 _gIdleCount_dimming = 0;
static volatile u32 _gIdleCount_dvd = 0;
static volatile BOOL __VIDimmingState = FALSE;
static VIPositionCallback PositionCallback = NULL;
static s16 displayOffsetH = 0;
static s16 displayOffsetV = 0;
static volatile u32 changeMode = 0;
static volatile u64 changed = 0;
static volatile u32 shdwChangeMode = 0;
static volatile u64 shdwChanged = 0;
static u32 FBSet = 0;
static Timing* timingExtra = NULL;

static volatile u32 retraceCount;
static volatile u32 flushFlag;
static volatile u32 flushFlag3in1;
static volatile BOOL __VIDimmingFlag_Enable;
static volatile BOOL __VIDVDStopFlag_Enable;
static volatile VITimeToDIM g_current_time_to_dim;
static volatile u32 __VIDimmingFlag_RF_IDLE;
static volatile u32 __VIDimmingFlag_SI_IDLE;
static OSThreadQueue retraceQueue;
static VIRetraceCallback PreCB;
static VIRetraceCallback PostCB;
static u32 encoderType;
static Timing* CurrTiming;
static u32 CurrTvMode;
static u32 NextBufAddr;
static u32 CurrBufAddr;

static volatile u32 __VIDimmingFlag_DEV_IDLE[NUM_IDLE_DEVICES];
static DisplayState HorVer;
static u16 regs[NUM_REGS];
static u16 shdwRegs[NUM_REGS];

// Extracted from the DOL
static Timing timing[] = {
#include "assets/revolution/vi/timing.typed.inc"
};

static u16 taps[] = {
#include "assets/revolution/vi/taps.typed.inc"
};

GXRenderModeObj GXPal528Prog = {
    VI_TVMODE(VI_PAL, VI_PROGRESSIVE),
    640,
    528,
    528,
    (MAX_WIDTH - 640) / 2,
    (MAX_HEIGHT_PAL - 528) / 2,
    640,
    528,
    VI_XFBMODE_SF,
    FALSE,
    FALSE,
    {{6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}},
    {0, 0, 21, 22, 21, 0, 0},
};

GXRenderModeObj GXPal528ProgSoft = {
    VI_TVMODE(VI_PAL, VI_PROGRESSIVE),
    640,
    528,
    528,
    (MAX_WIDTH - 640) / 2,
    (MAX_HEIGHT_PAL - 528) / 2,
    640,
    528,
    VI_XFBMODE_SF,
    FALSE,
    FALSE,
    {{6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}},
    {8, 8, 10, 12, 10, 8, 8},
};

GXRenderModeObj GXPal524ProgAa = {
    VI_TVMODE(VI_PAL, VI_PROGRESSIVE),
    640,
    264,
    524,
    (MAX_WIDTH - 640) / 2,
    (MAX_HEIGHT_PAL - 528) / 2,
    640,
    524,
    VI_XFBMODE_SF,
    FALSE,
    TRUE,
    {{3, 2}, {9, 6}, {3, 10}, {3, 2}, {9, 6}, {3, 10}, {9, 2}, {3, 6}, {9, 10}, {9, 2}, {3, 6}, {9, 10}},
    {4, 8, 12, 16, 12, 8, 4},
};

static OSShutdownFunctionInfo ShutdownFunctionInfo = {OnShutdown, SHUTDOWN_PRIORITY, NULL, NULL};

static BOOL OnShutdown(BOOL final, u32 event) {
    BOOL ready;
    static BOOL first = TRUE;
    static u32 count;

    if (final == FALSE) {
        switch (event) {
            case 3:
            case OS_SHUTDOWN_EVENT_RESTART:
            case OS_SHUTDOWN_EVENT_SHUTDOWN:
                if (first) {
                    VISetRGBModeImm();
                    VIFlush();
                    count = retraceCount;
                    first = FALSE;
                    ready = FALSE;
                } else {
                    if (count == retraceCount) {
                        ready = FALSE;
                    } else {
                        ready = TRUE;
                    }
                }
                break;
            case OS_SHUTDOWN_EVENT_LAUNCH_APP:
            case OS_SHUTDOWN_EVENT_FATAL:
            case OS_SHUTDOWN_EVENT_MENU_LAUNCH:
            case OS_SHUTDOWN_EVENT_RETURN_TO_MENU:
                __VISetGamma1_0();
                ready = TRUE;
                break;
        }
    } else {
        ready = TRUE;
    }
    return ready;
}

static s32 FirstChangedReg(u64 mask) {
    u32 high;
    u32 low;
    s32 zeros;

    high = (u32)(mask >> 32);
    low = (u32)(mask & 0xFFFFFFFF);
    zeros = __cntlzw(high);
    if (zeros < 32) {
        return zeros;
    }
    return 32 + __cntlzw(low);
}

static BOOL VISetRegs(void) {
    s32 index;

    if (!(shdwChangeMode == 1 && getCurrentFieldEvenOdd() == 0)) {
        while (shdwChanged) {
            index = FirstChangedReg(shdwChanged);
            __VIRegs[index] = shdwRegs[index];
            shdwChanged &= ~REG_BIT(index);
        }
        shdwChangeMode = 0;
        CurrTiming = HorVer.timing;
        CurrTvMode = HorVer.tv;
        CurrBufAddr = NextBufAddr;
        return TRUE;
    } else {
        return FALSE;
    }
}

#define SET_DIMMING_TIME(MINUTES)                                                                                      \
    switch (g_current_time_to_dim) {                                                                                   \
        case VI_DIM_10_MINUTES:                                                                                        \
            NEW_TIME_TO_DIMMING = MINUTES(10);                                                                         \
            break;                                                                                                     \
        case VI_DIM_15_MINUTES:                                                                                        \
            NEW_TIME_TO_DIMMING = MINUTES(15);                                                                         \
            break;                                                                                                     \
        default:                                                                                                       \
            NEW_TIME_TO_DIMMING = MINUTES(5);                                                                          \
            break;                                                                                                     \
    }

static void __VIRetraceHandler(__OSInterrupt interrupt, OSContext* context) {
    OSContext exceptionContext;
    u16 reg;
    u32 pending = 0;
    u32 flag;
    static u32 old_dtvStatus = UNKNOWN_STATE;
    static u32 old_tvtype = UNKNOWN_STATE;
    u32 now_dtvStatus = 0;
    u32 now_tvtype = 0;
    static BOOL __VIDimmingFlag_Enable_old = TRUE;
    static BOOL __VIDVDStopFlag_Enable_old = TRUE;
    u32 i;
    static u32 DimmingON_Pending = 0;
    static u32 DimmingOFF_Pending = 0;

    reg = __VIRegs[DI0_HI];
    if (reg & DI_STATUS) {
        __VIRegs[DI0_HI] = (u16)(reg & ~DI_STATUS);
        pending |= 1;
    }
    reg = __VIRegs[DI1_HI];
    if (reg & DI_STATUS) {
        __VIRegs[DI1_HI] = (u16)(reg & ~DI_STATUS);
        pending |= 2;
    }
    reg = __VIRegs[DI2_HI];
    if (reg & DI_STATUS) {
        __VIRegs[DI2_HI] = (u16)(reg & ~DI_STATUS);
        pending |= 4;
    }
    reg = __VIRegs[DI3_HI];
    if (reg & DI_STATUS) {
        __VIRegs[DI3_HI] = (u16)(reg & ~DI_STATUS);
        pending |= 8;
    }
    reg = __VIRegs[DI3_HI];

    // Interrupts 2 and 3 belong to the light gun
    if ((pending & 4) || (pending & 8)) {
        OSClearContext(&exceptionContext);
        OSSetCurrentContext(&exceptionContext);
        if (PositionCallback) {
            s16 x, y;

            __VIGetCurrentPosition(&x, &y);
            (*PositionCallback)(x, y);
        }
        OSClearContext(&exceptionContext);
        OSSetCurrentContext(context);
        return;
    }

    retraceCount++;

    OSClearContext(&exceptionContext);
    OSSetCurrentContext(&exceptionContext);
    if (PreCB) {
        (*PreCB)(retraceCount);
    }

    if (vsync_timing_test_flag) {
        u32 hcount, vcount;

        GetCurrentDisplayPosition(&hcount, &vcount);
        if (!(vcount == 1 || vcount == CurrTiming->nhlines / 2 + 1)) {
            vsync_timing_err_cnt++;
        }
    }

    if (flushFlag) {
        if (VISetRegs()) {
            flushFlag = 0;
            SIRefreshSamplingRate();
        }
    }

    now_dtvStatus = VIGetDTVStatus();
    if (now_dtvStatus != old_dtvStatus) {
        __VISetYUVSEL((u8)now_dtvStatus);
    }
    old_dtvStatus = now_dtvStatus;

    now_tvtype = VIGetTvFormat();
    if (now_tvtype != old_tvtype) {
        if (now_tvtype == VI_EURGB60) {
            __VISetFilter4EURGB60(TRUE);
        } else {
            __VISetFilter4EURGB60(FALSE);
        }

        switch (now_tvtype) {
            case VI_PAL:
                SET_DIMMING_TIME(MINUTES_50HZ);
                THD_TIME_TO_DVD_STOP = MINUTES_50HZ(DVD_STOP_MINUTES);
                break;
            default:
                SET_DIMMING_TIME(MINUTES_60HZ);
                THD_TIME_TO_DVD_STOP = MINUTES_60HZ(DVD_STOP_MINUTES);
                break;
        }
        _gIdleCount_dimming = 0;
        _gIdleCount_dvd = 0;
    }
    old_tvtype = now_tvtype;

    if (flushFlag3in1) {
        while (Vdac_Flag_Changed) {
            flag = (u32)__cntlzw(Vdac_Flag_Changed);
            flag = (u32)(1 << (31 - flag));
            switch (flag) {
                case VDAC_CGMS:
                    __VISetCGMS();
                    break;
                case VDAC_WSS:
                    __VISetWSS();
                    break;
                case VDAC_CLOSED_CAPTION:
                    __VISetClosedCaption();
                    break;
                case VDAC_MACROVISION:
                    __VISetMacrovision();
                    break;
                case VDAC_GAMMA:
                    __VISetGamma();
                    break;
                case VDAC_TRAP_FILTER:
                    __VISetTrapFilter();
                    break;
                case VDAC_RGB_OVERDRIVE:
                    __VISetRGBOverDrive();
                    break;
                case VDAC_RGB_MODE:
                    __VISetRGBModeImm();
                    break;
            }
            Vdac_Flag_Changed &= ~flag;
        }
        flushFlag3in1 = 0;
    }

    if (PostCB) {
        OSClearContext(&exceptionContext);
        (*PostCB)(retraceCount);
    }

    OSWakeupThread(&retraceQueue);
    OSClearContext(&exceptionContext);
    OSSetCurrentContext(context);

    if (__VIDimming_All_Clear == TRUE) {
        if (__OSSetVIForceDimming(FALSE, 0, 0) == TRUE) {
            __VIDimming_All_Clear = FALSE;
            _gIdleCount_dimming = 0;
        }
    }

    for (i = 0; i < NUM_IDLE_DEVICES; i++) {
        if (__VIDimmingFlag_DEV_IDLE[i] == 0) {
            __VIDimmingFlag_DEV_IDLE[0] = 0;
            break;
        }
    }

    if (__VIDimmingFlag_RF_IDLE && __VIDimmingFlag_SI_IDLE && __VIDimmingFlag_DEV_IDLE[0]) {
        if (__VIDimmingFlag_Enable == TRUE && _gIdleCount_dimming < 0xFFFFFFFF) {
            _gIdleCount_dimming++;
        }
        if (__VIDVDStopFlag_Enable == TRUE && _gIdleCount_dvd < 0xFFFFFFFF) {
            _gIdleCount_dvd++;
        }
    } else {
        if (_gIdleCount_dimming >= THD_TIME_TO_DIMMING) {
            DimmingOFF_Pending = 1;
        }
        if (_gIdleCount_dvd >= THD_TIME_TO_DVD_STOP) {
            __DVDRestartMotor();
        }
        _gIdleCount_dimming = 0;
        _gIdleCount_dvd = 0;
        THD_TIME_TO_DIMMING = NEW_TIME_TO_DIMMING;
    }

    if (__VIDimmingFlag_Enable_old != __VIDimmingFlag_Enable) {
        if (__VIDimmingFlag_Enable == FALSE) {
            if (_gIdleCount_dimming >= THD_TIME_TO_DIMMING) {
                DimmingOFF_Pending = 1;
            }
        }
        _gIdleCount_dimming = 0;
        THD_TIME_TO_DIMMING = NEW_TIME_TO_DIMMING;
    }

    if (_gIdleCount_dimming == THD_TIME_TO_DIMMING) {
        DimmingON_Pending = 1;
    }
    if (DimmingOFF_Pending) {
        if (__OSSetVIForceDimming(FALSE, DIM_LUMA, DIM_CHROMA) == TRUE) {
            DimmingOFF_Pending = 0;
            __VIDimmingState = FALSE;
        }
    }
    if (DimmingON_Pending) {
        if (__OSSetVIForceDimming(TRUE, DIM_LUMA, DIM_CHROMA) == TRUE) {
            DimmingON_Pending = 0;
            __VIDimmingState = TRUE;
        }
    }

    if (__VIDVDStopFlag_Enable_old != __VIDVDStopFlag_Enable) {
        if (__VIDVDStopFlag_Enable == FALSE) {
            if (_gIdleCount_dvd >= THD_TIME_TO_DVD_STOP) {
                __DVDRestartMotor();
            }
        }
        _gIdleCount_dvd = 0;
    }
    if (_gIdleCount_dvd == THD_TIME_TO_DVD_STOP) {
        __DVDStopMotorAsync(&__DVDStopMotorCommandBlock, NULL);
    }

    __VIDimmingFlag_RF_IDLE = 1;
    __VIDimmingFlag_SI_IDLE = 1;
    for (i = 0; i < NUM_IDLE_DEVICES; i++) {
        __VIDimmingFlag_DEV_IDLE[i] = 1;
    }
    __VIDimmingFlag_Enable_old = __VIDimmingFlag_Enable;
    __VIDVDStopFlag_Enable_old = __VIDVDStopFlag_Enable;

    if (NEW_TIME_TO_DIMMING > _gIdleCount_dimming && __VIDimmingState == FALSE) {
        THD_TIME_TO_DIMMING = NEW_TIME_TO_DIMMING;
    }
}

VIRetraceCallback VISetPreRetraceCallback(VIRetraceCallback callback) {
    BOOL enabled;
    VIRetraceCallback previous = PreCB;

    enabled = OSDisableInterrupts();
    PreCB = callback;
    OSRestoreInterrupts(enabled);
    return previous;
}

VIRetraceCallback VISetPostRetraceCallback(VIRetraceCallback callback) {
    BOOL enabled;
    VIRetraceCallback previous = PostCB;

    enabled = OSDisableInterrupts();
    PostCB = callback;
    OSRestoreInterrupts(enabled);
    return previous;
}

static Timing* getTiming(u32 mode) {
    switch (mode) {
        case VI_TVMODE(VI_NTSC, VI_INTERLACE):
            return &timing[0];
        case VI_TVMODE(VI_NTSC, VI_NON_INTERLACE):
            return &timing[1];
        case VI_TVMODE(VI_PAL, VI_INTERLACE):
            return &timing[2];
        case VI_TVMODE(VI_PAL, VI_NON_INTERLACE):
            return &timing[3];
        case VI_TVMODE(VI_EURGB60, VI_INTERLACE):
            return &timing[0];
        case VI_TVMODE(VI_EURGB60, VI_NON_INTERLACE):
            return &timing[1];
        case VI_TVMODE(VI_MPAL, VI_INTERLACE):
            return &timing[4];
        case VI_TVMODE(VI_MPAL, VI_NON_INTERLACE):
            return &timing[5];
        case VI_TVMODE(VI_NTSC, VI_PROGRESSIVE):
        case VI_TVMODE(VI_MPAL, VI_PROGRESSIVE):
        case VI_TVMODE(VI_EURGB60, VI_PROGRESSIVE):
            return &timing[6];
        case VI_TVMODE(VI_NTSC, VI_3D):
            return &timing[7];
        case VI_TVMODE(VI_DEBUG_PAL, VI_INTERLACE):
            return &timing[2];
        case VI_TVMODE(VI_DEBUG_PAL, VI_NON_INTERLACE):
            return &timing[3];
        case VI_TVMODE(VI_GCA, VI_INTERLACE):
            return &timing[8];
        case VI_TVMODE(VI_GCA, VI_PROGRESSIVE):
            return &timing[9];
        case VI_TVMODE(VI_PAL, VI_PROGRESSIVE):
            return &timing[10];
        case VI_TVMODE(VI_EXTRA, VI_INTERLACE):
        case VI_TVMODE(VI_EXTRA, VI_NON_INTERLACE):
        case VI_TVMODE(VI_EXTRA, VI_PROGRESSIVE):
        case VI_TVMODE(VI_HD720, VI_PROGRESSIVE):
            return timingExtra;
    }
    return NULL;
}

void __VIInit(u32 mode) {
    Timing* tm;
    u32 scanMode;
    u32 tv, tvForReg;
    volatile u32 i;
    u16 hct;
    u16 vct;

    scanMode = mode & 3;
    tv = mode >> 2;
    BOOT_TV_FORMAT = tv;
    tm = getTiming(mode);

    __VIRegs[DCR] = 2;
    for (i = 0; i < 1000; i++) {
    }
    __VIRegs[DCR] = 0;

    __VIRegs[HTR0_LO] = (u16)FIELD(tm->hlw, 0);
    __VIRegs[HTR0_HI] = (u16)(FIELD(tm->hce, 0) | FIELD(tm->hcs, 8));
    __VIRegs[HTR1_LO] = (u16)(FIELD(tm->hsy, 0) | FIELD(tm->hbe640 & 0x1FF, 7));
    __VIRegs[HTR1_HI] = (u16)(FIELD(tm->hbe640 >> 9, 0) | FIELD(tm->hbs640, 1));
    if (encoderType == 0) {
        __VIRegs[HBE] = (u16)(FIELD(tm->hbeCCIR656, 0) | FIELD(1, 15));
        __VIRegs[HBS] = (u16)FIELD(tm->hbsCCIR656, 0);
    }

    __VIRegs[VTR] = (u16)(FIELD(tm->equ, 0) | FIELD(0, 4));
    __VIRegs[VTO_LO] = (u16)FIELD(tm->prbOdd + tm->acv * 2 - 2, 0);
    __VIRegs[VTO_HI] = (u16)FIELD(tm->psbOdd + 2, 0);
    __VIRegs[VTE_LO] = (u16)FIELD(tm->prbEven + tm->acv * 2 - 2, 0);
    __VIRegs[VTE_HI] = (u16)FIELD(tm->psbEven + 2, 0);
    __VIRegs[BBO_LO] = (u16)(FIELD(tm->bs1, 0) | FIELD(tm->be1, 5));
    __VIRegs[BBO_HI] = (u16)(FIELD(tm->bs3, 0) | FIELD(tm->be3, 5));
    __VIRegs[BBE_LO] = (u16)(FIELD(tm->bs2, 0) | FIELD(tm->be2, 5));
    __VIRegs[BBE_HI] = (u16)(FIELD(tm->bs4, 0) | FIELD(tm->be4, 5));
    __VIRegs[HSW] = (u16)(FIELD(DEFAULT_STRIDE, 0) | FIELD(DEFAULT_STRIDE, 8));

    __VIRegs[DI1_LO] = 1;
    __VIRegs[DI1_HI] = (u16)(FIELD(1, 0) | FIELD(1, 12) | FIELD(0, 15));
    hct = (u16)(tm->hlw + 1);
    vct = (u16)(tm->nhlines / 2 + 1);
    __VIRegs[DI0_LO] = (u16)hct;
    __VIRegs[DI0_HI] = (u16)(FIELD(vct, 0) | FIELD(1, 12) | FIELD(0, 15));

    switch (tv) {
        case VI_PAL:
        case VI_MPAL:
        case VI_DEBUG:
            tvForReg = tv;
            break;
        default:
            tvForReg = VI_NTSC;
            break;
    }

    if (scanMode == VI_INTERLACE || scanMode == VI_NON_INTERLACE) {
        __VIRegs[DCR] = (u16)(FIELD(1, 0) | FIELD(0, 1) | FIELD(scanMode & 1, 2) | FIELD(0, 3) | FIELD(0, 4) |
                             FIELD(0, 6) | FIELD(tvForReg, 8));
        __VIRegs[VICLK] = 0;
    } else {
        __VIRegs[DCR] = (u16)(FIELD(1, 0) | FIELD(0, 1) | FIELD(1, 2) | FIELD(0, 3) | FIELD(0, 4) | FIELD(0, 6) |
                             FIELD(tvForReg, 8));
        __VIRegs[VICLK] = 1;
    }
}

static void AdjustPosition(u16 acv) {
    s32 coeff, frac;

    HorVer.adjustedDispPosX =
        (u16)CLAMP((s16)HorVer.dispPosX + displayOffsetH, 0, MAX_WIDTH - HorVer.dispSizeX);

    coeff = (HorVer.fbMode == VI_XFBMODE_SF) ? 2 : 1;
    frac = HorVer.dispPosY & 1;
    HorVer.adjustedDispPosY = (u16)MAX((s16)HorVer.dispPosY + displayOffsetV, frac);

// Lines cut off at the top and at the bottom of the screen
#define TOP_CUT MIN((s16)HorVer.dispPosY + displayOffsetV - frac, 0)
#define BOTTOM_CUT                                                                                                     \
    MAX((s16)HorVer.dispPosY + (s16)HorVer.dispSizeY + displayOffsetV - ((s16)acv * 2 - frac), 0)

    HorVer.adjustedDispSizeY = (u16)(HorVer.dispSizeY + TOP_CUT - BOTTOM_CUT);
    HorVer.adjustedPanPosY = (u16)(HorVer.panPosY - TOP_CUT / coeff);
    HorVer.adjustedPanSizeY = (u16)(HorVer.panSizeY + TOP_CUT / coeff - BOTTOM_CUT / coeff);
}

static void ImportAdjustingValues(void) {
    displayOffsetH = SCGetDisplayOffsetH();
    displayOffsetV = 0;
}

void VIInit(void) {
    u16 dcr;
    u32 value, tv, bootTv;

    if (IsInitialized) {
        return;
    }
    OSRegisterVersion(__VIVersion);
    IsInitialized = TRUE;

    if (!(__VIRegs[DCR] & DCR_ENABLE)) {
        __VIInit(VI_TVMODE(VI_NTSC, VI_INTERLACE));
    }

    retraceCount = 0;
    changed = 0;
    shdwChanged = 0;
    changeMode = 0;
    shdwChangeMode = 0;
    flushFlag = 0;
    flushFlag3in1 = 0;

    __VIRegs[FCT0_LO] = (u16)(FIELD(taps[0], 0) | FIELD(taps[1] & 0x3F, 10));
    __VIRegs[FCT0_HI] = (u16)(FIELD(taps[1] >> 6, 0) | FIELD(taps[2], 4));
    __VIRegs[FCT1_LO] = (u16)(FIELD(taps[3], 0) | FIELD(taps[4] & 0x3F, 10));
    __VIRegs[FCT1_HI] = (u16)(FIELD(taps[4] >> 6, 0) | FIELD(taps[5], 4));
    __VIRegs[FCT2_LO] = (u16)(FIELD(taps[6], 0) | FIELD(taps[7] & 0x3F, 10));
    __VIRegs[FCT2_HI] = (u16)(FIELD(taps[7] >> 6, 0) | FIELD(taps[8], 4));
    __VIRegs[FCT3_LO] = (u16)(FIELD(taps[9], 0) | FIELD(taps[10], 8));
    __VIRegs[FCT3_HI] = (u16)(FIELD(taps[11], 0) | FIELD(taps[12], 8));
    __VIRegs[FCT4_LO] = (u16)(FIELD(taps[13], 0) | FIELD(taps[14], 8));
    __VIRegs[FCT4_HI] = (u16)(FIELD(taps[15], 0) | FIELD(taps[16], 8));
    __VIRegs[FCT5_LO] = (u16)(FIELD(taps[17], 0) | FIELD(taps[18], 8));
    __VIRegs[FCT5_HI] = (u16)(FIELD(taps[19], 0) | FIELD(taps[20], 8));
    __VIRegs[FCT6_LO] = (u16)(FIELD(taps[21], 0) | FIELD(taps[22], 8));
    __VIRegs[FCT6_HI] = (u16)(FIELD(taps[23], 0) | FIELD(taps[24], 8));
    __VIRegs[HSCALE] = DEFAULT_WIDTH;

    ImportAdjustingValues();
    bootTv = BOOT_TV_FORMAT;
    dcr = __VIRegs[DCR];
    HorVer.scanMode = VIGetScanMode();
    HorVer.tv = ((u32)dcr & 0x300) >> 8;
    if (bootTv == VI_EURGB60 || (bootTv == VI_PAL && HorVer.tv == VI_NTSC)) {
        HorVer.tv = VI_EURGB60;
    }
    tv = (HorVer.tv == VI_DEBUG) ? VI_NTSC : HorVer.tv;
    HorVer.timing = getTiming(VI_TVMODE(tv, HorVer.scanMode));
    regs[DCR] = dcr;
    CurrTiming = HorVer.timing;
    CurrTvMode = HorVer.tv;

    HorVer.dispSizeX = DEFAULT_WIDTH;
    HorVer.dispSizeY = (u16)(CurrTiming->acv * 2);
    HorVer.dispPosX = (u16)((MAX_WIDTH - HorVer.dispSizeX) / 2);
    HorVer.dispPosY = 0;
    AdjustPosition(CurrTiming->acv);
    HorVer.fbSizeX = DEFAULT_WIDTH;
    HorVer.fbSizeY = (u16)(CurrTiming->acv * 2);
    HorVer.panPosX = 0;
    HorVer.panPosY = 0;
    HorVer.panSizeX = DEFAULT_WIDTH;
    HorVer.panSizeY = (u16)(CurrTiming->acv * 2);
    HorVer.fbMode = VI_XFBMODE_SF;
    HorVer.wordsPerLine = DEFAULT_STRIDE;
    HorVer.stride = DEFAULT_STRIDE;
    HorVer.width = DEFAULT_STRIDE;
    HorVer.xOffset = 0;
    HorVer.black = TRUE;
    HorVer.threeD = FALSE;

    OSInitThreadQueue(&retraceQueue);

    value = __VIRegs[DI0_HI];
    value = SET_FIELD(value, DI_STATUS, 0, 15);
    __VIRegs[DI0_HI] = (u16)value;
    value = __VIRegs[DI1_HI];
    value = SET_FIELD(value, DI_STATUS, 0, 15);
    __VIRegs[DI1_HI] = (u16)value;

    PreCB = (VIRetraceCallback)NULL;
    PostCB = (VIRetraceCallback)NULL;
    __OSSetInterruptHandler(VI_INTERRUPT, __VIRetraceHandler);
    __OSUnmaskInterrupts(0x80000000u >> VI_INTERRUPT);
    OSRegisterShutdownFunction(&ShutdownFunctionInfo);

    switch (VIGetTvFormat()) {
        case VI_PAL:
            THD_TIME_TO_DIMMING = MINUTES_50HZ(5);
            NEW_TIME_TO_DIMMING = MINUTES_50HZ(5);
            THD_TIME_TO_DVD_STOP = MINUTES_50HZ(DVD_STOP_MINUTES);
            break;
        default:
            THD_TIME_TO_DIMMING = MINUTES_60HZ(5);
            NEW_TIME_TO_DIMMING = MINUTES_60HZ(5);
            THD_TIME_TO_DVD_STOP = MINUTES_60HZ(DVD_STOP_MINUTES);
            break;
    }

    _gIdleCount_dimming = 0;
    _gIdleCount_dvd = 0;
    g_current_time_to_dim = VI_DIM_5_MINUTES;
    __VIDimming_All_Clear = TRUE;
    __VIDimmingState = FALSE;
    VIEnableDimming(TRUE);
    VIEnableDVDStopMotor(FALSE);
    __VISetRevolutionModeSimple();
}

void VIWaitForRetrace(void) {
    BOOL enabled;
    u32 count;

    enabled = OSDisableInterrupts();
    count = retraceCount;
    do {
        OSSleepThread(&retraceQueue);
    } while (count == retraceCount);
    OSRestoreInterrupts(enabled);
}

static void setInterruptRegs(Timing* tm) {
    u16 vct, hct, odd;

    vct = (u16)(tm->nhlines / 2);
    odd = (u16)(tm->nhlines % 2);
    hct = (u16)(odd ? tm->hlw : (u16)0);
    vct++;
    hct++;
    SET_REG(DI0_LO, (u16)hct);
    SET_REG(DI0_HI, (u16)(FIELD(vct, 0) | FIELD(1, 12) | FIELD(0, 15)));
}

static void setPicConfig(u16 fbSizeX, u32 fbMode, u16 panPosX, u16 panSizeX, u8* wordsPerLine, u8* stride, u8* width,
                         u8* xOffset) {
    *wordsPerLine = (u8)((fbSizeX + 15) / 16);
    *stride = (u8)((fbMode == VI_XFBMODE_SF) ? *wordsPerLine : (u8)(2 * *wordsPerLine));
    *xOffset = (u8)(panPosX % 16);
    *width = (u8)((*xOffset + panSizeX + 15) / 16);
    SET_REG(HSW, (u16)(FIELD(*stride, 0) | FIELD(*width, 8)));
}

static void setBBIntervalRegs(Timing* tm) {
    u16 value;

    value = (u16)(FIELD(tm->bs1, 0) | FIELD(tm->be1, 5));
    SET_REG(BBO_LO, value);
    value = (u16)(FIELD(tm->bs3, 0) | FIELD(tm->be3, 5));
    SET_REG(BBO_HI, value);
    value = (u16)(FIELD(tm->bs2, 0) | FIELD(tm->be2, 5));
    SET_REG(BBE_LO, value);
    value = (u16)(FIELD(tm->bs4, 0) | FIELD(tm->be4, 5));
    SET_REG(BBE_HI, value);
}

static void setScalingRegs(u16 panSizeX, u16 dispSizeX, BOOL threeD) {
    u32 scale;

    panSizeX = (u16)(threeD ? panSizeX * 2 : panSizeX);
    if (panSizeX < dispSizeX) {
        scale = (256 * (u32)panSizeX + (u32)dispSizeX - 1) / (u32)dispSizeX;
        SET_REG(HSR, (u16)(FIELD(scale, 0) | FIELD(1, 12)));
        SET_REG(HSCALE, (u16)FIELD(panSizeX, 0));
    } else {
        SET_REG(HSR, (u16)(FIELD(256, 0) | FIELD(0, 12)));
    }
}

static void calcFbbs(u32 bufAddr, u16 panPosX, u16 panPosY, u8 wordsPerLine, u32 fbMode, u16 dispPosY, u32* top,
                     u32* bottom) {
    u32 bytesPerLine, xWords;

    xWords = (u32)panPosX / 16;
    bytesPerLine = (u32)wordsPerLine * 32;
    *top = bufAddr + xWords * 32 + bytesPerLine * panPosY;
    *bottom = (fbMode == VI_XFBMODE_SF) ? *top : (*top + bytesPerLine);

    if (dispPosY % 2 == 1) {
        u32 swap = *top;

        *top = *bottom;
        *bottom = swap;
    }

    *top = PHYSICAL(*top);
    *bottom = PHYSICAL(*bottom);
}

static void setFbbRegs(DisplayState* display, u32* top, u32* bottom, u32* rightTop, u32* rightBottom) {
    u32 shifted;

    calcFbbs(display->bufAddr, display->panPosX, display->adjustedPanPosY, display->wordsPerLine, display->fbMode,
             display->adjustedDispPosY, top, bottom);
    if (display->threeD) {
        calcFbbs(display->rightBufAddr, display->panPosX, display->adjustedPanPosY, display->wordsPerLine,
                 display->fbMode, display->adjustedDispPosY, rightTop, rightBottom);
    }

    if (IN_LOW_16MB(*top) && IN_LOW_16MB(*bottom) && IN_LOW_16MB(*rightTop) && IN_LOW_16MB(*rightBottom)) {
        shifted = 0;
    } else {
        shifted = 1;
    }
    if (shifted) {
        *top >>= 5;
        *bottom >>= 5;
        *rightTop >>= 5;
        *rightBottom >>= 5;
    }

    SET_REG(TFBL_LO, (u16)(*top & 0xFFFF));
    SET_REG(TFBL_HI, (u16)((*top >> 16) | display->xOffset << 8 | shifted << 12));
    SET_REG(BFBL_LO, (u16)(*bottom & 0xFFFF));
    SET_REG(BFBL_HI, (u16)(*bottom >> 16));
    if (display->threeD) {
        SET_REG(TFBR_LO, *rightTop & 0xFFFF);
        SET_REG(TFBR_HI, *rightTop >> 16);
        SET_REG(BFBR_LO, *rightBottom & 0xFFFF);
        SET_REG(BFBR_HI, *rightBottom >> 16);
    }
}

static void setHorizontalRegs(Timing* tm, u16 dispPosX, u16 dispSizeX) {
    u32 hbe, hbs, hbeLow, hbeHigh;

    SET_REG(HTR0_LO, (u16)tm->hlw);
    SET_REG(HTR0_HI, (u16)(tm->hce | tm->hcs << 8));

    if (HorVer.tv == VI_HD720) {
        hbe = (u32)(tm->hbe640 + 172);
        hbs = tm->hbs640;
    } else {
        hbe = (u32)(tm->hbe640 - 40 + dispPosX);
        hbs = (u32)(tm->hbs640 + 40 + dispPosX - (MAX_WIDTH - dispSizeX));
    }
    hbeLow = hbe & 0x1FF;
    hbeHigh = hbe >> 9;
    SET_REG(HTR1_LO, (u16)(tm->hsy | hbeLow << 7));
    SET_REG(HTR1_HI, (u16)(hbeHigh | hbs << 1));
}

static void setVerticalRegs(u16 dispPosY, u16 dispSizeY, u8 equ, u16 acv, u16 prbOdd, u16 prbEven, u16 psbOdd,
                            u16 psbEven, BOOL black) {
    u16 actualPrbOdd, actualPrbEven, actualPsbOdd, actualPsbEven, actualAcv, c, d;

    if (HorVer.scanMode == VI_PROGRESSIVE || HorVer.scanMode == VI_3D) {
        c = 1;
        d = 2;
    } else {
        c = 2;
        d = 1;
    }

    if (dispPosY % 2 == 0) {
        actualPrbOdd = (u16)(prbOdd + d * dispPosY);
        actualPsbOdd = (u16)(psbOdd + d * ((c * acv - dispSizeY) - dispPosY));
        actualPrbEven = (u16)(prbEven + d * dispPosY);
        actualPsbEven = (u16)(psbEven + d * ((c * acv - dispSizeY) - dispPosY));
    } else {
        actualPrbOdd = (u16)(prbEven + d * dispPosY);
        actualPsbOdd = (u16)(psbEven + d * ((c * acv - dispSizeY) - dispPosY));
        actualPrbEven = (u16)(prbOdd + d * dispPosY);
        actualPsbEven = (u16)(psbOdd + d * ((c * acv - dispSizeY) - dispPosY));
    }

    actualAcv = (u16)(dispSizeY / c);
    if (black) {
        actualPrbOdd += 2 * actualAcv - 2;
        actualPsbOdd += 2;
        actualPrbEven += 2 * actualAcv - 2;
        actualPsbEven += 2;
        actualAcv = 0;
    }

    SET_REG(VTR, (u16)(equ | actualAcv << 4));
    SET_REG(VTO_LO, (u16)actualPrbOdd);
    SET_REG(VTO_HI, (u16)actualPsbOdd);
    SET_REG(VTE_LO, (u16)actualPrbEven);
    SET_REG(VTE_HI, (u16)actualPsbEven);
}

static void PrintDebugPalCaution(void) {
    static u32 message = 0;

    if (message == 0) {
        message = 1;
        OSReport("***************************************\n");
        OSReport(" ! ! ! C A U T I O N ! ! !             \n");
        OSReport("This TV format \"DEBUG_PAL\" is only for \n");
        OSReport("temporary solution until PAL DAC board \n");
        OSReport("is available. Please do NOT use this   \n");
        OSReport("mode in real games!!!                  \n");
        OSReport("***************************************\n");
    }
}

#define IS_PAL_CONSOLE(tv) ((tv) == VI_PAL || (tv) == VI_EURGB60)
#define IS_NOT_PAL_CONSOLE(tv) ((tv) != VI_PAL && (tv) != VI_EURGB60)

#define DISPLAY_HEIGHT()                                                                                               \
    (u16)((HorVer.scanMode == VI_PROGRESSIVE)   ? HorVer.panSizeY                                                      \
          : (HorVer.scanMode == VI_3D)          ? HorVer.panSizeY                                                      \
          : (HorVer.fbMode == VI_XFBMODE_SF)    ? (u16)(2 * HorVer.panSizeY)                                           \
                                                : HorVer.panSizeY)

void VIConfigure(const GXRenderModeObj* mode) {
    Timing* tm;
    u32 dcr, clock;
    BOOL enabled;
    u32 scanMode, bootTv, gameTv;

    enabled = OSDisableInterrupts();
    scanMode = (u32)mode->viTVmode & 3;
    if (HorVer.scanMode != scanMode) {
        changeMode = 1;
        HorVer.scanMode = scanMode;
    }

    gameTv = (u32)mode->viTVmode >> 2;
    bootTv = BOOT_TV_FORMAT;
    if (gameTv == VI_DEBUG_PAL) {
        PrintDebugPalCaution();
    }
    if ((IS_NOT_PAL_CONSOLE(bootTv) && IS_PAL_CONSOLE(gameTv)) ||
        (IS_PAL_CONSOLE(bootTv) && IS_NOT_PAL_CONSOLE(gameTv))) {
        OSPanic("vi.c", 2651, "VIConfigure(): Tried to change mode from (%d) to (%d), which is forbidden\n", bootTv,
                gameTv);
    }
    if (gameTv == VI_NTSC || gameTv == VI_MPAL) {
        HorVer.tv = bootTv;
    } else {
        HorVer.tv = gameTv;
    }

    HorVer.dispPosX = mode->viXOrigin;
    HorVer.dispPosY = (u16)((HorVer.scanMode == VI_NON_INTERLACE) ? (u16)(mode->viYOrigin * 2) : mode->viYOrigin);
    HorVer.dispSizeX = mode->viWidth;
    HorVer.fbSizeX = mode->fbWidth;
    HorVer.fbSizeY = mode->xfbHeight;
    HorVer.fbMode = mode->xFBmode;
    HorVer.panSizeX = HorVer.fbSizeX;
    HorVer.panSizeY = HorVer.fbSizeY;
    HorVer.panPosX = 0;
    HorVer.panPosY = 0;
    HorVer.dispSizeY = DISPLAY_HEIGHT();
    HorVer.threeD = (HorVer.scanMode == VI_3D) ? TRUE : FALSE;

    tm = getTiming(VI_TVMODE(HorVer.tv, HorVer.scanMode));
    HorVer.timing = tm;
    AdjustPosition(tm->acv);
    setInterruptRegs(tm);

    dcr = regs[DCR];
    clock = regs[VICLK];
    if (HorVer.scanMode == VI_PROGRESSIVE || HorVer.scanMode == VI_3D) {
        dcr = SET_FIELD(dcr, 0x4, 1, 2);
        if (HorVer.tv == VI_HD720) {
            clock = SET_FIELD(clock, 0x1, 0, 0);
        } else {
            clock = SET_FIELD(clock, 0x1, 1, 0);
        }
    } else {
        dcr = SET_FIELD(dcr, 0x4, HorVer.scanMode & 1, 2);
        clock = SET_FIELD(clock, 0x1, 0, 0);
    }
    dcr = SET_FIELD(dcr, 0x8, HorVer.threeD, 3);
    if (HorVer.tv == VI_PAL || HorVer.tv == VI_MPAL || HorVer.tv == VI_DEBUG) {
        dcr = SET_FIELD(dcr, 0x300, HorVer.tv, 8);
    } else {
        dcr = SET_FIELD(dcr, 0x300, 0, 8);
    }
    regs[DCR] = (u16)dcr;
    regs[VICLK] = (u16)clock;
    changed |= REG_BIT(DCR);
    changed |= REG_BIT(VICLK);

    setScalingRegs(HorVer.panSizeX, HorVer.dispSizeX, HorVer.threeD);
    setHorizontalRegs(tm, HorVer.adjustedDispPosX, HorVer.dispSizeX);
    setBBIntervalRegs(tm);
    setPicConfig(HorVer.fbSizeX, HorVer.fbMode, HorVer.panPosX, HorVer.panSizeX, &HorVer.wordsPerLine,
                 &HorVer.stride, &HorVer.width, &HorVer.xOffset);
    if (FBSet) {
        setFbbRegs(&HorVer, &HorVer.topField, &HorVer.bottomField, &HorVer.rightTopField, &HorVer.rightBottomField);
    }
    setVerticalRegs(HorVer.adjustedDispPosY, HorVer.adjustedDispSizeY, tm->equ, tm->acv, tm->prbOdd, tm->prbEven,
                    tm->psbOdd, tm->psbEven, HorVer.black);
    OSRestoreInterrupts(enabled);
}

void VIConfigurePan(u16 x, u16 y, u16 width, u16 height) {
    BOOL enabled;
    Timing* tm;

    enabled = OSDisableInterrupts();
    HorVer.panPosX = x;
    HorVer.panPosY = y;
    HorVer.panSizeX = width;
    HorVer.panSizeY = height;
    HorVer.dispSizeY = DISPLAY_HEIGHT();
    tm = HorVer.timing;
    AdjustPosition(tm->acv);
    setScalingRegs(HorVer.panSizeX, HorVer.dispSizeX, HorVer.threeD);
    setPicConfig(HorVer.fbSizeX, HorVer.fbMode, HorVer.panPosX, HorVer.panSizeX, &HorVer.wordsPerLine,
                 &HorVer.stride, &HorVer.width, &HorVer.xOffset);
    if (FBSet) {
        setFbbRegs(&HorVer, &HorVer.topField, &HorVer.bottomField, &HorVer.rightTopField, &HorVer.rightBottomField);
    }
    setVerticalRegs(HorVer.adjustedDispPosY, HorVer.dispSizeY, tm->equ, tm->acv, tm->prbOdd, tm->prbEven, tm->psbOdd,
                    tm->psbEven, HorVer.black);
    OSRestoreInterrupts(enabled);
}

void VIFlush(void) {
    BOOL enabled;
    s32 index;

    enabled = OSDisableInterrupts();
    shdwChangeMode |= changeMode;
    changeMode = 0;
    shdwChanged |= changed;
    while (changed) {
        index = FirstChangedReg(changed);
        shdwRegs[index] = regs[index];
        changed &= ~REG_BIT(index);
    }
    flushFlag = 1;
    flushFlag3in1 = 1;
    NextBufAddr = HorVer.bufAddr;
    OSRestoreInterrupts(enabled);
}

void VISetNextFrameBuffer(void* buffer) {
    BOOL enabled = OSDisableInterrupts();

    HorVer.bufAddr = (u32)buffer;
    FBSet = 1;
    setFbbRegs(&HorVer, &HorVer.topField, &HorVer.bottomField, &HorVer.rightTopField, &HorVer.rightBottomField);
    OSRestoreInterrupts(enabled);
}

void VISetBlack(BOOL black) {
    BOOL enabled;
    Timing* tm;

    enabled = OSDisableInterrupts();
    HorVer.black = black;
    tm = HorVer.timing;
    setVerticalRegs(HorVer.adjustedDispPosY, HorVer.dispSizeY, tm->equ, tm->acv, tm->prbOdd, tm->prbEven, tm->psbOdd,
                    tm->psbEven, HorVer.black);
    OSRestoreInterrupts(enabled);
}

u32 VIGetRetraceCount(void) {
    return retraceCount;
}

static void GetCurrentDisplayPosition(u32* hct, u32* vct) {
    u32 hcount, previous, vcount;

    vcount = (u32)(__VIRegs[DPV] & 0x7FF);
    do {
        previous = vcount;
        hcount = (u32)(__VIRegs[DPH] & 0x7FF);
        vcount = (u32)(__VIRegs[DPV] & 0x7FF);
    } while (previous != vcount);
    *hct = hcount;
    *vct = vcount;
}

static u32 getCurrentHalfLine(void) {
    u32 hcount;
    u32 vcount;

    GetCurrentDisplayPosition(&hcount, &vcount);
    return ((vcount - 1) << 1) + ((hcount - 1) / CurrTiming->hlw);
}

static u32 getCurrentFieldEvenOdd(void) {
    return (getCurrentHalfLine() < CurrTiming->nhlines) ? 1u : 0u;
}

u32 VIGetCurrentLine(void) {
    u32 halfLine;
    Timing* tm;
    BOOL enabled;

    tm = CurrTiming;
    enabled = OSDisableInterrupts();
    halfLine = getCurrentHalfLine();
    OSRestoreInterrupts(enabled);
    if (halfLine >= tm->nhlines) {
        halfLine -= tm->nhlines;
    }
    return halfLine >> 1;
}

u32 VIGetTvFormat(void) {
    u32 format;
    BOOL enabled;

    enabled = OSDisableInterrupts();
    switch (CurrTvMode) {
        case VI_NTSC:
        case VI_DEBUG:
        case VI_GCA:
        case VI_EXTRA:
        case VI_HD720:
            format = VI_NTSC;
            break;
        case VI_PAL:
        case VI_DEBUG_PAL:
            format = VI_PAL;
            break;
        case VI_EURGB60:
        case VI_MPAL:
            format = CurrTvMode;
            break;
        default:
            break;
    }
    OSRestoreInterrupts(enabled);
    return format;
}

u32 VIGetScanMode(void) {
    u32 scanMode;
    BOOL enabled;

    enabled = OSDisableInterrupts();
    if (((u32)__VIRegs[VICLK] & VICLK_54MHZ) == 1) {
        scanMode = VI_PROGRESSIVE;
    } else {
        if ((((u32)__VIRegs[DCR] & 0x4) >> 2) == 0) {
            scanMode = VI_INTERLACE;
        } else {
            scanMode = VI_NON_INTERLACE;
        }
    }
    OSRestoreInterrupts(enabled);
    return scanMode;
}

u32 VIGetDTVStatus(void) {
    u32 status;
    BOOL enabled;

    enabled = OSDisableInterrupts();
    status = (u32)__VIRegs[VISEL] & VISEL_MASK;
    OSRestoreInterrupts(enabled);
    return status & VISEL_COMPONENT;
}

#define FIRST_LINE(prb) (CurrTiming->equ * 3 + CurrTiming->prb)
#define FIELD_LINE(prb) (halfLine - CurrTiming->equ * 3 - CurrTiming->prb)

void __VIDisplayPositionToXY(u32 hct, u32 vct, s16* x, s16* y) {
    u32 halfLine = ((vct - 1) << 1) + ((hct - 1) / CurrTiming->hlw);

    if (HorVer.scanMode == VI_INTERLACE) {
        if (halfLine < CurrTiming->nhlines) {
            if (halfLine < FIRST_LINE(prbOdd)) {
                *y = -1;
            } else if (halfLine >= CurrTiming->nhlines - CurrTiming->psbOdd) {
                *y = -1;
            } else {
                *y = (s16)(FIELD_LINE(prbOdd) & ~1);
            }
        } else {
            halfLine -= CurrTiming->nhlines;
            if (halfLine < FIRST_LINE(prbEven)) {
                *y = -1;
            } else if (halfLine >= CurrTiming->nhlines - CurrTiming->psbEven) {
                *y = -1;
            } else {
                *y = (s16)((FIELD_LINE(prbEven) & ~1) + 1);
            }
        }
    } else if (HorVer.scanMode == VI_NON_INTERLACE) {
        if (halfLine >= CurrTiming->nhlines) {
            halfLine -= CurrTiming->nhlines;
        }
        if (halfLine < FIRST_LINE(prbOdd)) {
            *y = -1;
        } else if (halfLine >= CurrTiming->nhlines - CurrTiming->psbOdd) {
            *y = -1;
        } else {
            *y = (s16)(FIELD_LINE(prbOdd) & ~1);
        }
    } else if (HorVer.scanMode == VI_PROGRESSIVE) {
        if (halfLine < CurrTiming->nhlines) {
            if (halfLine < FIRST_LINE(prbOdd)) {
                *y = -1;
            } else if (halfLine >= CurrTiming->nhlines - CurrTiming->psbOdd) {
                *y = -1;
            } else {
                *y = (s16)FIELD_LINE(prbOdd);
            }
        } else {
            halfLine -= CurrTiming->nhlines;
            if (halfLine < FIRST_LINE(prbEven)) {
                *y = -1;
            } else if (halfLine >= CurrTiming->nhlines - CurrTiming->psbEven) {
                *y = -1;
            } else {
                *y = (s16)(FIELD_LINE(prbEven) & ~1);
            }
        }
    }
    *x = (s16)(hct - 1);
}

void __VIGetCurrentPosition(s16* x, s16* y) {
    u32 hcount;
    u32 vcount;

    GetCurrentDisplayPosition(&hcount, &vcount);
    __VIDisplayPositionToXY(hcount, vcount, x, y);
}

BOOL VIEnableDimming(BOOL enable) {
    u8 mode;
    BOOL previous = __VIDimmingFlag_Enable;

    if (enable == TRUE) {
        mode = SCGetScreenSaverMode();
        if (mode == 0) {
            enable = FALSE;
        }
    }
    __VIDimmingFlag_Enable = enable;
    return previous;
}

VITimeToDIM VISetTimeToDimming(VITimeToDIM time) {
    VITimeToDIM previous = g_current_time_to_dim;

    g_current_time_to_dim = time;
    switch (VIGetTvFormat()) {
        case VI_PAL:
            SET_DIMMING_TIME(MINUTES_50HZ);
            break;
        default:
            SET_DIMMING_TIME(MINUTES_60HZ);
            break;
    }
    return previous;
}

BOOL VIResetDimmingCount(void) {
    __VIResetDev0Idle();
    return TRUE;
}

BOOL VIEnableDVDStopMotor(BOOL enable) {
    BOOL previous = __VIDVDStopFlag_Enable;

    __VIDVDStopFlag_Enable = enable;
    return previous;
}

BOOL __VIResetRFIdle(void) {
    __VIDimmingFlag_RF_IDLE = 0;
    return TRUE;
}

BOOL __VIResetSIIdle(void) {
    __VIDimmingFlag_SI_IDLE = 0;
    return TRUE;
}

BOOL __VIResetDev0Idle(void) {
    __VIDimmingFlag_DEV_IDLE[0] = 0;
    return TRUE;
}
