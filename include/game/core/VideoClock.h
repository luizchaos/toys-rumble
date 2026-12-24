#ifndef GAME_CORE_VIDEOCLOCK_H
#define GAME_CORE_VIDEOCLOCK_H

#include "types.h"

// Time measured in video retraces. There are 3000 ticks per second, a multiple of 50 Hz and 60 Hz.
namespace VideoClock {

u32 GetRetraceCount();
void WaitRetrace();
int GetRetraceTicks();
int GetFrameTicks();

} // namespace VideoClock

#endif
