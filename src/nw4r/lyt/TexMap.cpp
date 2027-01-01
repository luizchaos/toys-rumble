#include "nw4r/lyt.h"

#include "revolution/tpl.h"

namespace nw4r {
namespace lyt {

void TexMap::Get(GXTexObj* texture) const {
    if (detail::IsCITexelFormat(GetTexelFormat())) {
        const u32 palette = GXGetTexObjTlut(texture);
        GXInitTexObjCI(texture, GetImage(), GetWidth(), GetHeight(), static_cast<GXCITexFmt>(GetTexelFormat()),
                       GetWrapModeS(), GetWrapModeT(), IsMipMap(), palette);
    } else {
        GXInitTexObj(texture, GetImage(), GetWidth(), GetHeight(), GetTexelFormat(), GetWrapModeS(), GetWrapModeT(),
                     IsMipMap());
    }
    GXInitTexObjLOD(texture, GetMinFilter(), GetMagFilter(), GetMinLOD(), GetMaxLOD(), GetLODBias(),
                    IsBiasClampEnable(), IsEdgeLODEnable(), GetAnisotropy());
}

void TexMap::Get(GXTlutObj* palette) const {
    GXInitTlutObj(palette, GetPalette(), GetPaletteFormat(), GetPaletteEntryNum());
}

void TexMap::Set(const GXTexObj& texture) {
    void* image;
    u16 width, height;
    GXTexFmt format;
    GXTexWrapMode wrapS, wrapT;
    u8 mipmap;
    GXGetTexObjAll(&texture, &image, &width, &height, &format, &wrapS, &wrapT, &mipmap);
    SetImage(image);
    SetSize(width, height);
    SetTexelFormat(format);
    SetWrapMode(wrapS, wrapT);
    SetMipMap(mipmap);

    GXTexFilter minFilter, magFilter;
    float minLod, maxLod, lodBias;
    u8 biasClamp, edgeLod;
    GXAnisotropy anisotropy;
    GXGetTexObjLODAll(&texture, &minFilter, &magFilter, &minLod, &maxLod, &lodBias, &biasClamp, &edgeLod, &anisotropy);
    SetFilter(minFilter, magFilter);
    SetLOD(minLod, maxLod);
    SetLODBias(lodBias);
    SetBiasClampEnable(biasClamp);
    SetEdgeLODEnable(edgeLod);
    SetAnisotropy(anisotropy);
}

void TexMap::Set(TPLPalette* file, u32 index) {
    if (reinterpret_cast<u32>(file->descriptorArray) < 0x80000000) { // Still an offset
        TPLBind(file);
    }
    Set(TPLGet(file, index));
}

void TexMap::Set(const TPLDescriptor* image) {
    TPLHeader* header = image->textureHeader;
    SetImage(header->data);
    SetSize(header->width, header->height);
    SetTexelFormat(static_cast<GXTexFmt>(header->format));
    SetWrapMode(header->wrapS, header->wrapT);
    const bool hasMipMap = header->minLod != header->maxLod;
    SetMipMap(hasMipMap);
    SetFilter(header->minFilter, header->magFilter);
    SetLOD(header->minLod, header->maxLod);
    SetLODBias(header->lodBias);
    SetEdgeLODEnable(header->edgeLodEnable);

    TPLClutHeader* palette = image->clutHeader;
    if (palette != NULL) {
        SetPalette(palette->data);
        SetPaletteFormat(palette->format);
        SetPaletteEntryNum(palette->numEntries);
    } else {
        SetPalette(NULL);
        SetPaletteFormat(GX_TL_IA8);
        SetPaletteEntryNum(0);
    }
}

void TexMap::ReplaceImage(TPLPalette* file, u32 index) {
    if (reinterpret_cast<u32>(file->descriptorArray) < 0x80000000) { // Still an offset
        TPLBind(file);
    }
    ReplaceImage(TPLGet(file, index));
}

void TexMap::ReplaceImage(const TPLDescriptor* image) {
    TPLHeader* header = image->textureHeader;
    SetImage(header->data);
    SetSize(header->width, header->height);
    SetTexelFormat(static_cast<GXTexFmt>(header->format));

    TPLClutHeader* palette = image->clutHeader;
    if (palette != NULL) {
        SetPalette(palette->data);
        SetPaletteFormat(palette->format);
        SetPaletteEntryNum(palette->numEntries);
    } else {
        SetPalette(NULL);
        SetPaletteFormat(GX_TL_IA8);
        SetPaletteEntryNum(0);
    }
}

} // namespace lyt
} // namespace nw4r
