#include "nw4r/g3d_resanm.h"

namespace nw4r {
namespace g3d {

namespace {

struct KindName {
    u32 length;
    char text[32 - sizeof(u32)];
};

#define KIND_NAME(variable, text) KindName variable __attribute__((aligned(32))) = {sizeof(text) - 1, text}

KIND_NAME(sLightSets, "LightSet(NW4R)");
KIND_NAME(sAmbientLights, "AmbLights(NW4R)");
KIND_NAME(sLights, "Lights(NW4R)");
KIND_NAME(sFogs, "Fogs(NW4R)");
KIND_NAME(sCameras, "Cameras(NW4R)");

} // namespace

bool ResAnmScn::HasResLightSet() const {
    return GetObject<ResDic>(ref().partsOffset)[ResName(&sLightSets)] != NULL;
}

bool ResAnmScn::HasResAnmAmbLight() const {
    return GetObject<ResDic>(ref().partsOffset)[ResName(&sAmbientLights)] != NULL;
}

bool ResAnmScn::HasResAnmLight() const {
    return GetObject<ResDic>(ref().partsOffset)[ResName(&sLights)] != NULL;
}

bool ResAnmScn::HasResAnmFog() const {
    return GetObject<ResDic>(ref().partsOffset)[ResName(&sFogs)] != NULL;
}

bool ResAnmScn::HasResAnmCamera() const {
    return GetObject<ResDic>(ref().partsOffset)[ResName(&sCameras)] != NULL;
}

ResLightSet ResAnmScn::GetResLightSet(int index) const {
    void* dictionary = GetObject<ResDic>(ref().partsOffset)[ResName(&sLightSets)];
    if (dictionary != NULL) {
        return ResLightSet(ResDic(dictionary)[index]);
    }
    return ResLightSet(NULL);
}

ResLightSet ResAnmScn::GetResLightSet(u32 index) const {
    return GetResLightSet(static_cast<int>(index));
}

u32 ResAnmScn::GetResLightSetNumEntries() const {
    void* dictionary = GetObject<ResDic>(ref().partsOffset)[ResName(&sLightSets)];
    if (dictionary != NULL) {
        return ResDic(dictionary).GetNumData();
    }
    return 0;
}

ResAnmAmbLight ResAnmScn::GetResAnmAmbLight(const ResName name) const {
    void* dictionary = GetObject<ResDic>(ref().partsOffset)[ResName(&sAmbientLights)];
    if (dictionary != NULL) {
        return ResAnmAmbLight(ResDic(dictionary)[name]);
    }
    return ResAnmAmbLight(NULL);
}

ResAnmAmbLight ResAnmScn::GetResAnmAmbLight(int index) const {
    void* dictionary = GetObject<ResDic>(ref().partsOffset)[ResName(&sAmbientLights)];
    if (dictionary != NULL) {
        return ResAnmAmbLight(ResDic(dictionary)[index]);
    }
    return ResAnmAmbLight(NULL);
}

ResAnmAmbLight ResAnmScn::GetResAnmAmbLight(u32 index) const {
    return GetResAnmAmbLight(static_cast<int>(index));
}

u32 ResAnmScn::GetResAnmAmbLightNumEntries() const {
    void* dictionary = GetObject<ResDic>(ref().partsOffset)[ResName(&sAmbientLights)];
    if (dictionary != NULL) {
        return ResDic(dictionary).GetNumData();
    }
    return 0;
}

ResAnmLight ResAnmScn::GetResAnmLight(const ResName name) const {
    void* dictionary = GetObject<ResDic>(ref().partsOffset)[ResName(&sLights)];
    if (dictionary != NULL) {
        return ResAnmLight(ResDic(dictionary)[name]);
    }
    return ResAnmLight(NULL);
}

ResAnmLight ResAnmScn::GetResAnmLight(int index) const {
    void* dictionary = GetObject<ResDic>(ref().partsOffset)[ResName(&sLights)];
    if (dictionary != NULL) {
        return ResAnmLight(ResDic(dictionary)[index]);
    }
    return ResAnmLight(NULL);
}

ResAnmLight ResAnmScn::GetResAnmLight(u32 index) const {
    return GetResAnmLight(static_cast<int>(index));
}

u32 ResAnmScn::GetResAnmLightNumEntries() const {
    void* dictionary = GetObject<ResDic>(ref().partsOffset)[ResName(&sLights)];
    if (dictionary != NULL) {
        return ResDic(dictionary).GetNumData();
    }
    return 0;
}

ResAnmFog ResAnmScn::GetResAnmFog(const ResName name) const {
    void* dictionary = GetObject<ResDic>(ref().partsOffset)[ResName(&sFogs)];
    if (dictionary != NULL) {
        return ResAnmFog(ResDic(dictionary)[name]);
    }
    return ResAnmFog(NULL);
}

ResAnmFog ResAnmScn::GetResAnmFog(int index) const {
    void* dictionary = GetObject<ResDic>(ref().partsOffset)[ResName(&sFogs)];
    if (dictionary != NULL) {
        return ResAnmFog(ResDic(dictionary)[index]);
    }
    return ResAnmFog(NULL);
}

ResAnmFog ResAnmScn::GetResAnmFog(u32 index) const {
    return GetResAnmFog(static_cast<int>(index));
}

u32 ResAnmScn::GetResAnmFogNumEntries() const {
    void* dictionary = GetObject<ResDic>(ref().partsOffset)[ResName(&sFogs)];
    if (dictionary != NULL) {
        return ResDic(dictionary).GetNumData();
    }
    return 0;
}

ResAnmCamera ResAnmScn::GetResAnmCamera(const ResName name) const {
    void* dictionary = GetObject<ResDic>(ref().partsOffset)[ResName(&sCameras)];
    if (dictionary != NULL) {
        return ResAnmCamera(ResDic(dictionary)[name]);
    }
    return ResAnmCamera(NULL);
}

ResAnmCamera ResAnmScn::GetResAnmCamera(int index) const {
    void* dictionary = GetObject<ResDic>(ref().partsOffset)[ResName(&sCameras)];
    if (dictionary != NULL) {
        return ResAnmCamera(ResDic(dictionary)[index]);
    }
    return ResAnmCamera(NULL);
}

ResAnmCamera ResAnmScn::GetResAnmCamera(u32 index) const {
    return GetResAnmCamera(static_cast<int>(index));
}

u32 ResAnmScn::GetResAnmCameraNumEntries() const {
    void* dictionary = GetObject<ResDic>(ref().partsOffset)[ResName(&sCameras)];
    if (dictionary != NULL) {
        return ResDic(dictionary).GetNumData();
    }
    return 0;
}

ResLightSet ResAnmScn::GetResLightSetByRefNumber(u32 refNumber) const {
    const ResAnmScnData& data = ref();
    if (data.lightSetCount <= refNumber) {
        return ResLightSet(NULL);
    }
    const ResLightSetData* parts = GetPointer<ResLightSetData>(ref().lightSetsOffset);
    ResLightSetData* part = const_cast<ResLightSetData*>(&parts[refNumber]);
    return ResLightSet(part->id < data.lightSetCount ? part : NULL);
}

ResAnmAmbLight ResAnmScn::GetResAnmAmbLightByRefNumber(u32 refNumber) const {
    const ResAnmScnData& data = ref();
    if (data.ambientLightCount <= refNumber) {
        return ResAnmAmbLight(NULL);
    }
    const ResAnmAmbLightData* parts = GetPointer<ResAnmAmbLightData>(ref().ambientLightsOffset);
    ResAnmAmbLightData* part = const_cast<ResAnmAmbLightData*>(&parts[refNumber]);
    return ResAnmAmbLight(part->id < data.ambientLightCount ? part : NULL);
}

ResAnmLight ResAnmScn::GetResAnmLightByRefNumber(u32 refNumber) const {
    const ResAnmScnData& data = ref();
    if (data.lightCount <= refNumber) {
        return ResAnmLight(NULL);
    }
    const ResAnmLightData* parts = GetPointer<ResAnmLightData>(ref().lightsOffset);
    ResAnmLightData* part = const_cast<ResAnmLightData*>(&parts[refNumber]);
    return ResAnmLight(part->id < data.lightCount ? part : NULL);
}

ResAnmFog ResAnmScn::GetResAnmFogByRefNumber(u32 refNumber) const {
    const ResAnmScnData& data = ref();
    if (data.fogCount <= refNumber) {
        return ResAnmFog(NULL);
    }
    const ResAnmFogData* parts = GetPointer<ResAnmFogData>(ref().fogsOffset);
    ResAnmFogData* part = const_cast<ResAnmFogData*>(&parts[refNumber]);
    return ResAnmFog(part->id < data.fogCount ? part : NULL);
}

ResAnmCamera ResAnmScn::GetResAnmCameraByRefNumber(u32 refNumber) const {
    const ResAnmScnData& data = ref();
    if (data.cameraCount <= refNumber) {
        return ResAnmCamera(NULL);
    }
    const ResAnmCameraData* parts = GetPointer<ResAnmCameraData>(ref().camerasOffset);
    ResAnmCameraData* part = const_cast<ResAnmCameraData*>(&parts[refNumber]);
    return ResAnmCamera(part->id < data.cameraCount ? part : NULL);
}

bool ResAnmScn::Bind(const ResAnmScn scene) {
    u32 count = GetResLightSetNumEntries();
    bool isBound = true;
    for (u32 i = 0; i < count; i++) {
        ResLightSet lights = GetResLightSet(i);
        isBound = lights.Bind(scene) && isBound;
    }
    return isBound;
}

} // namespace g3d
} // namespace nw4r
