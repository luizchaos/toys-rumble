#include "game/world/CStageCamera.h"

#include "game/core/Math.h"
#include "game/graphics/Screen.h"
#include "game/ui/IUIInput.h"
#include "game/world/BWorld.h"

using nw4r::g3d::Camera;
using nw4r::g3d::LightObj;
using nw4r::g3d::LightSet;
using nw4r::g3d::LightSetting;
using nw4r::math::MTX34;
using nw4r::math::VEC3;

static inline VEC3 Transform(const MTX34& mtx, const VEC3& v) {
    VEC3 result;
    nw4r::math::VEC3Transform(&result, &mtx, &v);
    return result;
}

CStageCamera::CStageCamera(u32 type) : BWorldCamera(type | TYPE), unk94(0) {}

CStageCamera::~CStageCamera() {}

void CStageCamera::LoadScript(int mode, const std::tr1::shared_ptr<CPpuEnv>& environment) {
    engine_.reset(new CPpuEngine);
    engine_->Load(this, "CStageCamera.pkc", mode, environment);
}

float CStageCamera::GetWorldAngle(const IUIInput* input) {
    if (input == NULL || !input->IsConnected() || !(0.0f < input->GetStickLength())) {
        return 0.0f;
    }

    MTX34 viewMtx;
    GetG3dCamera().GetCameraMtx(&viewMtx);
    MTX34 inverseMtx;
    if (!nw4r::math::MTX34Inv(&inverseMtx, &viewMtx)) {
        return 0.0f;
    }
    VEC3 eye(0.0f, 0.0f, 0.0f);
    eye = Transform(inverseMtx, eye);
    float sin;
    float cos;
    nw4r::math::SinCosFIdx(&sin, &cos, (256.0f / 360.0f) * (90.0f + input->GetStickAngle()));
    VEC3 direction(sin, 0.0f, cos);
    direction = Transform(inverseMtx, direction) - eye;
    return WrapSignedAngle(nw4r::math::Atan2Deg(direction.x, direction.z));
}

void CStageCamera::MoveLights() {
    LightSetting& setting = world_->GetScene()->GetLightSetting();
    for (int i = 0; i < static_cast<int>(setting.GetNumLightSet()); i++) {
        LightSet lightSet = setting.GetLightSet(i);
        for (u32 j = 0;; j++) {
            LightObj* light = lightSet.GetLightObj(j);
            if (light == NULL) {
                break;
            }
            if (light->IsSpotLight()) {
                VEC3 position;
                light->GetLightPos(&position);
                position.x = position_.x;
                position.z = position_.z;
                light->InitLightPos(position.x, position.y, position.z);
            }
        }
    }
}

void CStageCamera::Calc() {
    BWorldCamera::Calc();
    MoveLights();
    if (engine_) {
        engine_->Calc();
    }
}

void CStageCamera::OnIndexChange(int previousIndex) {
    if (GetIndex() < 0) {
        return;
    }
    Camera camera = GetG3dCamera();
    camera.SetPosition(position_);
    Camera::PostureInfo posture;
    posture.type = Camera::POSTURE_ROTATE;
    posture.rotation = VEC3(-45.0f, 0.0f, 0.0f);
    camera.SetPosture(posture);
    camera.SetPerspective(20.2561665f, Screen::GetAspectRatio(), 0.01f, 1000.0f);
}

void CStageCamera::OnLeaveWorld(BWorld* world) {
    BWorldCamera::OnLeaveWorld(world);
    if (engine_) {
        engine_->Reset();
    }
}
