#include "trk.h"

u32 TRKGetLength(const s8* text) {
    u32 length = -1;
    u8* c = (u8*)(text - 1);
    do {
        length++;
    } while (*++c);
    return length;
}
