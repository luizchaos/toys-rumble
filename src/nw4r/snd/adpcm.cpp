#include "nw4r/snd_voice.h"

namespace nw4r {
namespace snd {
namespace detail {

s16 DecodeDspAdpcm(AXPBADPCM* state, u8 bits) {
    s16 last = state->yn1;
    s16 previous = state->yn2;
    s16 scale = 1 << (state->predScale & 0x0F);
    s16 value = bits << 12;
    int index = state->predScale >> 4;
    s16 lastCoef = state->coefs[index][0];
    s16 previousCoef = state->coefs[index][1];

    s32 sample = lastCoef * last;
    sample += previousCoef * previous;
    sample += scale * (value >> 1);
    sample >>= 10;
    sample += 1;
    sample >>= 1;
    if (sample > 32767) {
        sample = 32767;
    } else if (sample < -32768) {
        sample = -32768;
    }

    state->yn2 = state->yn1;
    state->yn1 = sample;
    return sample;
}

} // namespace detail
} // namespace snd
} // namespace nw4r
