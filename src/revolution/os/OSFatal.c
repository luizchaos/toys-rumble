#include "revolution/base/PPCArch.h"
#include "revolution/exi.h"
#include "revolution/gx.h"
#include "revolution/hw_regs.h"
#include "revolution/os/OSArena.h"
#include "revolution/os/OSCache.h"
#include "revolution/os/OSError.h"
#include "revolution/os/OSException.h"
#include "revolution/os/OSFont.h"
#include "revolution/os/OSInterrupt.h"
#include "revolution/os/OSReset.h"
#include "revolution/os/OSThread.h"
#include "revolution/os/OSTime.h"
#include "revolution/vi.h"
#include "string.h"

#define OSPhysicalToCached(paddr) ((void*)((u32)(paddr) + 0x80000000))

#define SCREEN_WIDTH 640
#define SCREEN_HEIGHT 480
#define FRAME_BUFFER_SIZE (SCREEN_WIDTH * SCREEN_HEIGHT * 2)
#define VI_MAX_WIDTH 720
#define VI_MAX_HEIGHT_PAL 574

#define CELL_SIZE 24
#define TEXT_LEFT 48
#define TEXT_TOP 100
#define FONT_SIZE 0xA1004

#define VI_IS_COMPONENT_CONNECTED() (VI_REGS[54] & 1)
#define CLAMP(x, low, high) ((x > high) ? high : ((x < low) ? low : x))

typedef struct FatalScreen {
    GXColor foreground;
    GXColor background;
    const char* msg;
} FatalScreen;

void OSDefaultExceptionHandler(__OSException exception, OSContext* context);
void __OSStopAudioSystem(void);

static FatalScreen FatalParam;
static OSContext FatalContext;

static void Halt(void);

static void ScreenClear(void* frameBuffer, u16 width, u16 height, GXColor yuv) {
    int i;
    int j;
    u8* pixel;

    pixel = frameBuffer;
    for (i = 0; i < height; i++) {
        for (j = 0; j < width; j += 2) {
            *pixel++ = yuv.r;
            *pixel++ = yuv.g;
            *pixel++ = yuv.r;
            *pixel++ = yuv.b;
        }
    }
}

static void ScreenReport(void* frameBuffer, u16 width, u16 height, GXColor yuv, s32 left, s32 top, s32 leading,
                         const char* string) {
    u8* dest;
    s32 advance;
    u32 row;
    u32 rowWord;
    u32 image[CELL_SIZE / 8 * CELL_SIZE];
    u32 column;
    u32 word;
    u8 luma;
    u32 pixel;
    s32 x;

next_line:
    if (height - CELL_SIZE < top) {
        return;
    }

    dest = (u8*)frameBuffer + (top * width + left) * 2;
    x = left;
    while (*string) {
        if (*string == '\n') {
            ++string;
            top += leading;
            goto next_line;
        }
        if (width - TEXT_LEFT < x) {
            top += leading;
            goto next_line;
        }

        for (row = 0; row < CELL_SIZE; row++) {
            rowWord = CELL_SIZE * (row / 8) + (row % 8);
            image[rowWord] = 0;
            image[rowWord + 8] = 0;
            image[rowWord + 16] = 0;
        }
        string = OSGetFontTexel(string, image, 0, CELL_SIZE / 4, &advance);

        for (row = 0; row < CELL_SIZE; row++) {
            rowWord = CELL_SIZE * (row / 8) + (row % 8);
            for (column = 0; column < CELL_SIZE; column++) {
                word = rowWord + 8 * (column / 8);
                luma = (u8)((image[word] >> ((7 - (column % 8)) * 4)) & 0xF);
                if (0 < luma) {
                    luma = (u8)(16 + ((255 - 16) * luma * yuv.r) / 255 / 15);
                    pixel = row * width + column;
                    dest[pixel * 2] = luma;
                    if ((x + column) & 1) {
                        dest[pixel * 2 - 1] = yuv.g;
                        dest[pixel * 2 + 1] = yuv.b;
                    } else {
                        dest[pixel * 2 - 1] = yuv.b;
                        dest[pixel * 2 + 1] = yuv.g;
                    }
                }
            }
        }
        dest += advance * 2;
        x += advance;
    }
}

static void ConfigureVideo(u16 width, u16 height) {
    GXRenderModeObj mode;

    mode.fbWidth = width;
    mode.efbHeight = SCREEN_HEIGHT;
    mode.xfbHeight = height;
    mode.viXOrigin = (VI_MAX_WIDTH - SCREEN_WIDTH) / 2;
    mode.viWidth = SCREEN_WIDTH;
    mode.viHeight = height;

    switch (VIGetTvFormat()) {
    case VI_NTSC:
    case VI_MPAL:
        if (VI_IS_COMPONENT_CONNECTED()) {
            mode.viTVmode = VI_TVMODE(VI_NTSC, VI_PROGRESSIVE);
            mode.viYOrigin = 0;
            mode.xFBmode = VI_XFBMODE_SF;
        } else {
            mode.viTVmode = VI_TVMODE(VI_NTSC, VI_INTERLACE);
            mode.viYOrigin = 0;
            mode.xFBmode = VI_XFBMODE_DF;
        }
        break;
    case VI_EURGB60:
        if (VI_IS_COMPONENT_CONNECTED()) {
            mode.viTVmode = VI_TVMODE(VI_EURGB60, VI_PROGRESSIVE);
            mode.viYOrigin = 0;
            mode.xFBmode = VI_XFBMODE_SF;
        } else {
            mode.viTVmode = VI_TVMODE(VI_EURGB60, VI_INTERLACE);
            mode.viYOrigin = 0;
            mode.xFBmode = VI_XFBMODE_DF;
        }
        break;
    case VI_PAL:
        mode.viTVmode = VI_TVMODE(VI_PAL, VI_INTERLACE);
        mode.viYOrigin = (VI_MAX_HEIGHT_PAL - SCREEN_HEIGHT) / 2;
        mode.xFBmode = VI_XFBMODE_DF;
        break;
    default:
        break;
    }

    VIConfigure(&mode);
    VIConfigurePan(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
}

static GXColor RGB2YUV(GXColor rgb) {
    f32 y;
    f32 cb;
    f32 cr;
    GXColor yuv;

    y = 0.257f * rgb.r + 0.504f * rgb.g + 0.098f * rgb.b + 16.0f + 0.5f;
    cb = -0.148f * rgb.r - 0.291f * rgb.g + 0.439f * rgb.b + 128.0f + 0.5f;
    cr = 0.439f * rgb.r - 0.368f * rgb.g - 0.071f * rgb.b + 128.0f + 0.5f;

    yuv.r = (u8)CLAMP(y, 16, 235);
    yuv.g = (u8)CLAMP(cb, 16, 240);
    yuv.b = (u8)CLAMP(cr, 16, 240);
    yuv.a = 0;
    return yuv;
}

void OSFatal(GXColor foreground, GXColor background, const char* msg) {
    void** fstLocation = OSPhysicalToCached(0);
    u32 count;
    OSTime start;

    OSDisableInterrupts();
    OSDisableScheduler();
    OSClearContext(&FatalContext);
    OSSetCurrentContext(&FatalContext);
    __OSStopAudioSystem();

    VIInit();
    __OSUnmaskInterrupts(0x80);
    VISetBlack(TRUE);
    VIFlush();
    VISetPreRetraceCallback(NULL);
    VISetPostRetraceCallback(NULL);
    OSEnableInterrupts();

    count = VIGetRetraceCount();
    while ((s32)VIGetRetraceCount() - (s32)count < 1) {
    }

    start = OSGetTime();
    while (!__OSCallShutdownFunctions(FALSE, OS_SHUTDOWN_EVENT_FATAL) &&
           OSGetTime() - start < OSMillisecondsToTicks(1000)) {
    }
    OSDisableInterrupts();
    __OSCallShutdownFunctions(TRUE, OS_SHUTDOWN_EVENT_FATAL);

    EXISetExiCallback(0, NULL);
    EXISetExiCallback(2, NULL);
    while (!EXILock(0, 1, NULL)) {
        EXISync(0);
        EXIDeselect(0);
        EXIUnlock(0);
    }
    EXIUnlock(0);
    while ((EXI_REGS[3] & 1) == 1) {
    }

    __OSSetExceptionHandler(OS_EXCEPTION_DECREMENTER, OSDefaultExceptionHandler);
    GXAbortFrame();

    OSSetArenaLo((void*)0x81400000);
    if (fstLocation[14] == NULL) {
        OSSetArenaHi(*(void**)OSPhysicalToCached(0x3110));
    } else {
        OSSetArenaHi(fstLocation[14]);
    }

    FatalParam.foreground = foreground;
    FatalParam.background = background;
    FatalParam.msg = msg;
    OSSwitchFiber((u32)Halt, (u32)OSGetArenaHi());
}

static void Halt(void) {
    const char* msg;
    u32 count;
    OSFontHeader* font;
    void* frameBuffer;
    u32 length;
    FatalScreen* screen;

    OSEnableInterrupts();

    screen = &FatalParam;
    msg = screen->msg;
    length = strlen(msg) + 1;
    screen->msg = memmove(OSAllocFromMEM1ArenaLo(length, 32), msg, length);

    font = OSAllocFromMEM1ArenaLo(FONT_SIZE, 32);
    OSLoadFont(font, OSGetArenaLo());

    frameBuffer = OSAllocFromMEM1ArenaLo(FRAME_BUFFER_SIZE, 32);
    ScreenClear(frameBuffer, SCREEN_WIDTH, SCREEN_HEIGHT, RGB2YUV(screen->background));
    VISetNextFrameBuffer(frameBuffer);
    ConfigureVideo(SCREEN_WIDTH, SCREEN_HEIGHT);
    VIFlush();
    count = VIGetRetraceCount();
    while ((s32)VIGetRetraceCount() - (s32)count < 2) {
    }

    ScreenReport(frameBuffer, SCREEN_WIDTH, SCREEN_HEIGHT, RGB2YUV(screen->foreground), TEXT_LEFT, TEXT_TOP,
                 font->leading, screen->msg);
    DCFlushRange(frameBuffer, FRAME_BUFFER_SIZE);
    VISetBlack(FALSE);
    VIFlush();
    count = VIGetRetraceCount();
    while ((s32)VIGetRetraceCount() - (s32)count < 1) {
    }

    OSDisableInterrupts();
    OSReport("%s\n", screen->msg);
    PPCHalt();
}
