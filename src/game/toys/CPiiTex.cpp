#include "game/toys/CPiiTex.h"

#include "game/graphics/Display.h"
#include "game/toys/CPiiPersonalData.h"
#include "game/toys/PictureCameras.h"
#include "game/toys/PiiSpeciesData.h"
#include "game/world/BWorld.h"
#include "game/world/BWorldCamera.h"
#include "nw4r/g3d.h"
#include "nw4r/math.h"
#include "revolution/gx.h"

void CPiiTex::Init(u16 width, u16 height) {
    texture_.reset(new COffScreenTexture);
    texture_->Create(width, height, GX_TF_RGB5A3, GX_CLAMP, GX_LINEAR);

    BWorld::Desc desc;
    desc.SetDrawType(BWorld::DRAW_ALPHA);
    desc.SetObjectCapacity(100);
    desc.SetOutlineCapacity(100);
    desc.SetScnObjCapacity(100);
    world_.reset(new BWorld(desc));

    std::tr1::shared_ptr<BWorldCamera> camera(new BWorldCamera(BWorldObj::TYPE_CAMERA));
    world_->AddCamera(camera);
    world_->SetCurrentCamera(camera);
}

CPiiTex::CPiiTex(u16 width, u16 height) {
    Init(width, height);
}

CPiiTex::CPiiTex(std::tr1::shared_ptr<CPiiPersonalData> toy, u16 width, u16 height) {
    Init(width, height);
    Add(toy);
}

CPiiTex::~CPiiTex() {}

int CPiiTex::Add(std::tr1::shared_ptr<CPiiPersonalData> data) {
    std::tr1::shared_ptr<CPii> toy(new CPii(data, BWorldObj::TYPE_TOY));
    toys_.push_back(toy);
    toy->Load(false);
    toy->SetScale(nw4r::math::VEC3(1.0f, 1.0f, 1.0f));
    world_->Add(toy);
    toy->PlayToyMotion(0, 0.0f, 1.0f);
    toy->SetVisible(true);
    AimCamera();
    return toys_.size() - 1;
}

void CPiiTex::SetVisible(u32 index, bool isVisible) {
    if (index < toys_.size()) {
        toys_[index]->SetVisible(isVisible);
        AimCamera();
    }
}

nw4r::lyt::TexMap CPiiTex::GetTexMap() const {
    nw4r::lyt::TexMap map;
    map.SetImage(texture_->GetImage());
    map.SetSize(texture_->GetWidth(), texture_->GetHeight());
    map.SetTexelFormat(texture_->GetFormat());
    return map;
}

void CPiiTex::Calc() {
    world_->Calc();
}

void CPiiTex::CalcMtx() {
    world_->CalcMtx();
}

void CPiiTex::CalcView() {
    world_->CalcView();

    GXInvalidateVtxCache();
    GXInvalidateTexAll();
    Display::ResetState();
    Display::SetPixelFormat(GX_PF_RGB8_Z24, GX_ZC_LINEAR);
    world_->Draw();

    GXSetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE);
    GXSetColorUpdate(GX_TRUE);
    GXSetAlphaUpdate(GX_TRUE);
    texture_->CopyFromEFB(true);
}

void CPiiTex::AimCamera() {
    const PiiSpeciesData* data;
    if (toys_.size() == 0) {
        data = GetSpeciesData(1, 0);
    } else {
        data = toys_[0]->GetData()->GetSpeciesData();
        for (std::vector<std::tr1::shared_ptr<CPii> >::iterator it = toys_.begin(); it != toys_.end(); ++it) {
            if ((*it)->BWorldObj::IsVisible()) {
                data = (*it)->GetData()->GetSpeciesData();
                break;
            }
        }
    }

    PictureCamera params = gPictureCameras[static_cast<u16>(data->GetSpecies())];
    if (params.size == 0) {
        params.size = 1000;
        params.height = 500;
        params.angle = 20;
    }

    nw4r::g3d::Camera camera = world_->GetCurrentCamera()->GetG3dCamera();
    u16 height = texture_->GetHeight();
    u16 width = texture_->GetWidth();
    camera.SetViewport(0.0f, 0.0f, width, height);

    float sin;
    float cos;
    nw4r::math::SinCosFIdx(&sin, &cos, 0.7111111f * params.angle);
    nw4r::math::VEC3 position(50.5f * sin, params.height / 1000.0f, 50.5f * cos);
    float extent = params.size / 1000.0f;
    extent *= 0.5f;
    camera.SetOrtho(extent, -extent, -extent, extent, 1.0f, 100.0f);
    camera.SetPosition(position);

    nw4r::g3d::Camera::PostureInfo posture;
    posture.type = nw4r::g3d::Camera::POSTURE_AIM;
    posture.target = nw4r::math::VEC3(0.0f, position.y, 0.0f);
    posture.twist = 0.0f;
    camera.SetPosture(posture);
}
