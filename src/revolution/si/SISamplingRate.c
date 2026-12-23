#include "revolution/os/OSError.h"
#include "revolution/os/OSInterrupt.h"
#include "revolution/si.h"
#include "revolution/vi.h"

#define MAX_SAMPLING_RATE 11

#define VICLK 0x36

volatile u16 __VIRegs[59] : 0xCC002000;

typedef struct PollTiming {
    u16 line;
    u8 count;
} PollTiming;

static u32 SamplingRate;

// Video lines between polls and polls per frame, by sampling rate in milliseconds
static PollTiming XYNTSC[MAX_SAMPLING_RATE + 1] = {
    {246, 2}, {14, 19}, {30, 9}, {44, 6}, {52, 5}, {65, 4}, {87, 3}, {87, 3}, {87, 3}, {131, 2}, {131, 2}, {131, 2},
};

static PollTiming XYPAL[MAX_SAMPLING_RATE + 1] = {
    {296, 2}, {15, 21}, {29, 11}, {45, 7}, {52, 6}, {63, 5}, {78, 4}, {104, 3}, {104, 3}, {104, 3}, {104, 3}, {156, 2},
};

void SISetSamplingRate(u32 msec) {
    PollTiming* timing;
    BOOL progressive;
    BOOL enabled;

    if (msec > MAX_SAMPLING_RATE) {
        msec = MAX_SAMPLING_RATE;
    }

    enabled = OSDisableInterrupts();
    SamplingRate = msec;
    switch (VIGetTvFormat()) {
        case VI_NTSC:
        case VI_MPAL:
        case VI_EURGB60:
            timing = XYNTSC;
            break;
        case VI_PAL:
            timing = XYPAL;
            break;
        default:
            OSReport("SISetSamplingRate: unknown TV format. Use default.");
            msec = 0;
            timing = XYNTSC;
            break;
    }

    progressive = __VIRegs[VICLK] & 1;
    SISetXY((progressive ? 2 : 1) * timing[msec].line, timing[msec].count);
    OSRestoreInterrupts(enabled);
}

void SIRefreshSamplingRate(void) {
    SISetSamplingRate(SamplingRate);
}
