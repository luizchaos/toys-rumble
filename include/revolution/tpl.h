#ifndef REVOLUTION_TPL_H
#define REVOLUTION_TPL_H

#include "revolution/gx.h"
#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

// A file with textures and their palettes. The file has offsets, which TPLBind turns into pointers.

typedef struct TPLHeader {
    u16 height;
    u16 width;
    u32 format;
    void* data;
    GXTexWrapMode wrapS;
    GXTexWrapMode wrapT;
    GXTexFilter minFilter;
    GXTexFilter magFilter;
    f32 lodBias;
    u8 edgeLodEnable;
    u8 minLod;
    u8 maxLod;
    u8 unpacked;
} TPLHeader;

typedef struct TPLClutHeader {
    u16 numEntries;
    u8 unpacked;
    u8 padding;
    GXTlutFmt format;
    void* data;
} TPLClutHeader;

typedef struct TPLDescriptor {
    TPLHeader* textureHeader;
    TPLClutHeader* clutHeader;
} TPLDescriptor;

typedef struct TPLPalette {
    u32 versionNumber;
    u32 numDescriptors;
    TPLDescriptor* descriptorArray;
} TPLPalette;

void TPLBind(TPLPalette* palette);
TPLDescriptor* TPLGet(TPLPalette* palette, u32 index);
void TPLGetGXTexObjFromPalette(TPLPalette* palette, GXTexObj* object, u32 index);

#ifdef __cplusplus
}
#endif

#endif
