#include <algorithm>

#include "nw4r/g3d.h"
#include "nw4r/g3d_res.h"

namespace nw4r {
namespace g3d {

LightObj& LightObj::operator=(const LightObj& other) {
    if (this != &other) {
        flags_ = other.flags_;
        detail::Copy32ByteBlocks(&light_, &other.light_, sizeof(GXLightObj));
    }
    return *this;
}

void LightObj::Clear() {
    flags_ = 0;
    detail::ZeroMemory32ByteBlocks(&light_, sizeof(GXLightObj));
}

void LightObj::InitLightColor(GXColor color) {
    GXInitLightColor(&light_, color);
}

void LightObj::InitLightPos(float x, float y, float z) {
    GXInitLightPos(&light_, x, y, z);
    flags_ &= ~FLAG_SPECULAR;
}

void LightObj::InitLightDir(float x, float y, float z) {
    GXInitLightDir(&light_, x, y, z);
    flags_ &= ~FLAG_SPECULAR;
    flags_ |= FLAG_SPOT;
}

void LightObj::InitLightSpot(float cutoff, GXSpotFn function) {
    GXInitLightSpot(&light_, cutoff, function);
    flags_ &= ~FLAG_SPECULAR;
    flags_ |= FLAG_SPOT;
}

void LightObj::InitLightAttnA(float a0, float a1, float a2) {
    GXInitLightAttnA(&light_, a0, a1, a2);
    flags_ &= ~FLAG_SPECULAR;
    flags_ |= FLAG_SPOT;
}

void LightObj::InitLightDistAttn(float distance, float brightness, GXDistAttnFn function) {
    GXInitLightDistAttn(&light_, distance, brightness, function);
    flags_ &= ~FLAG_SPECULAR;
    flags_ |= FLAG_SPOT;
}

void LightObj::InitLightAttnK(float k0, float k1, float k2) {
    GXInitLightAttnK(&light_, k0, k1, k2);
    flags_ &= ~FLAG_SPECULAR;
    flags_ |= FLAG_SPOT;
}

void LightObj::InitSpecularDir(float x, float y, float z) {
    GXInitLightDir(&light_, x, y, z);
    flags_ &= ~FLAG_SPOT;
    flags_ |= FLAG_SPECULAR;
    flags_ |= FLAG_SPECULAR_DIRECTION;
}

void LightObj::InitLightShininess(float shininess) {
    GXInitLightAttn(&light_, 0.0f, 0.0f, 1.0f, shininess / 2.0f, 0.0f, 1.0f - shininess / 2.0f);
    flags_ &= ~FLAG_SPOT;
    flags_ |= FLAG_SPECULAR;
}

void LightObj::GetLightPos(math::VEC3* position) const {
    if (!position) {
        return;
    }
    GXGetLightPos(&light_, &position->x, &position->y, &position->z);
}

void LightObj::GetLightDir(math::VEC3* direction) const {
    if (!direction) {
        return;
    }
    GXGetLightDir(&light_, &direction->x, &direction->y, &direction->z);
}

// Moves the light to the place where the camera sees it
void LightObj::ApplyViewMtx(const math::MTX34& camera) {
    math::VEC3 direction;
    GetLightDir(&direction);
    math::VEC3TransformNormal(&direction, &camera, &direction);
    if (IsSpecularDir()) {
        GXInitSpecularDir(&light_, direction.x, direction.y, direction.z);
    } else {
        math::VEC3 position;
        GetLightPos(&position);
        math::VEC3Transform(&position, &camera, &position);
        GXInitLightPos(&light_, position.x, position.y, position.z);
        GXInitLightDir(&light_, direction.x, direction.y, direction.z);
    }
}

LightSetting::LightSetting(LightObj* lights, AmbLightObj* ambientLights, u32 lightCount, LightSetData* lightSets,
                           u32 lightSetCount)
    : lightCount_(lightCount),
      lightSetCount_(lightSetCount),
      lights_(lights),
      ambientLights_(ambientLights),
      lightSets_(lightSets) {
    for (u32 i = 0; i < lightSetCount_; i++) {
        LightSetData& set = lightSets_[i];
        set.ambientLight = -1;
        for (u32 j = 0; j < LightSetData::MAX_LIGHTS; j++) {
            set.lights[j] = -1;
        }
    }
    lightSets_[0].lights[0] = 0;
    lightSets_[0].lights[1] = 2;
    lightSets_[0].ambientLight = -1;

    GXColor white = {255, 255, 255, 255};
    AmbLightObj ambientWhite = {255, 255, 255, 255};
    LightObj spot, diffuse, specular, disabled;
    spot.Clear();
    diffuse.Clear();
    specular.Clear();
    disabled.Clear();

    spot.InitLightColor(white);
    spot.InitLightPos(4000000.0f, 4000000.0f, 4000000.0f);
    spot.InitLightDir(0.0f, -1.0f, 0.0f);
    spot.InitLightSpot(90.0f, GX_SP_OFF);
    spot.InitLightDistAttn(10.0f, 0.5f, GX_DA_OFF);
    spot.Enable();

    diffuse.InitLightColor(white);
    diffuse.InitLightPos(4000000.0f, 4000000.0f, 4000000.0f);
    diffuse.Enable();

    specular.InitLightColor(white);
    specular.InitLightPos(4000000.0f, 4000000.0f, 4000000.0f);
    specular.InitSpecularDir(0.0f, -1.0f, 0.0f);
    specular.InitLightShininess(16.0f);
    specular.Enable();

    disabled.Disable();

    if (lightCount_ > 0) {
        lights_[0] = spot;
        ambientLights_[0] = ambientWhite;
    }
    if (lightCount_ > 1) {
        lights_[1] = diffuse;
        ambientLights_[1] = ambientWhite;
    }
    if (lightCount_ > 2) {
        lights_[2] = specular;
        ambientLights_[2] = ambientWhite;
    }
    for (u32 i = 3; i < lightCount_; i++) {
        lights_[i] = disabled;
        ambientLights_[i] = ambientWhite;
    }
}

bool LightSetting::Import(const LightSetting& other) {
    if (lightCount_ < other.lightCount_ || lightSetCount_ < other.lightSetCount_) {
        return false;
    }
    for (u32 i = 0; i < other.lightCount_; i++) {
        if (other.lights_[i].IsEnable()) {
            lights_[i] = other.lights_[i];
        } else {
            lights_[i].Disable();
        }
        ambientLights_[i] = other.ambientLights_[i];
    }
    for (u32 i = 0; i < other.lightSetCount_; i++) {
        lightSets_[i] = other.lightSets_[i];
    }
    return true;
}

void LightSetting::ApplyViewMtx(const math::MTX34& camera, u32 lightCount) {
    lightCount = std::max<u32>(lightCount, lightCount_);
    for (u32 i = 0; i < lightCount; i++) {
        if (lights_[i].IsEnable()) {
            lights_[i].ApplyViewMtx(camera);
        }
    }
}

LightObj* LightSet::GetLightObj(u32 index) {
    if (IsValid() && index < LightSetData::MAX_LIGHTS) {
        int light = data_->lights[index];
        if (light >= 0) {
            return &setting_->GetLightObjArray()[light];
        }
    }
    return NULL;
}

bool LightSet::SelectLightObj(u32 index, int light) {
    if (IsValid() && index < LightSetData::MAX_LIGHTS) {
        if (light < 0) {
            data_->lights[index] = -1;
            return true;
        }
        if (light < static_cast<int>(setting_->GetNumLightObj())) {
            data_->lights[index] = light;
            return true;
        }
    }
    return false;
}

bool LightSet::SelectAmbLightObj(int light) {
    if (IsValid()) {
        if (light < 0) {
            data_->ambientLight = -1;
            return true;
        }
        if (light < static_cast<int>(setting_->GetNumLightObj())) {
            data_->ambientLight = light;
            return true;
        }
    }
    return false;
}

} // namespace g3d
} // namespace nw4r
