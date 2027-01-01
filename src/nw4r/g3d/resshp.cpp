#include "nw4r/g3d_res.h"

#include <string.h>

namespace nw4r {
namespace g3d {

ResMdl ResShp::GetParent() const {
    return GetObject<ResMdl>(ref().modelOffset);
}

void ResShp::GXSetArray(GXAttr attribute, const void* base, u8 stride) {
    u8* command = GetResShpPrePrim().ref().arrays[attribute - GX_VA_POS];
    u32 index = attribute != GX_VA_NBT ? attribute - GX_VA_POS : 1;
    detail::ResWriteCPCmd(&command[detail::CP_COMMAND_SIZE * 0], index + detail::CP_ARRAY_BASE,
                          OSCachedToPhysical(base));
    detail::ResWriteCPCmd(&command[detail::CP_COMMAND_SIZE * 1], index + detail::CP_ARRAY_STRIDE, stride);
}

void ResShp::DisableSetArray(GXAttr attribute) {
    u8* command = GetResShpPrePrim().ref().arrays[attribute - GX_VA_POS];
    memset(command, 0, detail::CP_COMMAND_SIZE * 2);
}

ResVtxPos ResShp::GetResVtxPos() const {
    return GetParent().GetResVtxPos(ref().positionId);
}

ResVtxNrm ResShp::GetResVtxNrm() const {
    const ResShpData& data = ref();
    if (data.normalId != -1) {
        return GetParent().GetResVtxNrm(data.normalId);
    }
    return ResVtxNrm(NULL);
}

ResVtxClr ResShp::GetResVtxClr(u32 index) const {
    const ResShpData& data = ref();
    if (data.colorIds[index] != -1) {
        return GetParent().GetResVtxClr(data.colorIds[index]);
    }
    return ResVtxClr(NULL);
}

ResVtxTexCoord ResShp::GetResVtxTexCoord(u32 index) const {
    const ResShpData& data = ref();
    if (data.texCoordIds[index] != -1) {
        return GetParent().GetResVtxTexCoord(data.texCoordIds[index]);
    }
    return ResVtxTexCoord(NULL);
}

ResVtxFurPos ResShp::GetResVtxFurPos() const {
    const ResShpData& data = ref();
    if (data.furPositionId != -1) {
        return GetParent().GetResVtxFurPos(data.furPositionId);
    }
    return ResVtxFurPos(NULL);
}

// Writes the addresses of the arrays in the display list
void ResShp::Init() {
    const void* base;
    u8 stride;
    GetResVtxPos().GetArray(&base, &stride);
    GXSetArray(GX_VA_POS, base, stride);

    ResVtxNrm normals = GetResVtxNrm();
    if (normals.IsValid()) {
        normals.GetArray(&base, &stride);
        GXSetArray(GX_VA_NRM, base, stride);
    }

    u32 i;
    for (i = 0; i < GX_VA_TEX0 - GX_VA_CLR0; i++) {
        ResVtxClr colors = GetResVtxClr(i);
        if (colors.IsValid()) {
            colors.GetArray(&base, &stride);
            GXSetArray(static_cast<GXAttr>(GX_VA_CLR0 + i), base, stride);
        }
    }
    for (i = 0; i < GX_POS_MTX_ARRAY - GX_VA_TEX0; i++) {
        ResVtxTexCoord texCoords = GetResVtxTexCoord(i);
        if (texCoords.IsValid()) {
            texCoords.GetArray(&base, &stride);
            GXSetArray(static_cast<GXAttr>(GX_VA_TEX0 + i), base, stride);
        }
    }

    GetResShpPrePrim().DCStore(false);
    ResShpData& data = ref();
    DC::StoreRangeNoSync(GetPrimDLTag().GetDL(), data.primitives.bufferSize);
}

void ResShp::Terminate() {
    DisableSetArray(GX_VA_POS);
    DisableSetArray(GX_VA_NRM);
    DisableSetArray(GX_VA_CLR0);
    DisableSetArray(GX_VA_CLR1);
    DisableSetArray(GX_VA_TEX0);
    DisableSetArray(GX_VA_TEX1);
    DisableSetArray(GX_VA_TEX2);
    DisableSetArray(GX_VA_TEX3);
    DisableSetArray(GX_VA_TEX4);
    DisableSetArray(GX_VA_TEX5);
    DisableSetArray(GX_VA_TEX6);
    DisableSetArray(GX_VA_TEX7);
}

void ResShp::CallPrePrimitiveDisplayList(bool isSync, bool isSameCache) const {
    const ResTagDL& list = GetPrePrimDLTag();
    if (isSameCache) {
        // Without the formats, which are in the start
        if (isSync) {
            GXCallDisplayList(const_cast<u8*>(list.GetDL() + 32), list.GetCmdSize() - 32);
        } else {
            GXFastCallDisplayList(const_cast<u8*>(list.GetDL() + 32), list.GetCmdSize() - 32);
        }
        return;
    }
    if (isSync) {
        GXCallDisplayList(const_cast<u8*>(list.GetDL()), list.GetCmdSize());
    } else {
        GXFastCallDisplayList(const_cast<u8*>(list.GetDL()), list.GetCmdSize());
    }
}

void ResShp::CallPrimitiveDisplayList(bool isSync) const {
    const ResTagDL& list = GetPrimDLTag();
    if (isSync) {
        GXCallDisplayList(const_cast<u8*>(list.GetDL()), list.GetCmdSize());
    } else {
        GXFastCallDisplayList(const_cast<u8*>(list.GetDL()), list.GetCmdSize());
    }
}

void ResShpPrePrim::DCStore(bool isSync) {
    ResPrePrimDL& data = ref();
    u32 size = sizeof(ResPrePrimDL);
    if (isSync) {
        DC::StoreRange(&data, size);
    } else {
        DC::StoreRangeNoSync(&data, size);
    }
}

void ResShp::DCStore(bool isSync) {
    ResShpData& data = ref();
    u32 size = data.size;
    if (isSync) {
        DC::StoreRange(&data, size);
    } else {
        DC::StoreRangeNoSync(&data, size);
    }
}

} // namespace g3d
} // namespace nw4r
