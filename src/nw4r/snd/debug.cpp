#include "nw4r/snd.h"

namespace nw4r {
namespace snd {
namespace detail {

enum WarningBit {
    WARNING_BIT_SEQSOUND = 1 << 0,
    WARNING_BIT_STRMSOUND = 1 << 1,
    WARNING_BIT_WAVESOUND = 1 << 2,
    WARNING_BIT_SEQTRACK = 1 << 3,
    WARNING_BIT_STRMCHANNEL = 1 << 4,
    WARNING_BIT_ALL = WARNING_BIT_SEQSOUND | WARNING_BIT_STRMSOUND | WARNING_BIT_WAVESOUND | WARNING_BIT_SEQTRACK |
                      WARNING_BIT_STRMCHANNEL,
};

u32 sWarnings = WARNING_BIT_ALL;

u32 GetWarningBits(DebugWarningFlag flag) {
    u32 bits = 0;
    switch (flag) {
    case DEBUG_WARNING_NOT_ENOUGH_INSTANCE:
        bits = WARNING_BIT_ALL;
        break;
    case DEBUG_WARNING_NOT_ENOUGH_SEQSOUND:
        bits = WARNING_BIT_SEQSOUND;
        break;
    case DEBUG_WARNING_NOT_ENOUGH_STRMSOUND:
        bits = WARNING_BIT_STRMSOUND;
        break;
    case DEBUG_WARNING_NOT_ENOUGH_WAVESOUND:
        bits = WARNING_BIT_WAVESOUND;
        break;
    case DEBUG_WARNING_NOT_ENOUGH_SEQTRACK:
        bits = WARNING_BIT_SEQTRACK;
        break;
    case DEBUG_WARNING_NOT_ENOUGH_STRMCHANNEL:
        bits = WARNING_BIT_STRMCHANNEL;
        break;
    }
    return bits;
}

} // namespace detail

void Debug_SetWarningFlag(DebugWarningFlag flag, bool enable) {
    u32 bits = detail::GetWarningBits(flag);
    if (enable) {
        detail::sWarnings |= bits;
    } else {
        detail::sWarnings &= ~bits;
    }
}

} // namespace snd
} // namespace nw4r
