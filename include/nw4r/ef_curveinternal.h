#ifndef NW4R_EF_CURVEINTERNAL_H
#define NW4R_EF_CURVEINTERNAL_H

#include "nw4r/ef_res.h"

namespace nw4r {
namespace ef {

union CurveRandomSeed {
    u32 word;
    u8 bytes[4];
};

inline u32 NextCurveSeed(u32 seed) {
    return seed * 0x343FD + 0x269EC3;
}

// The same values always give the same result, so that a curve can run again
inline u32 HashCurveSeed(u16 objectSeed, u16 curveSeed, u16 index, u32 loop) {
    CurveRandomSeed hash;
    hash.word = (u32)loop * 0x7B929 + (u32)index * 0x371097E7 +
                ((u32)objectSeed * 0x3F81F635 + (u32)curveSeed * 0x30A74193) + 0x4BF53;
    hash.bytes[2] ^= hash.bytes[3];
    hash.bytes[1] ^= hash.bytes[2];
    hash.bytes[0] ^= hash.bytes[1];
    return hash.word;
}

} // namespace ef
} // namespace nw4r

#endif
