#include "game/world/CShadowCamera.h"

#include <algorithm>

#include "game/core/Math.h"
#include "game/core/Memory.h"
#include "game/graphics/CModel.h"
#include "game/world/BWorld.h"
#include "nw4r/g3d.h"
#include "nw4r/math.h"
#include "nw4r/ut.h"
#include "revolution/gx.h"
#include "revolution/os/OSCache.h"
#include "revolution/os.h"

using nw4r::math::MTX34;
using nw4r::math::VEC3;

namespace {

const float FAR_EDGE_DISTANCE = 5.0f; // When the picture has the horizon

// In the unused bytes of the data of a material, that several models share
const u8 SHADOW_MARK = 195;

} // namespace

inline bool NormalizeSafe(VEC3* result, const VEC3* v) {
    if (v->x == 0.0f && v->y == 0.0f && v->z == 0.0f) {
        return false;
    }
    VEC3 normalized;
    nw4r::math::VEC3Normalize(&normalized, v);
    if (isfinite(normalized.x) && isfinite(normalized.y) && isfinite(normalized.z)) {
        *result = normalized;
        return true;
    }
    return false;
}

inline bool Invert(MTX34* result, const MTX34* mtx) {
    return nw4r::math::MTX34Inv(result, mtx);
}

CShadowCamera::CShadowCamera(u32 type)
    : BWorldCamera(type | TYPE), usesAlpha_(true), alpha_(255), followsLight_(true), lightSet_(0), light_(0),
      groundHeight_(0.0f) {}

CShadowCamera::~CShadowCamera() {}

void CShadowCamera::Setup(u16 width, u16 height, int textureCount, bool usesAlpha) {
    textureCount_ = textureCount;
    usesAlpha_ = usesAlpha;

    u32 size = GXGetTexBufferSize(width, height, GX_TF_I8, GX_FALSE, 0);
    std::tr1::shared_ptr<u8> image(static_cast<u8*>(Memory::Alloc(size)), Memory::Free);
    DCFlushRange(image.get(), size);
    for (int i = 0; i < textureCount_; ++i) {
        u16 textureWidth = width >> i;
        u16 textureHeight = height >> i;
        textures_[i].Init(std::tr1::shared_ptr<u8>(image), size, textureWidth, textureHeight, GX_TF_I8, GX_CLAMP,
                          GX_LINEAR);
    }
}

void CShadowCamera::UpdateVisibility() {
    SetVisible(UpdateProjection());
}

bool CShadowCamera::UpdateProjection() {
    BWorldCamera* viewer = world_->GetCurrentCamera();
    if (viewer == NULL) {
        return false;
    }
    nw4r::g3d::LightSet lights = world_->GetScene()->GetLightSet(lightSet_);
    if (!lights.IsValid()) {
        return false;
    }
    nw4r::g3d::LightObj* light = lights.GetLightObj(light_);
    if (light == NULL) {
        return false;
    }

    VEC3 lightPosition(-1.0f, 3.0f, -1.0f);
    light->GetLightPos(&lightPosition);
    VEC3 lightDirection;
    if (!NormalizeSafe(&lightDirection, &lightPosition)) {
        return false;
    }

    nw4r::g3d::Camera camera = viewer->GetG3dCamera();
    float near = camera.ref().near;
    float bottom;
    float left;
    float top;
    float right;
    switch (camera.ref().flags & (nw4r::g3d::CameraData::FLAG_FRUSTUM | nw4r::g3d::CameraData::FLAG_PERSPECTIVE |
                                  nw4r::g3d::CameraData::FLAG_ORTHO)) {
    case nw4r::g3d::CameraData::FLAG_FRUSTUM:
        top = camera.ref().top;
        bottom = camera.ref().bottom;
        left = camera.ref().left;
        right = camera.ref().right;
        break;
    case nw4r::g3d::CameraData::FLAG_PERSPECTIVE:
        top = nw4r::math::TanDeg(0.5f * camera.ref().fovY);
        top *= near;
        right = top * camera.ref().aspect;
        bottom = -top;
        left = -right;
        break;
    default:
        return false;
    }

    // The corners of the picture in the world, then on the ground
    VEC3 corners[4];
    MTX34 viewMtx;
    viewer->GetG3dCamera().GetCameraMtx(&viewMtx);
    MTX34 worldMtx;
    if (!Invert(&worldMtx, &viewMtx)) {
        return false;
    }
    corners[0] = VEC3(left, top, -near);
    corners[1] = VEC3(right, top, -near);
    corners[2] = VEC3(right, bottom, -near);
    corners[3] = VEC3(left, bottom, -near);
    PSMTXMultVecArray(worldMtx, reinterpret_cast<Vec*>(corners), reinterpret_cast<Vec*>(corners), 4);

    VEC3 eye;
    viewer->GetG3dCamera().GetPosition(&eye);
    nw4r::math::PLANE ground;
    ground.normal = VEC3(0.0f, 1.0f, 0.0f);
    ground.distance = -groundHeight_;
    float distances[4];
    for (int i = 0; i < 4; ++i) {
        nw4r::math::LINE3 ray(eye, corners[i] - eye);
        nw4r::math::VEC3Normalize(&ray.direction, &ray.direction);
        if (nw4r::math::IntersectionLine3Plane(&ray, &ground, &distances[i], &corners[i]) !=
            nw4r::math::INTERSECTION_1) {
            distances[i] = -1.0f;
        }
    }

    if (distances[0] < 0.0f && distances[1] < 0.0f) {
        if (0.0f < distances[2] && 0.0f < distances[3]) {
            VEC3 origin(eye.x, 0.0f, eye.y); // Probably a mistake of the game: this y should be z
            corners[3].y = 0.0f;
            corners[2].y = 0.0f;
            nw4r::math::LINE3 leftRay(origin, corners[3] - origin);
            nw4r::math::VEC3Normalize(&leftRay.direction, &leftRay.direction);
            nw4r::math::LINE3 rightRay(origin, corners[2] - origin);
            nw4r::math::VEC3Normalize(&rightRay.direction, &rightRay.direction);
            corners[0] = corners[3] + leftRay.direction * FAR_EDGE_DISTANCE;
            corners[1] = corners[2] + rightRay.direction * FAR_EDGE_DISTANCE;
        } else {
            return false;
        }
    }

    nw4r::g3d::Camera shadowCamera = GetG3dCamera();
    float min;
    float max;
    max = 1.0f;
    min = -1.0f;
    float viewNear = viewer->GetG3dCamera().ref().near;
    float viewFar = viewer->GetG3dCamera().ref().far;
    shadowCamera.SetOrtho(max, min, min, max, viewNear, viewFar);
    shadowCamera.SetViewport(0.0f, 0.0f, textures_[0].GetWidth(), textures_[0].GetHeight());

    VEC3 center = (corners[0] + corners[1] + corners[2] + corners[3]) / 4.0f;
    float distance = (viewFar - viewNear) / 2.0f;
    VEC3 position = center + lightDirection * distance;
    shadowCamera.SetPosition(position);

    nw4r::g3d::Camera::PostureInfo posture;
    posture.type = nw4r::g3d::Camera::POSTURE_AIM;
    posture.target = center;
    posture.twist = 0.0f;
    shadowCamera.SetPosture(posture);

    // Turns the camera to put the longest side along the texture
    VEC3 viewCorners[4];
    MTX34 shadowMtx;
    shadowCamera.GetCameraMtx(&shadowMtx);
    PSMTXMultVecArray(shadowMtx, reinterpret_cast<Vec*>(corners), reinterpret_cast<Vec*>(viewCorners), 4);
    float longest = 0.0f; // Squared
    VEC3 longestSide;
    for (int i = 0; i < 4; ++i) {
        VEC3 side = viewCorners[i] - viewCorners[(i + 1) % 4];
        float length = side.LenSq();
        if (longest <= length) {
            longest = length;
            longestSide = side;
        }
    }
    posture.twist = nw4r::math::Atan2Deg(longestSide.y, longestSide.x);
    shadowCamera.SetPosture(posture);

    shadowCamera.GetCameraMtx(&shadowMtx);
    PSMTXMultVecArray(shadowMtx, reinterpret_cast<Vec*>(corners), reinterpret_cast<Vec*>(viewCorners), 4);
    float maxY = viewCorners[0].y;
    float minY = viewCorners[0].y;
    float maxX = viewCorners[0].x;
    float minX = viewCorners[0].x;
    for (int i = 1; i < 4; ++i) {
        maxY = Max(maxY, viewCorners[i].y);
        minY = Min(minY, viewCorners[i].y);
        maxX = Max(maxX, viewCorners[i].x);
        minX = Min(minX, viewCorners[i].x);
    }
    shadowCamera.SetOrtho(maxY, minY, minX, maxX, viewNear, viewFar);
    return true;
}

// Adds the texture of the shadows after the other stages of the material
static void AddShadow(nw4r::g3d::ResMat material, nw4r::g3d::ScnMdl::CopiedMatAccess& parts,
                      const COffScreenTexture& texture, nw4r::ut::Color color, int camera, bool usesAlpha) {
    u8 newStageCount = usesAlpha ? 2 : 1;

    nw4r::g3d::ResGenMode genMode = parts.GetResGenMode(false);
    nw4r::g3d::ResMatTevColor tevColor = parts.GetResMatTevColor(false);
    nw4r::g3d::ResMatTexCoordGen texCoordGen = parts.GetResMatTexCoordGen(false);
    nw4r::g3d::ResTexObj texObj = parts.GetResTexObj(false);
    nw4r::g3d::ResTexSrt texSrt = parts.GetResTexSrt(false);
    nw4r::g3d::ResTev tev = parts.GetResTev(false);

    u32 textureCount = material.GetNumResTexPlttInfo();
    u32 texCoordCount = genMode.GXGetNumTexGens();
    u32 stageCount = genMode.GXGetNumTevStages();
    if (textureCount > 7) {
        OSReport("mat '%s' has more than %d textures.(%d)\n", material.GetName(), 7, textureCount);
        return;
    }
    if (texCoordCount > 7) {
        OSReport("mat '%s' has more than %d tex coord gens.(%d)\n", material.GetName(), 7, texCoordCount);
        return;
    }
    if (stageCount > 16 - newStageCount) {
        OSReport("mat '%s' has more than %d tev stages.(%d)\n", material.GetName(), 16 - newStageCount, stageCount);
        return;
    }

    GXTevStageID second = static_cast<GXTevStageID>(stageCount + 1);
    void* texObjPointer = &texObj; // The compiler orders the next lines by it
    texObjPointer = static_cast<void*>(texObjPointer);
    GXPTTexMtx matrix = static_cast<GXPTTexMtx>(GX_PTTEXMTX0 + texCoordCount * 3);
    GXTexMapID map = static_cast<GXTexMapID>(textureCount);
    *static_cast<nw4r::g3d::ResTexObj*>(texObjPointer)->GetTexObj(map) = texture.GetTexObj();
    texObj.Validate(map);

    u32 totalStageCount = stageCount + newStageCount;
    genMode.GXSetNumTevStages(totalStageCount);
    genMode.GXSetNumTexGens(texCoordCount + 1);

    tevColor.GXSetTevKColor(GX_KCOLOR3, color);
    tevColor.DCStore(false);

    texCoordGen.GXSetTexCoordGen2(static_cast<GXTexCoordID>(texCoordCount), GX_TG_MTX3x4, GX_TG_POS, GX_FALSE, matrix);
    texCoordGen.DCStore(false);

    texSrt.SetEffectMtx(texCoordCount, NULL);
    texSrt.SetMapMode(texCoordCount, 2, camera, -1);
    texSrt.ref().flags = (texSrt.ref().flags & ~(0xF << (texCoordCount * 4))) | (0xF << (texCoordCount * 4));

    if (tev.ref().unusedToo[7] != 0) {
        return;
    }

    tev.SetNumTevStages(totalStageCount);
    GXTevStageID first = static_cast<GXTevStageID>(stageCount);
    GXTexCoordID texCoord = static_cast<GXTexCoordID>(texCoordCount);
    if (usesAlpha) {
        tev.GXSetTevKColorSel(first, GX_TEV_KCSEL_K3_A);
        tev.GXSetTevKColorSel(second, GX_TEV_KCSEL_K3);
        tev.GXSetTevOrder(first, texCoord, map, GX_COLOR_NULL);
        tev.GXSetTevColorIn(first, GX_CC_ZERO, GX_CC_KONST, GX_CC_TEXA, GX_CC_ZERO);
        tev.GXSetTevColorOp(first, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVREG0);
        tev.GXSetTevAlphaIn(first, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_APREV);
        tev.GXSetTevAlphaOp(first, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
        tev.GXSetTevOrder(second, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR_NULL);
        tev.GXSetTevColorIn(second, GX_CC_CPREV, GX_CC_KONST, GX_CC_C0, GX_CC_ZERO);
        tev.GXSetTevColorOp(second, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
        tev.GXSetTevAlphaIn(second, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_APREV);
        tev.GXSetTevAlphaOp(second, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    } else {
        tev.GXSetTevKColorSel(first, GX_TEV_KCSEL_K3);
        tev.GXSetTevOrder(first, texCoord, map, GX_COLOR_NULL);
        tev.GXSetTevColorIn(first, GX_CC_CPREV, GX_CC_KONST, GX_CC_TEXA, GX_CC_ZERO);
        tev.GXSetTevColorOp(first, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
        tev.GXSetTevAlphaIn(first, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_APREV);
        tev.GXSetTevAlphaOp(first, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    }
    tev.ref().unusedToo[6] = stageCount;
    tev.ref().unusedToo[7] = SHADOW_MARK;
    tev.DCStore(false);
}

inline void AddShadow(CShadowCamera* camera, nw4r::g3d::ResMat material, nw4r::g3d::ScnMdl::CopiedMatAccess& parts,
                      const nw4r::ut::Color& color, const bool& usesAlpha) {
    AddShadow(material, parts, camera->GetTexture(camera->GetTextureCount() - 1), color, camera->GetIndex(), usesAlpha);
}

void CShadowCamera::SetupModel(std::tr1::shared_ptr<CModel> model) {
    nw4r::g3d::ScnMdl* object = nw4r::g3d::G3dObj::DynamicCast<nw4r::g3d::ScnMdl>(model->GetSceneObject());
    nw4r::g3d::ResMdl resource = object->GetResMdl();
    u32 materialCount = resource.GetResMatNumEntries();
    for (u32 i = 0; i < materialCount; ++i) {
        nw4r::g3d::ResMat material = resource.GetResMat(i);
        nw4r::g3d::ResUserData userData = material.GetResUserData();
        if (!userData.IsValid()) {
            continue;
        }
        nw4r::g3d::ResUserDataEntry entry = userData.GetEntry("SHADOW_RGBA");
        if (!entry.IsValid() || entry.GetType() != nw4r::g3d::ResUserDataEntry::TYPE_INT || entry.GetCount() != 1) {
            continue;
        }

        GXColor color = entry.GetColor();
        if (!usesAlpha_) {
            alpha_ = std::min(alpha_, color.a);
        }
        nw4r::g3d::ScnMdl::CopiedMatAccess parts(object, i);
        AddShadow(this, material, parts, color, usesAlpha_);
    }
}

void CShadowCamera::ChooseLight() {
    BWorld* world = world_;
    if (world != NULL) {
        nw4r::g3d::LightSetting& setting = world->GetScene()->GetLightSetting();
        for (int i = 0; i < static_cast<int>(setting.GetNumLightSet()); ++i) {
            nw4r::g3d::LightSet lights = setting.GetLightSet(i);
            for (u32 j = 0;; ++j) {
                nw4r::g3d::LightObj* light = lights.GetLightObj(j);
                if (light == NULL) {
                    break;
                }
                if (light->IsDiffuseLight()) {
                    lightSet_ = i;
                    light_ = j;
                    followsLight_ = true;
                    return;
                }
            }
        }
    }
    lightSet_ = 0;
    light_ = 0;
    followsLight_ = true;
}
