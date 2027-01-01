#include "nw4r/math.h"

namespace nw4r {
namespace math {

// The estimation of the processor, with a step of the method of Newton
float FrSqrt(register float x) {
    register float root;
    register float half = 0.5f;
    register float three = 3.0f;
    register float square;
    register float result;

    asm {
        frsqrte root, x
        fmuls square, root, root
        fmuls result, root, half
        fnmsubs square, square, x, three
        fmuls result, square, result
    }
    return result;
}

u32 CntBit1(u32 bits) {
    u32 count = bits - ((bits >> 1) & 0x55555555);
    count = (count & 0x33333333) + ((count >> 2) & 0x33333333);
    count = (count + (count >> 4)) & 0x0F0F0F0F;
    count += count >> 8;
    count += count >> 16;
    return count & 0x3F;
}

} // namespace math
} // namespace nw4r
