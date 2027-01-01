#include "nw4r/g3d_res.h"

namespace nw4r {
namespace g3d {

ResFile ResMdl::GetParent() const {
    return GetObject<ResFile>(ref().fileOffset);
}

const u8* ResMdl::GetResByteCode(const char* name) const {
    return static_cast<u8*>(GetObject<ResDic>(ref().byteCodeDictionaryOffset)[name]);
}

ResNode ResMdl::GetResNode(const char* name) const {
    return ResNode(GetObject<ResDic>(ref().nodeDictionaryOffset)[name]);
}

ResNode ResMdl::GetResNode(const ResName name) const {
    return ResNode(GetObject<ResDic>(ref().nodeDictionaryOffset)[name]);
}

ResNode ResMdl::GetResNode(int index) const {
    return ResNode(GetObject<ResDic>(ref().nodeDictionaryOffset)[index]);
}

ResNode ResMdl::GetResNode(u32 index) const {
    return ResNode(GetObject<ResDic>(ref().nodeDictionaryOffset)[index]);
}

u32 ResMdl::GetResNodeNumEntries() const {
    return GetObject<ResDic>(ref().nodeDictionaryOffset).GetNumData();
}

ResVtxPos ResMdl::GetResVtxPos(const ResName name) const {
    return ResVtxPos(GetObject<ResDic>(ref().positionDictionaryOffset)[name]);
}

ResVtxPos ResMdl::GetResVtxPos(int index) const {
    return ResVtxPos(GetObject<ResDic>(ref().positionDictionaryOffset)[index]);
}

ResVtxPos ResMdl::GetResVtxPos(u32 index) const {
    return ResVtxPos(GetObject<ResDic>(ref().positionDictionaryOffset)[index]);
}

u32 ResMdl::GetResVtxPosNumEntries() const {
    return GetObject<ResDic>(ref().positionDictionaryOffset).GetNumData();
}

ResVtxNrm ResMdl::GetResVtxNrm(const ResName name) const {
    return ResVtxNrm(GetObject<ResDic>(ref().normalDictionaryOffset)[name]);
}

ResVtxNrm ResMdl::GetResVtxNrm(int index) const {
    return ResVtxNrm(GetObject<ResDic>(ref().normalDictionaryOffset)[index]);
}

ResVtxNrm ResMdl::GetResVtxNrm(u32 index) const {
    return ResVtxNrm(GetObject<ResDic>(ref().normalDictionaryOffset)[index]);
}

u32 ResMdl::GetResVtxNrmNumEntries() const {
    return GetObject<ResDic>(ref().normalDictionaryOffset).GetNumData();
}

ResVtxClr ResMdl::GetResVtxClr(const ResName name) const {
    return ResVtxClr(GetObject<ResDic>(ref().colorDictionaryOffset)[name]);
}

ResVtxClr ResMdl::GetResVtxClr(int index) const {
    return ResVtxClr(GetObject<ResDic>(ref().colorDictionaryOffset)[index]);
}

ResVtxClr ResMdl::GetResVtxClr(u32 index) const {
    return ResVtxClr(GetObject<ResDic>(ref().colorDictionaryOffset)[index]);
}

u32 ResMdl::GetResVtxClrNumEntries() const {
    return GetObject<ResDic>(ref().colorDictionaryOffset).GetNumData();
}

ResVtxTexCoord ResMdl::GetResVtxTexCoord(int index) const {
    return ResVtxTexCoord(GetObject<ResDic>(ref().texCoordDictionaryOffset)[index]);
}

u32 ResMdl::GetResVtxTexCoordNumEntries() const {
    return GetObject<ResDic>(ref().texCoordDictionaryOffset).GetNumData();
}

ResVtxFurPos ResMdl::GetResVtxFurPos(int index) const {
    return ResVtxFurPos(GetObject<ResDic>(ref().furPositionDictionaryOffset)[index]);
}

u32 ResMdl::GetResVtxFurPosNumEntries() const {
    return GetObject<ResDic>(ref().furPositionDictionaryOffset).GetNumData();
}

ResVtxFurVec ResMdl::GetResVtxFurVec(int index) const {
    return ResVtxFurVec(GetObject<ResDic>(ref().furVectorDictionaryOffset)[index]);
}

u32 ResMdl::GetResVtxFurVecNumEntries() const {
    return GetObject<ResDic>(ref().furVectorDictionaryOffset).GetNumData();
}

ResMat ResMdl::GetResMat(const char* name) const {
    return ResMat(GetObject<ResDic>(ref().materialDictionaryOffset)[name]);
}

ResMat ResMdl::GetResMat(const ResName name) const {
    return ResMat(GetObject<ResDic>(ref().materialDictionaryOffset)[name]);
}

ResMat ResMdl::GetResMat(int index) const {
    return ResMat(GetObject<ResDic>(ref().materialDictionaryOffset)[index]);
}

ResMat ResMdl::GetResMat(u32 index) const {
    return ResMat(GetObject<ResDic>(ref().materialDictionaryOffset)[index]);
}

u32 ResMdl::GetResMatNumEntries() const {
    return GetObject<ResDic>(ref().materialDictionaryOffset).GetNumData();
}

ResShp ResMdl::GetResShp(const char* name) const {
    return ResShp(GetObject<ResDic>(ref().shapeDictionaryOffset)[name]);
}

ResShp ResMdl::GetResShp(int index) const {
    return ResShp(GetObject<ResDic>(ref().shapeDictionaryOffset)[index]);
}

ResShp ResMdl::GetResShp(u32 index) const {
    return ResShp(GetObject<ResDic>(ref().shapeDictionaryOffset)[index]);
}

u32 ResMdl::GetResShpNumEntries() const {
    return GetObject<ResDic>(ref().shapeDictionaryOffset).GetNumData();
}

ResTexPlttInfoOffset ResMdl::GetResTexPlttInfoOffsetFromTexName(int index) const {
    return ResTexPlttInfoOffset(GetObject<ResDic>(ref().textureNameDictionaryOffset)[index]);
}

u32 ResMdl::GetResTexPlttInfoOffsetFromTexNameNumEntries() const {
    return GetObject<ResDic>(ref().textureNameDictionaryOffset).GetNumData();
}

bool ResMdl::Bind(const ResFile file) {
    u32 i;
    bool isBound = true;
    u32 materialCount = GetResMatNumEntries();
    for (i = 0; i < materialCount; i++) {
        isBound = GetResMat(i).Bind(file) && isBound;
    }
    return isBound;
}

void ResMdl::Release() {
    u32 i;
    u32 materialCount = GetResMatNumEntries();
    for (i = 0; i < materialCount; i++) {
        GetResMat(i).Release();
    }
}

void ResMdl::Init() {
    u32 i;
    u32 materialCount = GetResMatNumEntries();
    for (i = 0; i < materialCount; i++) {
        GetResMat(i).Init();
    }
    u32 shapeCount = GetResShpNumEntries();
    for (i = 0; i < shapeCount; i++) {
        GetResShp(i).Init();
    }
    u32 positionCount = GetResVtxPosNumEntries();
    for (i = 0; i < positionCount; i++) {
        GetResVtxPos(i).Init();
    }
    u32 normalCount = GetResVtxNrmNumEntries();
    for (i = 0; i < normalCount; i++) {
        GetResVtxNrm(i).Init();
    }
    u32 colorCount = GetResVtxClrNumEntries();
    for (i = 0; i < colorCount; i++) {
        GetResVtxClr(i).Init();
    }
    u32 texCoordCount = GetResVtxTexCoordNumEntries();
    for (i = 0; i < texCoordCount; i++) {
        GetResVtxTexCoord(i).Init();
    }
    u32 furVectorCount = GetResVtxFurVecNumEntries();
    for (i = 0; i < furVectorCount; i++) {
        GetResVtxFurVec(i).Init();
    }
    u32 furPositionCount = GetResVtxFurPosNumEntries();
    for (i = 0; i < furPositionCount; i++) {
        GetResVtxFurPos(i).Init();
    }
}

void ResMdl::Terminate() {
    u32 i;
    u32 shapeCount = GetResShpNumEntries();
    for (i = 0; i < shapeCount; i++) {
        GetResShp(i).Terminate();
    }
}

} // namespace g3d
} // namespace nw4r
