#include "nw4r/g3d_res.h"

namespace nw4r {
namespace g3d {
namespace detail {

void Copy32ByteBlocks(register void* target, register const void* source, register u32 size) {
    register float a, b, c, d;
    for (size /= 32; size > 0; size--) {
        asm {
            lfd a, 0(source)
            stfd a, 0(target)
            lfd b, 8(source)
            stfd b, 8(target)
            lfd c, 16(source)
            stfd c, 16(target)
            lfd d, 24(source)
            stfd d, 24(target)
        }
        target = static_cast<u8*>(target) + 32;
        source = static_cast<const u8*>(source) + 32;
    }
}

void ZeroMemory32ByteBlocks(register void* target, register u32 size) {
    register float zero = 0.0f;
    for (size /= 32; size > 0; size--) {
        asm {
            psq_st zero, 0(target), 0, 0
            psq_st zero, 8(target), 0, 0
            psq_st zero, 16(target), 0, 0
            psq_st zero, 24(target), 0, 0
        }
        target = static_cast<u8*>(target) + 32;
    }
}

void ZeroMemory16ByteBlocks(register void* target, register u32 size) {
    register float zero = 0.0f;
    for (size /= 16; size > 0; size--) {
        asm {
            psq_st zero, 0(target), 0, 0
            psq_st zero, 8(target), 0, 0
        }
        target = static_cast<u8*>(target) + 16;
    }
}

} // namespace detail
} // namespace g3d
} // namespace nw4r
