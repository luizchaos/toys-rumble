#include "revolution/fa_internal.h"

const u8 kFaNameChars[96] = {
    // clang-format off
    1, 3, 0, 3, 3, 3, 3, 3, 3, 3, 0, 1, 1, 3, 3, 0, // 0x20: not " * /
    3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 0, 1, 0, 1, 0, 0, // 0x30: not : < > ?
    3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, // 0x40
    3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 1, 0, 1, 3, 3, // 0x50: not the backslash
    3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, // 0x60
    3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 0, 3, 3, 0, // 0x70: not |
    // clang-format on
};

s32 FaPackWidths(s16 narrow, s16 wide) {
    return (narrow << 16) + wide;
}

void FaUnpackWidths(s32 widths, s16* narrow, s16* wide) {
    *narrow = (u32)widths >> 16;
    *wide = widths;
}
