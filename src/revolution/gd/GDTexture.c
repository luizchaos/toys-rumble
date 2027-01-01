#include "revolution/gd.h"

#include "revolution/os.h"
#include "revolution/os/OSAddress.h"

// The registers of each texture
u8 GDTexMode0Registers[8] = {0x80, 0x81, 0x82, 0x83, 0xA0, 0xA1, 0xA2, 0xA3};
u8 GDTexMode1Registers[8] = {0x84, 0x85, 0x86, 0x87, 0xA4, 0xA5, 0xA6, 0xA7};
u8 GDTexImage0Registers[8] = {0x88, 0x89, 0x8A, 0x8B, 0xA8, 0xA9, 0xAA, 0xAB};
u8 GDTexImage1Registers[8] = {0x8C, 0x8D, 0x8E, 0x8F, 0xAC, 0xAD, 0xAE, 0xAF};
u8 GDTexImage2Registers[8] = {0x90, 0x91, 0x92, 0x93, 0xB0, 0xB1, 0xB2, 0xB3};
u8 GDTexImage3Registers[8] = {0x94, 0x95, 0x96, 0x97, 0xB4, 0xB5, 0xB6, 0xB7};

// From the filters of GX to the ones of the hardware
u8 GDTexFilters[] = {0, 4, 1, 5, 2, 6};

#define REGISTER(number) ((u32)(number) << 24)
#define WRITE_MASK(mask) ((u32)((0xFE << 24) | (mask))) // For the next register
#define REGISTER_TEXCOORD0_S 0x30
#define REGISTER_TEXCOORD0_T 0x31
#define TMEM_SIZE 0x100000

void GDSetTexLookupMode(GXTexMapID map, GXTexWrapMode wrapS, GXTexWrapMode wrapT, GXTexFilter minFilter,
                        GXTexFilter magFilter, f32 minLod, f32 maxLod, f32 lodBias, GXBool biasClamp, GXBool edgeLod,
                        GXAnisotropy maxAnisotropy) {
    GDWriteBPCmd((u32)wrapS << 0 | (u32)wrapT << 2 | (u32)(magFilter == GX_LINEAR) << 4 |
                 (u32)GDTexFilters[minFilter] << 5 | (u32)!edgeLod << 8 | (u32)(u8)(s8)(lodBias * 32.0f) << 9 |
                 (u32)maxAnisotropy << 19 | (u32)biasClamp << 21 | REGISTER(GDTexMode0Registers[map]));
    GDWriteBPCmd((u32)(u8)(minLod * 16.0f) << 0 | (u32)(u8)(maxLod * 16.0f) << 8 | REGISTER(GDTexMode1Registers[map]));
}

void GDSetTexImgAttr(GXTexMapID map, u16 width, u16 height, GXTexFmt format) {
    GDWriteBPCmd((u32)(width - 1) << 0 | (u32)(height - 1) << 10 | (u32)format << 20 |
                 REGISTER(GDTexImage0Registers[map]));
}

void GDSetTexImgPtr(GXTexMapID map, void* image) {
    GDWriteBPCmd((u32)(OSCachedToPhysical(image) >> 5) << 0 | REGISTER(GDTexImage3Registers[map]));
}

// The smaller images of the texture go to the odd part
void GDSetTexCached(GXTexMapID map, u32 tmemEven, GXTexCacheSize sizeEven, u32 tmemOdd, GXTexCacheSize sizeOdd) {
    GDWriteBPCmd((u32)(tmemEven >> 5) << 0 | (u32)(sizeEven + 3) << 15 | (u32)(sizeEven + 3) << 18 | (u32)0 << 21 |
                 REGISTER(GDTexImage1Registers[map]));
    if (sizeOdd != GX_TEXCACHE_NONE && tmemOdd < TMEM_SIZE) {
        GDWriteBPCmd((u32)(tmemOdd >> 5) << 0 | (u32)(sizeOdd + 3) << 15 | (u32)(sizeOdd + 3) << 18 |
                     REGISTER(GDTexImage2Registers[map]));
    }
}

void GDSetTexCoordScale(GXTexCoordID coord, u16 scaleS, u16 scaleT) {
    GDWriteBPCmd(WRITE_MASK(0x00FFFF));
    GDWriteBPCmd((u32)(scaleS - 1) << 0 | REGISTER(REGISTER_TEXCOORD0_S + coord * 2));
    GDWriteBPCmd(WRITE_MASK(0x00FFFF));
    GDWriteBPCmd((u32)(scaleT - 1) << 0 | REGISTER(REGISTER_TEXCOORD0_T + coord * 2));
}
