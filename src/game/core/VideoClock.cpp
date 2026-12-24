#include "game/core/VideoClock.h"

#include "revolution/vi.h"

#define TICKS_PER_SECOND 3000

namespace VideoClock {

u32 GetRetraceCount() {
    return VIGetRetraceCount();
}

void WaitRetrace() {
    VIWaitForRetrace();
}

int GetRetraceTicks() {
    int retracesPerSecond = VIGetTvFormat() == VI_PAL ? 50 : 60;
    return TICKS_PER_SECOND / retracesPerSecond;
}

// The game always runs at 60 frames per second
int GetFrameTicks() {
    return TICKS_PER_SECOND / 60;
}

} // namespace VideoClock
