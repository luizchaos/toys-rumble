#include "revolution/tpl.h"

#include "revolution/os/OSError.h"

#define TPL_VERSION 2142000

void TPLBind(TPLPalette* palette) {
    u16 i;

    if (palette->versionNumber != TPL_VERSION) {
        OSPanic("TPL.c", 25, "invalid version number for texture palette");
    }
    palette->descriptorArray = (TPLDescriptor*)((u32)palette->descriptorArray + (u32)palette);
    for (i = 0; i < palette->numDescriptors; i++) {
        if (palette->descriptorArray[i].textureHeader) {
            palette->descriptorArray[i].textureHeader =
                (TPLHeader*)((u32)palette->descriptorArray[i].textureHeader + (u32)palette);
            if (!palette->descriptorArray[i].textureHeader->unpacked) {
                palette->descriptorArray[i].textureHeader->data =
                    (void*)((u32)palette->descriptorArray[i].textureHeader->data + (u32)palette);
                palette->descriptorArray[i].textureHeader->unpacked = TRUE;
            }
        }
        if (palette->descriptorArray[i].clutHeader) {
            palette->descriptorArray[i].clutHeader =
                (TPLClutHeader*)((u32)palette->descriptorArray[i].clutHeader + (u32)palette);
            if (!palette->descriptorArray[i].clutHeader->unpacked) {
                palette->descriptorArray[i].clutHeader->data =
                    (void*)((u32)palette->descriptorArray[i].clutHeader->data + (u32)palette);
                palette->descriptorArray[i].clutHeader->unpacked = TRUE;
            }
        }
    }
}

TPLDescriptor* TPLGet(TPLPalette* palette, u32 index) {
    index %= palette->numDescriptors;
    return &palette->descriptorArray[index];
}

void TPLGetGXTexObjFromPalette(TPLPalette* palette, GXTexObj* object, u32 index) {
    TPLDescriptor* image = TPLGet(palette, index);
    GXBool hasMipMap = image->textureHeader->minLod != image->textureHeader->maxLod ? TRUE : FALSE;

    GXInitTexObj(object, image->textureHeader->data, image->textureHeader->width, image->textureHeader->height,
                 (GXTexFmt)image->textureHeader->format, image->textureHeader->wrapS, image->textureHeader->wrapT,
                 hasMipMap);
    GXInitTexObjLOD(object, image->textureHeader->minFilter, image->textureHeader->magFilter,
                    image->textureHeader->minLod, image->textureHeader->maxLod, image->textureHeader->lodBias, FALSE,
                    image->textureHeader->edgeLodEnable, GX_ANISO_1);
}
