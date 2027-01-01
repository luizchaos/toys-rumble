#include <algorithm>
#include <new>

#include "nw4r/g3d.h"
#include "nw4r/g3d_resanm.h"

namespace nw4r {
namespace g3d {

NW4R_G3D_TYPE_DEF(ScnRoot);

ScnRoot* ScnRoot::Construct(MEMAllocator* allocator, u32* size, u32 maxChildren, u32 maxObjects, u32 lightCount,
                            u32 lightSetCount) {
    ScnRoot* root = NULL;
    u32 rootSize = sizeof(ScnRoot);
    u32 gathererSize = sizeof(ScnObjGather);
    u32 childrenSize = maxChildren * sizeof(ScnObj*);
    u32 objectsSize = maxObjects * sizeof(ScnObj*) + maxObjects * sizeof(ScnObj*);
    u32 lightsSize = lightCount * sizeof(LightObj);
    u32 ambientLightsSize = lightCount * sizeof(AmbLightObj);
    u32 lightSetsSize = lightSetCount * sizeof(LightSetData);

    u32 gathererOffset = detail::GetAligned4(rootSize);
    u32 childrenOffset = detail::GetAligned4(gathererOffset + gathererSize);
    u32 objectsOffset = detail::GetAligned4(childrenOffset + childrenSize);
    u32 lightsOffset = detail::GetAligned4(objectsOffset + objectsSize);
    u32 ambientLightsOffset = detail::GetAligned4(lightsOffset + lightsSize);
    u32 lightSetsOffset = detail::GetAligned4(ambientLightsOffset + ambientLightsSize);
    u32 total = detail::GetAligned4(lightSetsOffset + lightSetsSize);
    if (size != NULL) {
        *size = total;
    }

    if (allocator != NULL) {
        u8* memory = reinterpret_cast<u8*>(Alloc(allocator, total));
        if (memory == NULL) {
            return NULL;
        }
        ScnObj** objects = reinterpret_cast<ScnObj**>(memory + objectsOffset);
        IScnObjGather* gatherer = new (memory + gathererOffset) ScnObjGather(objects, objects + maxObjects, maxObjects);
        LightObj* lights = reinterpret_cast<LightObj*>(memory + lightsOffset);
        AmbLightObj* ambientLights = reinterpret_cast<AmbLightObj*>(memory + ambientLightsOffset);
        LightSetData* lightSets = reinterpret_cast<LightSetData*>(memory + lightSetsOffset);
        root = new (memory) ScnRoot(allocator, gatherer, reinterpret_cast<ScnObj**>(memory + childrenOffset),
                                    maxChildren, lightCount, lightSetCount, lights, ambientLights, lightSets);
    }
    return root;
}

void ScnRoot::G3dProc(u32 task, u32 param, void* info) {
    if (IsG3dProcDisabled(task)) {
        return;
    }
    switch (task) {
    case G3DPROC_CHILD_DETACHED: {
        if (animation_ == info) {
            animation_->G3dProc(G3DPROC_DETACH_PARENT, 0, this);
            animation_ = NULL;
            break;
        }
    }
    default: {
        DefG3dProcScnGroup(task, param, info);
        break;
    }
    }
}

Camera ScnRoot::GetCamera(int index) {
    if (0 <= index && index < G3DState::CAMERA_COUNT) {
        return Camera(&cameras_[index]);
    }
    return Camera(NULL);
}

Camera ScnRoot::GetCurrentCamera() {
    return Camera(&cameras_[camera_]);
}

void ScnRoot::SetCurrentCamera(int index) {
    camera_ = static_cast<u8>(index);
}

Fog ScnRoot::GetFog(int index) {
    if (0 <= index && index < G3DState::FOG_COUNT) {
        return Fog(&fogs_[index]);
    }
    return Fog(NULL);
}

LightSet ScnRoot::GetLightSet(int index) {
    return lightSetting_.GetLightSet(index);
}

void ScnRoot::UpdateFrame() {
    if (animation_ != NULL) {
        animation_->UpdateFrame();
    }
    G3dProc(G3DPROC_UPDATEFRAME, 0, NULL);
}

void ScnRoot::SetGlbSettings() {
    const int ORTHO_FOG_BIT = 1 << 3; // The types of fog for the orthographic projection have this bit
    int i;
    Camera camera = GetCurrentCamera();
    camera.GXSetViewport();
    camera.GXSetProjection();
    camera.GXSetScissor();
    camera.GXSetScissorBoxOffset();
    for (i = 0; i < G3DState::CAMERA_COUNT; i++) {
        G3DState::SetCameraProjMtx(Camera(&cameras_[i]), i, i == camera_);
    }

    bool isPerspective = camera.ref().projection != GX_ORTHOGRAPHIC;
    u32 projectionBit = isPerspective ? 0 : ORTHO_FOG_BIT;
    float near = camera.ref().near;
    float far = camera.ref().far;
    u16 width = 0;
    u16 center = 0;
    math::MTX44 projection;
    bool isProjectionReady = false;
    for (i = 0; i < G3DState::FOG_COUNT; i++) {
        Fog fog(&fogs_[i]);
        fog.SetNearFar(near, far);
        if (fog.ref().type != GX_FOG_NONE) {
            fog.ref().type = static_cast<GXFogType>((fog.ref().type & ~ORTHO_FOG_BIT) | projectionBit);
        }
        if (fog.IsFogRangeAdjEnable()) {
            if (!isProjectionReady) {
                camera.GetProjectionMtx(&projection);
                float viewportWidth, x;
                camera.GetViewport(&x, NULL, &viewportWidth, NULL, NULL, NULL);
                width = math::F32ToU16(viewportWidth);
                center = math::F32ToU16(x + viewportWidth * 0.5f);
                isProjectionReady = true;
            }
            fog.SetFogRangeAdjParam(width, center, projection);
        }
        G3DState::SetFog(fog, i);
    }
    G3DState::SetLightSetting(lightSetting_);
}

void ScnRoot::CalcAnmScn() {
    if (animation_ == NULL) {
        return;
    }
    const u32 lightSetCount = animation_->GetLightSetMaxRefNumber();
    const u32 fogCount = animation_->GetFogMaxRefNumber();
    const u32 cameraCount = animation_->GetCameraMaxRefNumber();
    if (lightSetCount > 0) {
        animation_->GetLightSetting(&lightSetting_);
    }
    if (fogCount > 0) {
        const u32 count = std::min<u32>(G3DState::FOG_COUNT, fogCount);
        for (u32 i = 0; i < count; i++) {
            Fog fog(&fogs_[i]);
            animation_->GetFog(fog, i);
        }
    }
    if (cameraCount > 0) {
        const u32 count = std::min<u32>(G3DState::CAMERA_COUNT, cameraCount);
        for (u32 i = 0; i < count; i++) {
            Camera camera(&cameras_[i]);
            animation_->GetCamera(camera, i);
        }
    }
}

void ScnRoot::CalcWorld() {
    CalcAnmScn();
    G3dProc(G3DPROC_CALC_WORLD, 0, NULL);
}

void ScnRoot::CalcMaterial() {
    G3dProc(G3DPROC_CALC_MAT, 0, NULL);
}

void ScnRoot::CalcVtx() {
    G3dProc(G3DPROC_CALC_VTX, 0, NULL);
}

void ScnRoot::CalcView() {
    math::MTX34 camera;
    GXInvalidateVtxCache();
    GetCurrentCamera().GetCameraMtx(&camera);
    G3dProc(G3DPROC_CALC_VIEW, 0, &camera);
}

void ScnRoot::GatherDrawScnObj() {
    gatherer_->Clear();

    math::FRUSTUM frustum;
    Camera camera = GetCurrentCamera();
    math::MTX34 matrix;
    camera.GetCameraMtx(&matrix);
    if (camera.ref().flags & CameraData::FLAG_PERSPECTIVE) {
        frustum.Set(camera.ref().fovY, camera.ref().aspect, camera.ref().near, camera.ref().far, matrix);
    } else {
        frustum.Set(camera.ref().top, camera.ref().bottom, camera.ref().left, camera.ref().right, camera.ref().near,
                    camera.ref().far, matrix);
    }
    gpCullingFrustum = &frustum;
    G3dProc(G3DPROC_GATHER_SCNOBJ, 0, gatherer_);
    gpCullingFrustum = NULL;
}

void ScnRoot::ZSort() {
    gatherer_->ZSort();
    G3dProc(G3DPROC_ZSORT, 0, gatherer_);
}

void ScnRoot::DrawOpa() {
    SetGlbSettings();
    if (TestScnRootFlag(SCNROOTFLAG_FORCE_DRAWMODE)) {
        gatherer_->DrawOpa(&drawMode_);
    } else {
        gatherer_->DrawOpa(NULL);
    }
    G3DState::Invalidate(G3DState::INVALIDATE_TEV);
}

void ScnRoot::DrawXlu() {
    SetGlbSettings();
    if (TestScnRootFlag(SCNROOTFLAG_FORCE_DRAWMODE)) {
        gatherer_->DrawXlu(&drawMode_);
    } else {
        gatherer_->DrawXlu(NULL);
    }
    G3DState::Invalidate(G3DState::INVALIDATE_TEV);
}

void ScnRoot::ForceDrawMode(bool isForced, ResMdlDrawMode mode) {
    if (isForced) {
        drawMode_ = mode;
        SetScnRootFlag(SCNROOTFLAG_FORCE_DRAWMODE, TRUE);
    } else {
        SetScnRootFlag(SCNROOTFLAG_FORCE_DRAWMODE, FALSE);
    }
}

ScnRoot::ScnRoot(MEMAllocator* allocator, IScnObjGather* gatherer, ScnObj** children, u32 maxChildren, u32 lightCount,
                 u32 lightSetCount, LightObj* lights, AmbLightObj* ambientLights, LightSetData* lightSets)
    : ScnGroup(allocator, children, maxChildren),
      gatherer_(gatherer),
      drawMode_(RESMDL_DRAWMODE_DEFAULT),
      rootFlags_(0),
      camera_(0),
      lightSetting_(lights, ambientLights, lightCount, lightSets, lightSetCount),
      animation_(NULL) {
    for (u32 i = 0; i < G3DState::CAMERA_COUNT; i++) {
        Camera camera(&cameras_[i]);
        camera.Init();
    }
    for (u32 i = 0; i < G3DState::FOG_COUNT; i++) {
        Fog fog(&fogs_[i]);
        fog.Init();
    }
}

ScnRoot::~ScnRoot() {
    if (animation_ != NULL) {
        animation_->G3dProc(G3DPROC_DETACH_PARENT, 0, this);
    }
}

namespace {

// By priority and then by distance: opaque objects from front to back, translucent ones from back to front

inline bool LessZSortOpa(const ScnObj* a, const ScnObj* b) {
    int priority = a->GetPriorityDrawOpa();
    int otherPriority = b->GetPriorityDrawOpa();
    if (priority == otherPriority) {
        return a->GetMtxPtr(ScnObj::MTX_VIEW)->m[2][3] > b->GetMtxPtr(ScnObj::MTX_VIEW)->m[2][3];
    }
    return priority < otherPriority;
}

inline bool LessZSortXlu(const ScnObj* a, const ScnObj* b) {
    int priority = a->GetPriorityDrawXlu();
    int otherPriority = b->GetPriorityDrawXlu();
    if (priority == otherPriority) {
        return a->GetMtxPtr(ScnObj::MTX_VIEW)->m[2][3] < b->GetMtxPtr(ScnObj::MTX_VIEW)->m[2][3];
    }
    return priority < otherPriority;
}

inline bool LessByGetValueForSortOpa(const ScnObj* a, const ScnObj* b) {
    int priority = a->GetPriorityDrawOpa();
    int otherPriority = b->GetPriorityDrawOpa();
    if (priority == otherPriority) {
        return a->GetValueForSortOpa() < b->GetValueForSortOpa();
    }
    return priority < otherPriority;
}

inline bool LessByGetValueForSortXlu(const ScnObj* a, const ScnObj* b) {
    int priority = a->GetPriorityDrawXlu();
    int otherPriority = b->GetPriorityDrawXlu();
    if (priority == otherPriority) {
        return a->GetValueForSortXlu() < b->GetValueForSortXlu();
    }
    return priority < otherPriority;
}

} // namespace

IScnObjGather::CullingStatus ScnObjGather::Add(ScnObj* object, bool isOpaque, bool isTranslucent) {
    CullingStatus status = CULLINGSTATUS_INTERSECT;
    math::IntersectionResult result = math::INTERSECTION_INTERSECT;
    if (gpCullingFrustum != NULL) {
        u32 isEnabled;
        object->GetScnObjOption(ScnObj::OPTION_ENABLE_CULLING, &isEnabled);
        if (isEnabled) {
            math::AABB volume;
            object->GetBoundingVolume(ScnObj::BOUNDINGVOLUME_AABB_WORLD, &volume);
            result = gpCullingFrustum->IntersectAABB_Ex(&volume);
            if (result == math::INTERSECTION_OUTSIDE) {
                return CULLINGSTATUS_OUTSIDE;
            } else if (result == math::INTERSECTION_INSIDE) {
                status = CULLINGSTATUS_INSIDE;
            }
        }
    }
    if (isOpaque) {
        if (opaqueCount_ < capacity_) {
            opaque_[opaqueCount_++] = object;
        } else {
            return status;
        }
    }
    if (isTranslucent) {
        if (translucentCount_ < capacity_) {
            translucent_[translucentCount_++] = object;
        } else {
            return status;
        }
    }
    return status;
}

void ScnObjGather::ZSort() {
    std::sort(opaque_, opaque_ + opaqueCount_, LessZSortOpa);
    std::sort(translucent_, translucent_ + translucentCount_, LessZSortXlu);
}

void ScnObjGather::Sort() {
    std::sort(opaque_, opaque_ + opaqueCount_, LessByGetValueForSortOpa);
    std::sort(translucent_, translucent_ + translucentCount_, LessByGetValueForSortXlu);
}

void ScnObjGather::Sort(LessThanFunc opaque, LessThanFunc translucent) {
    std::sort(opaque_, opaque_ + opaqueCount_, opaque);
    std::sort(translucent_, translucent_ + translucentCount_, translucent);
}

void ScnObjGather::DrawOpa(ResMdlDrawMode* mode) {
    for (u32 i = 0; i != opaqueCount_;) {
        opaque_[i++]->G3dProc(G3dObj::G3DPROC_DRAW_OPA, 0, mode);
    }
}

void ScnObjGather::DrawXlu(ResMdlDrawMode* mode) {
    for (u32 i = 0; i != translucentCount_;) {
        translucent_[i++]->G3dProc(G3dObj::G3DPROC_DRAW_XLU, 0, mode);
    }
}

IScnObjGather::CheckStatus ScnObjGather::CheckScnObj(ScnObj* object) {
    return CHECKSTATUS_GATHER_SCNOBJ;
}

ScnObjGather::ScnObjGather(ScnObj** opaque, ScnObj** translucent, u32 capacity)
    : opaque_(opaque), translucent_(translucent), capacity_(capacity), opaqueCount_(0), translucentCount_(0) {}

} // namespace g3d
} // namespace nw4r
