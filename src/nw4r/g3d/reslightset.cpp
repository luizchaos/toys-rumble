#include "nw4r/g3d_resanm.h"

namespace nw4r {
namespace g3d {

namespace {

inline void SetBind(u16* id, u32 value) {
    *id = value;
}

inline bool IsBound(const u16* id) {
    return *id != ResLightSetData::INVALID_ID;
}

} // namespace

// Finds the lights by their names. Returns whether nothing is missing.
bool ResLightSet::Bind(const ResAnmScn scene) {
    ResLightSetData& data = ref();
    int lightCount = 0;
    int boundCount = 0;

    if (HasAmbLight() && scene.HasResAnmAmbLight()) {
        lightCount++;
        if (!IsAmbLightBound()) {
            ResName name = GetAmbLightResName();
            ResAnmAmbLight light = scene.GetResAnmAmbLight(name);
            if (light.IsValid()) {
                SetBind(&data.ambientId, light.GetID());
                boundCount++;
            }
        } else {
            boundCount++;
        }
    }

    if (scene.HasResAnmLight()) {
        u32 count = GetNumLight();
        lightCount += count;
        for (u32 i = 0; i < count; i++) {
            u16* id = &data.lightIds[i];
            if (IsBound(id)) {
                boundCount++;
                continue;
            }
            ResName name = GetLightResName(i);
            ResAnmLight light = scene.GetResAnmLight(name);
            if (light.IsValid()) {
                SetBind(id, light.GetID());
                boundCount++;
            }
        }
    }
    return boundCount == lightCount;
}

} // namespace g3d
} // namespace nw4r
