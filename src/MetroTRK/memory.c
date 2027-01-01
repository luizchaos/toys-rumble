#include "trk.h"

// Some memories accept only whole words

static inline u8 ReadByte(const void* address) {
    const u32* word = (const u32*)((u32)address & ~3);
    u32 offset = (const u8*)address - (const u8*)word;
    return *word >> ((3 - offset) * 8);
}

static inline void WriteByte(void* address, u32 value) {
    u32 offset;
    u32 shift;
    u32* word;
    u32 mask;
    word = (u32*)((u32)address & ~3);
    offset = (u8*)address - (u8*)word;
    shift = (3 - offset) * 8;
    mask = 0xFFu << shift;
    *word = (*word & ~mask) | ((value << shift) & mask);
}

void* TRKCopyMemory(void* dst, const void* src, u32 size) {
    u8* to = dst;
    const u8* from = src;
    while (size--) {
        WriteByte(to++, ReadByte(from++));
    }
    return dst;
}

void* TRKFillMemory(void* dst, int value, u32 size) {
    u8* to = dst;
    u8 byte = (u8)value;
    while (size--) {
        u32 offset;
        u32 shift;
        u32 mask;
        u32* word;
        word = (u32*)((u32)to & ~3);
        offset = to - (u8*)word;
        shift = (3 - offset) * 8;
        mask = 0xFFu << shift;
        *word = (*word & ~mask) | (((u32)byte << shift) & mask);
        to++;
    }
    return dst;
}
