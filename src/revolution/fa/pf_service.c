#include "revolution/fa_internal.h"

u16 FaReadLittle16(const u8* data) {
    return (u16)(data[1] << 8 | data[0]);
}

void FaSwapWide(u8* text, u32 size) {
    u32 i;
    s8 first;
    for (i = 0; i < size; i += sizeof(u16)) {
        first = ((s8*)text)[i];
        text[i] = text[i + 1];
        text[i + 1] = first;
    }
}
