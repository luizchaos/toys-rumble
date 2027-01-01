#include <algorithm>

#include "nw4r/g3d_resanm.h"

namespace nw4r {
namespace g3d {

NW4R_G3D_TYPE_DEF(AnmScn);
NW4R_G3D_TYPE_DEF(AnmScnRes);

inline AnmScn::AnmScn(MEMAllocator* allocator) : G3dObj(allocator, NULL) {}

namespace {

void MakeDiffuseLightObj(LightObj* light, const LightAnmResult* result) {
    int type = result->flags & LightAnmResult::FLAG_TYPE_MASK;
    light->Clear();
    switch (type) {
    case LightAnmResult::LIGHTTYPE_POINT: {
        light->InitLightColor(result->color);
        light->InitLightPos(result->position.x, result->position.y, result->position.z);
        light->InitLightSpot(0.0f, GX_SP_OFF);
        light->InitLightDistAttn(result->distance, result->brightness, result->distanceFunction);
        light->InitLightDir(0.0f, 0.0f, 0.0f);
        break;
    }
    case LightAnmResult::LIGHTTYPE_DIRECTIONAL: {
        math::VEC3 direction = result->target - result->position;
        math::VEC3 position = direction * -1.0e10f; // So far away that all the rays are parallel
        light->InitLightColor(result->color);
        light->InitLightPos(position.x, position.y, position.z);
        light->InitLightAttnA(1.0f, 0.0f, 0.0f);
        light->InitLightAttnK(1.0f, 0.0f, 0.0f);
        light->InitLightDir(0.0f, 0.0f, 0.0f);
        break;
    }
    case LightAnmResult::LIGHTTYPE_SPOT: {
        math::VEC3 direction = result->target - result->position;
        math::VEC3Normalize(&direction, &direction);
        light->InitLightColor(result->color);
        light->InitLightPos(result->position.x, result->position.y, result->position.z);
        light->InitLightSpot(result->cutoff, result->spotFunction);
        light->InitLightDistAttn(result->distance, result->brightness, result->distanceFunction);
        light->InitLightDir(direction.x, direction.y, direction.z);
        break;
    }
    }
    if (!(result->flags & LightAnmResult::FLAG_COLOR)) {
        light->DisableColor();
    }
    if (!(result->flags & LightAnmResult::FLAG_ALPHA)) {
        light->DisableAlpha();
    }
    light->Enable();
}

} // namespace

void AnmScn::GetLightSetting(LightSetting* setting) {
    const u32 lightSetCount = GetLightSetMaxRefNumber();
    const u32 ambientLightCount = GetAmbLightMaxRefNumber();
    const u32 diffuseLightCount = GetDiffuseLightMaxRefNumber();

    if (lightSetCount > 0) {
        const u32 capacity = setting->GetNumLightSet();
        const u32 count = std::min(lightSetCount, capacity);
        for (u32 i = 0; i < count; i++) {
            LightSet set = setting->GetLightSet(i);
            GetLightSet(set, i);
        }
    }

    if (ambientLightCount > 0) {
        AmbLightObj* ambientLights = setting->GetAmbLightObjArray();
        const u32 capacity = setting->GetNumLightObj();
        const u32 count = std::min(ambientLightCount, capacity);
        for (u32 i = 0; i < count; i++) {
            AmbLightObj* ambientLight = &ambientLights[i];
            *reinterpret_cast<u32*>(&ambientLight->r) = GetAmbLightColor(i);
        }
    }

    if (diffuseLightCount > 0) {
        LightObj* lights = setting->GetLightObjArray();
        const u32 capacity = setting->GetNumLightObj();
        const u32 specularLightCount = GetNumSpecularLight();
        const u32 lightCount = diffuseLightCount + specularLightCount;
        const u32 diffuseCount = std::min(diffuseLightCount, capacity);
        const u32 count = std::min(lightCount, capacity);
        for (u32 i = 0; i < diffuseCount; i++) {
            LightObj* light = &lights[i];
            light->Disable();
        }
        for (u32 i = 0; i < diffuseCount; i++) {
            LightObj* diffuse = &lights[i];
            LightObj* specular = NULL;
            if (diffuse->IsEnable()) {
                continue; // It is the specular part of another one
            }
            if (HasSpecularLight(i)) {
                const u32 id = GetSpecularLightID(i);
                if (id < count) {
                    specular = &lights[id];
                }
            }
            GetLight(diffuse, specular, i);
        }
    }
}

AnmScnRes* AnmScn::Attach(int index, AnmScnRes* animation) {
    return NULL;
}

AnmScnRes* AnmScn::Detach(int index) {
    return NULL;
}

AnmScn::~AnmScn() {}

u32 AnmScnRes::GetNumLightSet() const {
    return animation_.GetResLightSetNumEntries();
}

u32 AnmScnRes::GetNumAmbLight() const {
    return animation_.GetResAnmAmbLightNumEntries();
}

u32 AnmScnRes::GetNumDiffuseLight() const {
    return animation_.GetResAnmLightNumEntries();
}

u32 AnmScnRes::GetNumSpecularLight() const {
    return animation_.ref().specularLightCount;
}

u32 AnmScnRes::GetNumFog() const {
    return animation_.GetResAnmFogNumEntries();
}

u32 AnmScnRes::GetNumCamera() const {
    return animation_.GetResAnmCameraNumEntries();
}

u32 AnmScnRes::GetAmbLightMaxRefNumber() const {
    return animation_.ref().ambientLightCount;
}

u32 AnmScnRes::GetDiffuseLightMaxRefNumber() const {
    return animation_.ref().lightCount;
}

u32 AnmScnRes::GetFogMaxRefNumber() const {
    return animation_.ref().fogCount;
}

u32 AnmScnRes::GetCameraMaxRefNumber() const {
    return animation_.ref().cameraCount;
}

AnmScnRes* AnmScnRes::Construct(MEMAllocator* allocator, u32* size, ResAnmScn animation, bool cache) {
    if (!animation.IsValid()) {
        return NULL;
    }
    u32 ambientLightCount = cache ? animation.GetResAnmAmbLightNumEntries() : 0;
    u32 lightCount = cache ? animation.GetResAnmLightNumEntries() : 0;
    u32 fogCount = cache ? animation.GetResAnmFogNumEntries() : 0;
    u32 cameraCount = cache ? animation.GetResAnmCameraNumEntries() : 0;
    u32 ambientLightSize = ambientLightCount * sizeof(AmbLightAnmResult);
    u32 lightSize = lightCount * sizeof(LightAnmResult);
    u32 fogSize = fogCount * sizeof(FogAnmResult);
    u32 cameraSize = cameraCount * sizeof(CameraAnmResult);
    u32 lightOffset = detail::GetAligned4(sizeof(AnmScnRes) + ambientLightSize);
    u32 fogOffset = detail::GetAligned4(lightOffset + lightSize);
    u32 cameraOffset = detail::GetAligned4(fogOffset + fogSize);
    u32 total = detail::GetAligned4(cameraOffset + cameraSize);
    if (size != NULL) {
        *size = total;
    }
    if (allocator == NULL) {
        return NULL;
    }
    u8* memory = reinterpret_cast<u8*>(Alloc(allocator, total));
    if (memory == NULL) {
        return NULL;
    }
    return new (memory)
        AnmScnRes(allocator, animation,
                  ambientLightSize != 0 ? reinterpret_cast<AmbLightAnmResult*>(memory + sizeof(AnmScnRes)) : NULL,
                  lightSize != 0 ? reinterpret_cast<LightAnmResult*>(memory + lightOffset) : NULL,
                  fogSize != 0 ? reinterpret_cast<FogAnmResult*>(memory + fogOffset) : NULL,
                  cameraSize != 0 ? reinterpret_cast<CameraAnmResult*>(memory + cameraOffset) : NULL);
}

AnmScnRes::AnmScnRes(MEMAllocator* allocator, ResAnmScn animation, AmbLightAnmResult* ambientLights,
                     LightAnmResult* lights, FogAnmResult* fogs, CameraAnmResult* cameras)
    : AnmScn(allocator),
      FrameCtrl(0.0f, animation.GetNumFrame(), GetAnmPlayPolicy(animation.GetAnmPolicy())),
      animation_(animation),
      flags_(0),
      ambientLightCache_(ambientLights),
      lightCache_(lights),
      fogCache_(fogs),
      cameraCache_(cameras) {
    if (ambientLights != NULL || lights != NULL || fogs != NULL || cameras != NULL) {
        flags_ |= FLAG_CACHE;
    }
    if (flags_ & FLAG_CACHE) {
        UpdateCache();
    }
}

AnmScnRes::~AnmScnRes() {}

void AnmScnRes::SetFrame(float frame) {
    SetFrm(frame);
    if (flags_ & FLAG_CACHE) {
        UpdateCache();
    }
}

float AnmScnRes::GetFrame() const {
    return GetFrm();
}

void AnmScnRes::SetUpdateRate(float rate) {
    SetRate(rate);
    if (rate == 0.0f && (flags_ & FLAG_CACHE)) {
        UpdateCache();
    }
}

float AnmScnRes::GetUpdateRate() const {
    return GetRate();
}

void AnmScnRes::UpdateFrame() {
    if (GetRate() != 0.0f) {
        UpdateFrm();
        if (flags_ & FLAG_CACHE) {
            UpdateCache();
        }
    }
}

void AnmScnRes::G3dProc(u32 task, u32 param, void* info) {
    switch (task) {
    case G3DPROC_UPDATEFRAME: {
        UpdateFrame();
        break;
    }
    case G3DPROC_DETACH_PARENT: {
        SetParent(NULL);
        break;
    }
    case G3DPROC_ATTACH_PARENT: {
        SetParent(static_cast<G3dObj*>(info));
        break;
    }
    }
}

bool AnmScnRes::GetLightSet(LightSet set, u32 refNumber) {
    ResLightSet lightSet = animation_.GetResLightSetByRefNumber(refNumber);
    if (!lightSet.IsValid()) {
        return false;
    }

    // The diffuse lights go from the first place on, and the specular ones from the last place back
    u32 last = LightSetData::MAX_LIGHTS - 1;
    u32 i = 0;
    u32 lightCount = lightSet.ref().lightCount;
    if (lightCount != 0) {
        for (; i < lightCount; i++) {
            if (lightSet.ref().lightIds[i] != ResLightSetData::INVALID_ID) {
                ResAnmLight light = animation_.GetResAnmLight(static_cast<u32>(lightSet.ref().lightIds[i]));
                set.SelectLightObj(i, light.ref().refNumber);
                if (light.ref().flags & ResAnmLightData::FLAG_SPECULAR) {
                    set.SelectLightObj(last--, light.ref().specularId);
                }
            } else {
                set.SelectLightObj(i, -1);
            }
        }
    }
    for (; lightCount <= last; lightCount++) {
        set.SelectLightObj(lightCount, -1);
    }

    if (lightSet.HasAmbLight()) {
        ResAnmAmbLight ambientLight = animation_.GetResAnmAmbLight(static_cast<u32>(lightSet.ref().ambientId));
        set.SelectAmbLightObj(ambientLight.ref().refNumber);
    } else {
        set.SelectAmbLightObj(-1);
    }
    return true;
}

ut::Color AnmScnRes::GetAmbLightColor(u32 refNumber) {
    AmbLightAnmResult buffer;
    AmbLightAnmResult* result = GetAmbLightResult(&buffer, refNumber);
    u32 color = result->color;
    if (!(result->flags & AmbLightAnmResult::FLAG_COLOR)) {
        color |= 0xFFFFFF00;
    }
    if (!(result->flags & AmbLightAnmResult::FLAG_ALPHA)) {
        color |= 0x000000FF;
    }
    return ut::Color(color);
}

void AnmScnRes::GetLight(LightObj* diffuse, LightObj* specular, u32 refNumber) {
    LightAnmResult buffer;
    LightAnmResult* result = GetLightResult(&buffer, refNumber);
    if (result->flags & LightAnmResult::FLAG_ENABLE) {
        if (diffuse != NULL) {
            MakeDiffuseLightObj(diffuse, result);
        }
        if (specular != NULL) {
            if (result->flags & LightAnmResult::FLAG_SPECULAR) {
                math::VEC3 direction;
                math::VEC3Sub(&direction, &result->target, &result->position);
                math::VEC3Normalize(&direction, &direction);
                specular->Clear();
                specular->InitLightColor(result->specularColor);
                specular->InitSpecularDir(direction.x, direction.y, direction.z);
                specular->InitLightShininess(result->shininess);
                if (!(result->flags & LightAnmResult::FLAG_COLOR)) {
                    specular->DisableColor();
                }
                if (!(result->flags & LightAnmResult::FLAG_ALPHA)) {
                    specular->DisableAlpha();
                }
                specular->Enable();
            } else {
                specular->Disable();
            }
        }
    } else {
        if (diffuse != NULL) {
            diffuse->Disable();
        }
        if (specular != NULL) {
            specular->Disable();
        }
    }
}

void AnmScnRes::GetFog(Fog fog, u32 refNumber) {
    FogAnmResult buffer;
    FogAnmResult* result = GetFogResult(&buffer, refNumber);
    fog.SetFogType(result->type);
    fog.SetZ(result->start, result->end);
    fog.SetFogColor(result->color);
}

bool AnmScnRes::GetCamera(Camera camera, u32 refNumber) {
    CameraAnmResult buffer;
    CameraAnmResult* result = GetCameraResult(&buffer, refNumber);
    if (!(result->flags & CameraAnmResult::FLAG_ANM_EXISTS)) {
        return false;
    }

    switch (result->projection) {
    case GX_PERSPECTIVE: {
        camera.SetPerspective(result->fovY, result->aspect, result->near, result->far);
        break;
    }
    case GX_ORTHOGRAPHIC: {
        float top = result->height / 2.0f;
        float right = top * result->aspect;
        camera.SetOrtho(top, -top, -right, right, result->near, result->far);
        break;
    }
    }

    Camera::PostureInfo posture;
    switch (result->flags & CameraAnmResult::FLAG_CAMERA_TYPE_MASK) {
    case CameraAnmResult::CAMERATYPE_ROTATE: {
        posture.type = Camera::POSTURE_ROTATE;
        posture.rotation = math::VEC3(result->rotate.rotation);
        break;
    }
    case CameraAnmResult::CAMERATYPE_AIM: {
        posture.type = Camera::POSTURE_AIM;
        posture.target = math::VEC3(result->aim.target);
        posture.twist = result->aim.twist;
        break;
    }
    }
    camera.SetPosition(result->position);
    camera.SetPosture(posture);
    return true;
}

AmbLightAnmResult* AnmScnRes::GetAmbLightResult(AmbLightAnmResult* result, u32 refNumber) {
    ResAnmAmbLight ambientLight = animation_.GetResAnmAmbLightByRefNumber(refNumber);
    if (!ambientLight.IsValid()) {
        result->flags = 0;
        result->color = 0xFFFFFFFF;
        return result;
    }
    if (ambientLightCache_ != NULL) {
        return &ambientLightCache_[ambientLight.ref().id];
    }
    ambientLight.GetAnmResult(result, GetFrm());
    return result;
}

LightAnmResult* AnmScnRes::GetLightResult(LightAnmResult* result, u32 refNumber) {
    ResAnmLight light = animation_.GetResAnmLightByRefNumber(refNumber);
    if (!light.IsValid()) {
        result->flags = 0;
        return result;
    }
    if (lightCache_ != NULL) {
        return &lightCache_[light.ref().id];
    }
    light.GetAnmResult(result, GetFrm());
    return result;
}

FogAnmResult* AnmScnRes::GetFogResult(FogAnmResult* result, u32 refNumber) {
    ResAnmFog fog = animation_.GetResAnmFogByRefNumber(refNumber);
    if (!fog.IsValid()) {
        result->type = GX_FOG_NONE;
        return result;
    }
    if (fogCache_ != NULL) {
        return &fogCache_[fog.ref().id];
    }
    fog.GetAnmResult(result, GetFrm());
    return result;
}

CameraAnmResult* AnmScnRes::GetCameraResult(CameraAnmResult* result, u32 refNumber) {
    ResAnmCamera camera = animation_.GetResAnmCameraByRefNumber(refNumber);
    if (!camera.IsValid()) {
        result->flags = 0;
        return result;
    }
    if (cameraCache_ != NULL) {
        return &cameraCache_[camera.ref().id];
    }
    camera.GetAnmResult(result, GetFrm());
    return result;
}

u32 AnmScnRes::GetSpecularLightID(u32 refNumber) const {
    ResAnmLight light = animation_.GetResAnmLightByRefNumber(refNumber);
    if (light.IsValid()) {
        return light.ref().specularId;
    }
    return -1;
}

bool AnmScnRes::HasSpecularLight(u32 refNumber) const {
    ResAnmLight light = animation_.GetResAnmLightByRefNumber(refNumber);
    return light.IsValid() && (light.ref().flags & ResAnmLightData::FLAG_SPECULAR);
}

void AnmScnRes::UpdateCache() {
    u32 ambientLightCount = animation_.GetResAnmAmbLightNumEntries();
    u32 lightCount = animation_.GetResAnmLightNumEntries();
    u32 fogCount = animation_.GetResAnmFogNumEntries();
    u32 cameraCount = animation_.GetResAnmCameraNumEntries();
    float frame = GetFrm();
    for (u32 i = 0; i < ambientLightCount; i++) {
        animation_.GetResAnmAmbLight(i).GetAnmResult(&ambientLightCache_[i], frame);
    }
    for (u32 i = 0; i < lightCount; i++) {
        animation_.GetResAnmLight(i).GetAnmResult(&lightCache_[i], frame);
    }
    for (u32 i = 0; i < fogCount; i++) {
        animation_.GetResAnmFog(i).GetAnmResult(&fogCache_[i], frame);
    }
    for (u32 i = 0; i < cameraCount; i++) {
        animation_.GetResAnmCamera(i).GetAnmResult(&cameraCache_[i], frame);
    }
}

} // namespace g3d
} // namespace nw4r
