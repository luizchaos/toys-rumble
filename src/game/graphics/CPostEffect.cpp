#include "game/graphics/CPostEffect.h"

#include <string.h>
#include <string>

#include "game/core/Memory.h"
#include "game/graphics/CModel.h"
#include "game/graphics/Display.h"
#include "game/graphics/Screen.h"
#include "game/graphics/WorkBuffer.h"
#include "game/io/CFileData.h"

using nw4r::g3d::Camera;
using nw4r::g3d::G3dObj;
using nw4r::g3d::ResMat;
using nw4r::g3d::ResMdl;
using nw4r::g3d::ResTexObj;
using nw4r::g3d::ResTexPlttInfo;
using nw4r::g3d::ScnMdl;
using nw4r::g3d::ScnObj;
using nw4r::g3d::ScnRoot;
using nw4r::math::MTX34;
using nw4r::math::VEC3;

std::tr1::shared_ptr<IPostEffect> IPostEffect::Create(bool unk, bool background) {
    std::tr1::shared_ptr<CFileData> file = LoadFile("5:/post_effect.arc", 0, background);
    std::tr1::shared_ptr<CPostEffect> effect(new CPostEffect(unk, file));
    return effect;
}

CPostEffect::CPostEffect(bool unk, std::tr1::shared_ptr<CFileData> file) : file_(file), unkC(unk) {
    scene_.reset(ScnRoot::Construct(GetGameAllocator(), NULL, 1, 4, 128, 128), DestroyG3dObj);
    scene_->SetCurrentCamera(0);
    Camera camera = scene_->GetCamera(0);
    camera.Init();
    VEC3 position(0.0f, 0.0f, 5.0f);
    camera.SetPosition(position);
    Camera::PostureInfo posture;
    posture.type = Camera::POSTURE_AIM;
    posture.target = VEC3(0.0f, 0.0f, 0.0f);
    posture.twist = 0.0f;
    camera.SetPosture(posture);
    camera.SetOrtho(0.5f, -0.5f, -0.5f, 0.5f, 0.1f, 10.0f);

    const GXRenderModeObj* mode = nw4r::g3d::G3DState::GetRenderModeObj();
    picture_.Init(GetWorkBuffer(0)->GetMemory(), GetWorkBuffer(0)->GetSize(), mode->fbWidth, mode->efbHeight,
                  GX_TF_RGB565, GX_CLAMP, GX_LINEAR);
}

inline void CPostEffect::Draw() {
    if (!models_.empty()) {
        Display::ResetState();
        GXSetZMode(GX_FALSE, GX_NEVER, GX_FALSE);
        GXSetAlphaCompare(GX_GREATER, 0, GX_AOP_AND, GX_ALWAYS, 0);
        GXSetAlphaUpdate(GX_FALSE);
        scene_->GetCamera(0);
        for (std::list<std::tr1::shared_ptr<CModel> >::iterator it = models_.begin(); it != models_.end(); ++it) {
            picture_.CopyFromEFB(false);
            scene_->Clear();
            scene_->PushBack((*it)->GetSceneObject());
            scene_->CalcWorld();
            scene_->CalcVtx();
            scene_->CalcMaterial();
            scene_->CalcView();
            scene_->GatherDrawScnObj();
            scene_->ZSort();
            scene_->DrawOpa();
            scene_->DrawXlu();
        }
    }
}

inline void CPostEffect::Calc() {
    if (!models_.empty()) {
        for (std::list<std::tr1::shared_ptr<CModel> >::iterator it = models_.begin(); it != models_.end(); ++it) {
            (*it)->UpdateFrame(1.0f);
        }
    }
}

inline void CPostEffect::Hide() {
    models_.clear();
}

// The textures with this name are the picture
inline void CPostEffect::SetPicture(std::tr1::shared_ptr<CModel> model) {
    ScnMdl* scnMdl = G3dObj::DynamicCast<ScnMdl>(model->GetSceneObject());
    ResMdl resMdl = scnMdl->GetResMdl();
    u32 materialCount = resMdl.GetResMatNumEntries();
    for (u32 i = 0; i < materialCount; i++) {
        ResMat material = resMdl.GetResMat(i);
        u32 textureCount = material.GetNumResTexPlttInfo();
        ScnMdl::CopiedMatAccess access(scnMdl, i);
        ResTexObj textures = access.GetResTexObj(false);
        for (u32 j = 0; j < textureCount; j++) {
            ResTexPlttInfo info = material.GetResTexPlttInfo(j);
            if (strcmp(info.GetTexResName().GetName(), "dummy_capture") == 0) {
                *textures.GetTexObj(info.ref().map) = picture_.GetTexObj();
                textures.Validate(info.ref().map);
            }
        }
    }
}

inline void CPostEffect::Show(int effect) {
    Hide();
    if (effect == EFFECT_NONE) {
        return;
    }

    const Desc& desc = gPostEffects[effect];
    std::tr1::shared_ptr<CModel> model(new CModel);
    std::string path = "5:/post_effect.arc/";
    path += desc.modelName;
    const char* paths[2] = {path.c_str(), NULL};
    CModel::LoadParams params = {paths, false, 1, 1, NULL};
    if (!model->Load(params, false)) {
        return;
    }
    SetPicture(model);
    if (desc.motionName != NULL) {
        model->Play(desc.motionName, 0.0f, 1.0f);
    } else {
        model->Play(0, 0.0f, 1.0f);
    }

    MTX34 mtx;
    switch (desc.scaleMode) {
    case SCALE_BY_WIDTH: {
        float aspect = Screen::GetAspectRatio();
        mtx = MTX34(1.0f / desc.width, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f / desc.width * aspect, 0.0f, 0.0f, 0.0f, 0.0f,
                    1.0f, 0.0f);
        break;
    }
    case SCALE_BY_HEIGHT: {
        float scale = 1.0f / desc.height;
        float aspect = Screen::GetAspectRatio();
        mtx = MTX34(1.0f / (desc.height * aspect), 0.0f, 0.0f, 0.0f, 0.0f, scale, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f);
        break;
    }
    case SCALE_BOTH:
        mtx = MTX34(1.0f / desc.width, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f / desc.height, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f);
        break;
    }
    model->GetSceneObject()->SetMtx(ScnObj::MTX_LOCAL, mtx);
    models_.push_back(model);
}
