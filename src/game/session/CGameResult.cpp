// First, for the order of the data
#include <string>

#include "game/world/IGameResult.h"

#include <algorithm>
#include <list>
#include <map>
#include <memory>
#include <vector>

#include "game/audio/Sound.h"
#include "game/core/CFiber.h"
#include "game/core/Easing.h"
#include "game/core/Math.h"
#include "game/graphics/CEffect.h"
#include "game/graphics/CModel.h"
#include "game/graphics/COffScreenTexture.h"
#include "game/graphics/EffectInfo.h"
#include "game/graphics/WorkBuffer.h"
#include "game/input/Controllers.h"
#include "game/io/CRemoteMemory.h"
#include "game/io/l10n_files.h"
#include "game/session/CPlayer.h"
#include "game/session/IGameSession.h"
#include "game/text/Font.h"
#include "game/text/Message.h"
#include "game/toys/CPii.h"
#include "game/toys/CPiiBox.h"
#include "game/toys/CPiiCollectionBox.h"
#include "game/toys/CPiiPersonalData.h"
#include "game/toys/PiiSpeciesData.h"
#include "game/ui/BUILayout.h"
#include "game/ui/CLayout.h"
#include "game/ui/CUIManager.h"
#include "game/ui/CUIPiiSpec.h"
#include "game/ui/IDlgMsgWin.h"
#include "game/ui/IPauseMenu.h"
#include "game/ui/IUIInput.h"
#include "game/world/BModelObj.h"
#include "game/world/BWorld.h"
#include "game/world/BWorldCamera.h"
#include "game/world/MapDesc.h"
#include "nw4r/g3d.h"

using nw4r::g3d::Camera;
using nw4r::g3d::CameraData;
using nw4r::g3d::G3dObj;
using nw4r::g3d::ResMat;
using nw4r::g3d::ResTexObj;
using nw4r::g3d::ResTexPlttInfo;
using nw4r::g3d::ScnMdl;
using nw4r::g3d::ScnObj;
using nw4r::math::MTX34;
using nw4r::math::VEC3;

typedef std::tr1::shared_ptr<CPiiPersonalData> ToyDataPtr;

namespace {

enum {
    SOUND_TOY = 0x54,
    SOUND_TOY_WITH_TITLE = 0x33B,
    SOUND_STRONGEST = 0x33C,
};

enum {
    MESSAGE_TITLE = 0x600F3,
    EFFECT_STRONGEST = 57,
};

bool IsOlder(const ToyDataPtr& a, const ToyDataPtr& b) {
    if (a->GetTime() != b->GetTime()) {
        return a->GetTime() < b->GetTime();
    }
    return a < b;
}

ToyDataPtr FindStrongest(const CPiiBox::ToyList& toys) {
    ToyDataPtr strongest;
    for (CPiiBox::ToyList::const_iterator it = toys.begin(); it != toys.end(); ++it) {
        if (!strongest || strongest->GetBattlePoints() < (*it)->GetBattlePoints()) {
            strongest = *it;
        }
    }
    return strongest;
}

inline ScnMdl* ToScnMdl(ScnObj* object) {
    return object != NULL ? G3dObj::DynamicCast<ScnMdl>(object) : NULL;
}

// The texture keeps the options of the one that it takes the place of
bool ReplaceTexture(ScnMdl* model, const char* materialName, const char* textureName, const GXTexObj& texture) {
    ResMat material = model->GetResMdl().GetResMat(materialName);
    if (!material.IsValid()) {
        return false;
    }
    u32 textureCount = material.GetNumResTexPlttInfo();
    ScnMdl::CopiedMatAccess access(model, material.GetID());
    ResTexObj textures = access.GetResTexObj(false);
    bool isReplaced = false;
    for (u32 i = 0; i < textureCount; i++) {
        ResTexPlttInfo info = material.GetResTexPlttInfo(i);
        std::string name(info.GetTexResName().GetName());
        if (name != textureName || info.HasPalette()) {
            continue;
        }
        GXTexObj* target = textures.GetTexObj(info.ref().map);
        *target = texture;
        GXInitTexObjWrapMode(target, info.ref().wrapS, info.ref().wrapT);
        GXInitTexObjFilter(target, info.ref().minFilter, info.ref().magFilter);
        textures.Validate(info.ref().map);
        isReplaced = true;
    }
    return isReplaced;
}

void KeepStronger(ToyDataPtr& strongest, const ToyDataPtr& other) {
    if (other && (!strongest || strongest->GetBattlePoints() < other->GetBattlePoints())) {
        strongest = other;
    }
}

} // namespace

int GetBestBattlePoints() {
    ToyDataPtr strongest;
    for (int i = 0; i < 4; i++) {
        CPlayer* player = IGameSession::GetInstance()->GetPlayer(i);
        if (player->HasJoined()) {
            KeepStronger(strongest, FindStrongest(player->GetBox().GetToys()));
            IController* controller = player->GetController();
            if (controller != NULL && controller->IsConnected() &&
                controller->GetType() == IController::TYPE_WII_REMOTE) {
                CRemoteMemory* memory = IGameSession::GetInstance()->GetRemoteMemory(controller->GetChannel());
                KeepStronger(strongest, FindStrongest(memory->GetBox()->GetToys()));
            }
        }
    }
    KeepStronger(strongest, FindStrongest(IGameSession::GetInstance()->GetTeamBox()->GetToys()));
    return strongest ? strongest->GetBattlePoints() : 0;
}

namespace {

// The toys that the players found, one after the other on a table that reflects them
class CGameResult : public IGameResult {
public:
    explicit CGameResult(const MapDesc& mapDesc)
        : mapDesc_(&mapDesc), uiManager_(new CUIManager), layout_(new BUILayout), toySpec_(new CUIPiiSpec),
          current_(0) {
        const GXRenderModeObj* mode = nw4r::g3d::G3DState::GetRenderModeObj();
        picture_.Init(GetWorkBuffer(0)->GetMemory(), GetWorkBuffer(0)->GetSize(), mode->fbWidth, mode->efbHeight,
                      GX_TF_RGB565, GX_CLAMP, GX_NEAR);
    }

    void Load(bool background);

    virtual BWorld* GetWorld() const { return worlds_[WORLD_REAL].get(); }
    virtual const MapDesc& GetMapDesc() const { return *mapDesc_; }
    virtual IPauseMenu* GetPauseMenu() { return pauseMenu_.get(); }
    virtual void Calc();
    virtual void CalcMtx();
    virtual void CalcView();
    virtual void Draw();
    virtual void RunAction();

private:
    enum World {
        WORLD_REAL,
        WORLD_MIRROR,
        WORLD_COUNT,
    };

    enum PositionType {
        POSITION_FROM,
        POSITION_TO,
        POSITION_COUNT,
    };

    struct Toy {
        u32 player;
        VEC3 positions[POSITION_COUNT];
        ToyDataPtr data;
        std::tr1::shared_ptr<CPii> objects[WORLD_COUNT];
        float height; // Over the table
    };
    typedef std::vector<Toy> ToyVector;

    void FindToys();
    void PlaceToys(int type, int current);
    void UpdateObjects();
    void MoveMirrorCamera();

    const MapDesc* mapDesc_;
    std::tr1::shared_ptr<CUIManager> uiManager_;
    std::tr1::shared_ptr<BUILayout> layout_;
    std::tr1::shared_ptr<CUIPiiSpec> toySpec_;
    std::tr1::shared_ptr<IDlgMsgWin> messageWindow_;
    std::tr1::shared_ptr<IPauseMenu> pauseMenu_;
    std::tr1::shared_ptr<BWorld> worlds_[WORLD_COUNT];
    std::tr1::shared_ptr<BWorldCamera> cameras_[WORLD_COUNT];
    ToyVector toys_;
    int current_;
    int bestBattlePoints_;
    COffScreenTexture picture_; // Of the mirror world
};

inline void CGameResult::Load(bool background) {
    std::tr1::shared_ptr<FontMap> fonts = GetDefaultFonts();
    const char* const* paths = gCommonLayoutPaths;
    layout_->Load(paths, "gameresult", fonts, background);
    layout_->SetText("time", GetMessageOrEmpty(MESSAGE_TITLE));
    toySpec_->Load(paths, "piispec", fonts, background);
    uiManager_->AddChild(layout_);
    layout_->AttachChild("PIISPEC", toySpec_);
    pauseMenu_ = IPauseMenu::Create(*mapDesc_, true, true);

    BWorld::Desc desc;
    desc.SetDrawType(BWorld::DRAW_NORMAL);
    desc.SetEffectCapacity(128);
    desc.SetObjectCapacity(1024);
    desc.SetOutlineCapacity(512);
    desc.SetModelCapacity(512);
    desc.SetScnObjCapacity(1024);
    desc.SetSoundListenerEnable(true);
    for (int i = 0; i < WORLD_COUNT; i++) {
        worlds_[i].reset(new BWorld(desc));
        cameras_[i].reset(new BWorldCamera(BWorldObj::TYPE_CAMERA));
        worlds_[i]->AddCamera(cameras_[i]);
        worlds_[i]->SetCurrentCamera(cameras_[i]);
        if (i == WORLD_REAL) {
            cameras_[i]->LoadAnimations("5:/event/result.arc/event.brres", background);
            cameras_[i]->PlayMotion("result", 0.0f, 1.0f);
        }
    }

    {
        std::tr1::shared_ptr<CModel> model(new CModel);
        std::string path("5:/event/result.arc/result2.brres");
        const char* modelPaths[2] = {NULL, NULL};
        modelPaths[0] = path.c_str();
        CModel::LoadParams params = {modelPaths, false, 1, 0, NULL};
        if (model->Load(params, background)) {
            ScnMdl* scnMdl = ToScnMdl(model->GetSceneObject());
            ReplaceTexture(scnMdl, "TUBE", "ref_dummy", picture_.GetTexObj());
            std::tr1::shared_ptr<BModelObj> table(new BModelObj(BWorldObj::TYPE_MODEL));
            table->ChangeModel(model, 1);
            table->SetVisible(true);
            worlds_[WORLD_REAL]->Add(table);
        }
    }

    {
        std::tr1::shared_ptr<CModel> model(new CModel);
        std::string path("5:/event/result.arc/result.brres");
        const char* modelPaths[2] = {NULL, NULL};
        modelPaths[0] = path.c_str();
        CModel::LoadParams params = {modelPaths, false, 0, 0, NULL};
        if (model->Load(params, background)) {
            std::tr1::shared_ptr<BModelObj> room(new BModelObj(BWorldObj::TYPE_MODEL));
            room->ChangeModel(model, 1);
            room->SetVisible(true);
            worlds_[WORLD_MIRROR]->Add(room);
        }
    }

    FindToys();
    current_ = -1;
    PlaceToys(POSITION_TO, current_);
    UpdateObjects();
    bestBattlePoints_ = GetBestBattlePoints();
    toySpec_->SetVisible(toys_.size() != 0);
}

inline void CGameResult::FindToys() {
    std::map<const void*, u32> players;
    std::vector<ToyDataPtr> found;
    for (int i = 0; i < 4; i++) {
        CPlayer* player = IGameSession::GetInstance()->GetPlayer(i);
        if (player->HasJoined()) {
            const CPiiBox::ToyList& toys = player->GetBox().GetToys();
            for (CPiiBox::ToyList::const_iterator it = toys.begin(); it != toys.end(); ++it) {
                ToyDataPtr data = *it;
                data->SetAbilityHidden(false);
                found.push_back(data);
                players[data.get()] = i;
            }
        }
    }
    std::sort(found.begin(), found.end(), IsOlder);
    toys_.reserve(found.size());
    for (std::vector<ToyDataPtr>::iterator it = found.begin(); it != found.end(); ++it) {
        Toy toy;
        toy.player = players[(*it).get()];
        toy.data = *it;
        toy.height = 0.01f;
        const PiiSpeciesData* species = toy.data->GetSpeciesData();
        // By number, for the ones that would go through the table or float too high
        switch (static_cast<u16>(species->GetSpecies())) {
        case 50:
            toy.height = 0.04f;
            break;
        case 51:
            toy.height = 0.05f;
            break;
        case 93:
            toy.height = 0.2f;
            break;
        case 472:
            toy.height = 0.35f;
            break;
        case 82:
            toy.height = 0.25f;
            break;
        case 83:
            toy.height = 0.04f;
            break;
        case 104:
            toy.height = 0.03f;
            break;
        case 105:
            toy.height = 0.05f;
            break;
        case 407:
            toy.height = 0.05f;
            break;
        case 22:
            toy.height = 0.1f;
            break;
        case 63:
            toy.height = 0.05f;
            break;
        case 116:
            toy.height = 0.1f;
            break;
        case 117:
            toy.height = 0.03f;
            break;
        case 131:
            toy.height = 0.04f;
            break;
        case 140:
            toy.height = 0.07f;
            break;
        case 144:
            toy.height = 0.08f;
            break;
        case 145:
            toy.height = 0.1f;
            break;
        case 146:
            toy.height = 0.08f;
            break;
        case 147:
            toy.height = 0.1f;
            break;
        case 148:
            toy.height = 0.1f;
            break;
        case 149:
            toy.height = 0.1f;
            break;
        case 412:
            toy.height = 0.01f;
            break;
        case 413:
            toy.height = 0.02f;
            break;
        case 442:
            toy.height = 0.03f;
            break;
        case 455:
            toy.height = 0.1f;
            break;
        case 474:
            toy.height = 0.1f;
            break;
        case 477:
            toy.height = 0.1f;
            break;
        case 473:
        default:
            if (species->IsFlying()) {
                toy.height = 0.15f;
            } else {
                switch (species->GetBoneType()) {
                case 3:
                    toy.height = 0.15f;
                    break;
                case 4:
                    toy.height = 0.15f;
                    break;
                }
            }
            break;
        }
        toys_.push_back(toy);
    }
}

// In a line, with the ones that were already shown farther from each other
inline void CGameResult::PlaceToys(int type, int current) {
    for (u32 i = 0; i < toys_.size(); i++) {
        Toy& toy = toys_[i];
        int offset = i - current;
        toy.positions[type].x = offset * (offset < 0 ? 2.0f : 1.0f);
        toy.positions[type].y = toy.height;
        toy.positions[type].z = 0.0f;
    }
}

// Only the toys near the current one and near the end of the line have models
inline void CGameResult::UpdateObjects() {
    int i = 0;
    int tail = toys_.size() - 35;
    for (ToyVector::iterator it = toys_.begin(); it != toys_.end(); ++it, ++i) {
        if ((current_ - 5 <= i && i < current_ + 30) || tail <= i) {
            if (!it->objects[WORLD_REAL]) {
                it->objects[WORLD_REAL].reset(new CPii(it->data, BWorldObj::TYPE_TOY));
                it->objects[WORLD_REAL]->Load(false);
                it->objects[WORLD_REAL]->SetVisible(true);
                it->objects[WORLD_REAL]->SetBoundsEnabled(false);
                it->objects[WORLD_REAL]->PlayToyMotion(0, 0.0f, 1.0f);
                worlds_[WORLD_REAL]->Add(it->objects[WORLD_REAL]);
                it->objects[WORLD_MIRROR].reset(new CPii(it->data, BWorldObj::TYPE_TOY));
                it->objects[WORLD_MIRROR]->Load(false);
                it->objects[WORLD_MIRROR]->SetVisible(true);
                it->objects[WORLD_MIRROR]->SetBoundsEnabled(false);
                it->objects[WORLD_MIRROR]->PlayToyMotion(0, 0.0f, 1.0f);
                worlds_[WORLD_MIRROR]->Add(it->objects[WORLD_MIRROR]);
            }
            VEC3 position = it->positions[POSITION_TO];
            it->objects[WORLD_REAL]->SetPosition(position);
            it->objects[WORLD_MIRROR]->SetPosition(position);
        } else if (it->objects[WORLD_REAL]) {
            worlds_[WORLD_REAL]->Remove(it->objects[WORLD_REAL]);
            worlds_[WORLD_MIRROR]->Remove(it->objects[WORLD_MIRROR]);
            it->objects[WORLD_REAL].reset();
            it->objects[WORLD_MIRROR].reset();
        }
    }
}

} // namespace

std::tr1::shared_ptr<IGameResult> IGameResult::Create(const MapDesc& mapDesc, bool background) {
    std::tr1::shared_ptr<CGameResult> result(new CGameResult(mapDesc));
    result->Load(background);
    return result;
}

namespace {

const int MAX_MOVE_FRAMES = 30;

template <typename T> T Lerp(const T& from, const T& to, float time) {
    return (to - from) * time + from;
}

#pragma dont_inline on
inline void CGameResult::RunAction() {
    enum { ACTION_NEXT, ACTION_PREVIOUS, ACTION_LAST };

    IGameSession::GetInstance()->SetFade(0, -1);
    CFiber::YieldReady();
    while (IGameSession::GetInstance()->GetFadeFrames() > 0) {
        CFiber::Yield();
    }
    CPiiCollectionBox* collection = IGameSession::GetInstance()->GetCollectionBox();
    CLayout* layout = layout_->GetLayout();
    layout->PlayMotion("title_begin", "TITLE", 0.0f, 1.0f);
    layout->PlayMotionNext("title_loop", "TITLE", 0.0f, 1.0f);
    layout->PlayMotion("begin", "NEXT", 0.0f, 1.0f);
    layout->PlayMotionNext("loop", "NEXT", 0.0f, 1.0f);
    bool isNewShown = false;
    bool isStrongestShown = false;
    bool isSpecShown = false;
    std::tr1::weak_ptr<CEffect> effect;
    std::tr1::weak_ptr<CEffect> lastEffect;
    while (true) {
        bool isLast = current_ == static_cast<int>(toys_.size()) - 1;
        bool canRepeat = isLast ? false : true; // Not to leave the screen by mistake
        int action;
        while (true) {
            IUIInput* input = Controllers::GetMenuInput();
            if ((input->GetPressed() | (!canRepeat ? 0 : input->GetRepeated())) & (BUTTON_2 | BUTTON_RIGHT)) {
                action = ACTION_NEXT;
                break;
            }
            if ((input->GetPressed() | input->GetRepeated()) & BUTTON_LEFT) {
                action = ACTION_PREVIOUS;
                break;
            }
            if (input->GetPressed() & BUTTON_1) {
                action = ACTION_LAST;
                break;
            }
            CFiber::Yield();
        }

        int frameCount = 10;
        int previous = current_;
        switch (action) {
        default:
            if (isLast) {
                goto end;
            }
            current_ = previous + 1;
            break;
        case ACTION_LAST:
            if (isLast) {
                goto end;
            }
            current_ = toys_.size() - 1;
            frameCount = std::min(MAX_MOVE_FRAMES, (current_ - previous) * 10);
            break;
        case ACTION_PREVIOUS:
            if (previous <= 0) {
                CFiber::Yield();
                continue;
            }
            current_ = previous - 1;
            break;
        }

        Toy& toy = toys_[current_];
        ToyDataPtr data = toy.data;
        UpdateObjects();
        lastEffect = effect;
        effect.reset();
        if (data->GetBattlePoints() == bestBattlePoints_) {
            PlaySE(SOUND_STRONGEST);
            CEffect::Param param;
            param.info = &gEffectInfos[EFFECT_STRONGEST];
            param.isCustom = false;
            CEffect* newEffect = worlds_[WORLD_REAL]->AddEffect(param, toy.objects[WORLD_REAL].get());
            if (newEffect != NULL) {
                effect = newEffect->shared_from_this();
            }
            layout->PlayMotion("strongest_begin", "STRONGEST", 0.0f, 1.0f);
            layout->PlayMotionNext("strongest_loop", "STRONGEST", 0.0f, 1.0f);
            isStrongestShown = true;
        } else {
            if (data->GetTitle() != 0) {
                PlaySE(SOUND_TOY_WITH_TITLE);
            } else {
                PlaySE(SOUND_TOY);
            }
            if (isStrongestShown) {
                layout->PlayMotion("strongest_end", "STRONGEST", 0.0f, 1.0f);
                isStrongestShown = false;
            }
        }
        VEC3 eye = cameras_[WORLD_REAL]->GetCurrentPosition();
        toy.objects[WORLD_REAL]->LookAt(eye);
        toy.objects[WORLD_MIRROR]->LookAt(eye);
        toySpec_->SetToy(toy.data, toy.player);
        if (!isSpecShown) {
            layout->PlayMotion("begin", "PIISPEC", 0.0f, 1.0f);
            layout->PlayMotionNext("loop", "PIISPEC", 0.0f, 1.0f);
            isSpecShown = true;
        }

        int species = data->GetSpeciesData()->GetSpecies();
        int form = data->GetSpeciesData()->GetForm();
        if (collection->GetState(species) != CPiiCollectionBox::STATE_OWNED) {
            collection->Record(species, form, CPiiCollectionBox::STATE_OWNED, data->HasRareColor());
            layout->PlayMotion("new_begin", "NEW", 0.0f, 1.0f);
            layout->PlayMotionNext("new_loop", "NEW", 0.0f, 1.0f);
            isNewShown = true;
        } else if (isNewShown) {
            layout->PlayMotion("new_end", "NEW", 0.0f, 1.0f);
            isNewShown = false;
        }

        PlaceToys(POSITION_FROM, previous);
        PlaceToys(POSITION_TO, current_);
        for (int frame = 1; frame <= frameCount; frame++) {
            float time = Easing::SlowEnd(static_cast<float>(frame) / static_cast<float>(frameCount));
            for (ToyVector::iterator it = toys_.begin(); it != toys_.end(); ++it) {
                if (it->objects[WORLD_REAL]) {
                    VEC3 position = Lerp(it->positions[POSITION_FROM], it->positions[POSITION_TO], time);
                    it->objects[WORLD_REAL]->SetPosition(position);
                    it->objects[WORLD_MIRROR]->SetPosition(position);
                }
            }
            CFiber::Yield();
        }
        UpdateObjects();
        std::tr1::shared_ptr<CEffect> finished = lastEffect.lock();
        if (finished) {
            finished->Finish(FALSE);
        }
    }

end:
    if (isSpecShown) {
        layout->PlayMotion("end", "PIISPEC", 0.0f, 1.0f);
    }
    if (isNewShown) {
        layout->PlayMotion("new_end", "NEW", 0.0f, 1.0f);
    }
    if (isStrongestShown) {
        layout->PlayMotion("strongest_end", "STRONGEST", 0.0f, 1.0f);
        std::tr1::shared_ptr<CEffect> finished = effect.lock();
        if (finished) {
            finished->Finish(FALSE);
        }
    }
    layout->PlayMotion("end", "NEXT", 0.0f, 1.0f);
    IGameSession::GetInstance()->SetFade(1, -1);
    while (IGameSession::GetInstance()->GetFadeFrames() > 0) {
        CFiber::Yield();
    }
}
#pragma dont_inline reset

inline void CGameResult::Draw() {
    worlds_[WORLD_MIRROR]->Draw();
    picture_.CopyFromEFB(true);
    worlds_[WORLD_REAL]->Draw();
    uiManager_->Draw();
    if (messageWindow_) {
        messageWindow_->Draw();
    }
}

inline void CGameResult::CalcView() {
    worlds_[WORLD_REAL]->CalcView();
    worlds_[WORLD_MIRROR]->CalcView();
    if (messageWindow_) {
        messageWindow_->CalcView();
    }
    pauseMenu_->CalcView();
}

inline void CGameResult::CalcMtx() {
    worlds_[WORLD_REAL]->CalcMtx();
    worlds_[WORLD_MIRROR]->CalcMtx();
    if (messageWindow_) {
        messageWindow_->CalcMtx();
    }
    pauseMenu_->CalcMtx();
}

inline const VEC3& TransformTo(MTX34& mtx, const VEC3& v, VEC3& result) {
    nw4r::math::VEC3Transform(&result, &mtx, &v);
    return result;
}

inline void Subtract(VEC3& result, const VEC3& a, const VEC3& b) {
    nw4r::math::VEC3Sub(&result, &a, &b);
}

// The same view from under the table
inline void CGameResult::MoveMirrorCamera() {
    VEC3 position = cameras_[WORLD_REAL]->GetCurrentPosition();
    position.y = -position.y;
    cameras_[WORLD_MIRROR]->SetPosition(position);
    Camera camera = cameras_[WORLD_REAL]->GetG3dCamera();
    Camera mirror = cameras_[WORLD_MIRROR]->GetG3dCamera();
    MTX34 cameraMtx;
    camera.GetCameraMtx(&cameraMtx);
    MTX34 inverseMtx;
    if (PSMTXInverse(cameraMtx, inverseMtx)) {
        Camera::PostureInfo posture;
        posture.type = Camera::POSTURE_LOOKAT;
        VEC3 up;
        VEC3 worldDown;
        VEC3 down;
        VEC3 eye;
        VEC3 origin;
        VEC3 target;
        VEC3 forward;
        origin.x = 0.0f;
        origin.y = 0.0f;
        origin.z = 0.0f;
        TransformTo(inverseMtx, origin, eye);
        down.x = 0.0f;
        down.y = -1.0f;
        down.z = 0.0f;
        Subtract(up, TransformTo(inverseMtx, down, worldDown), eye);
        posture.up.x = up.x;
        posture.up.z = up.z;
        posture.up.y = -up.y;
        forward.x = 0.0f;
        forward.y = 0.0f;
        forward.z = -1.0f;
        TransformTo(inverseMtx, forward, target);
        posture.target.x = target.x;
        posture.target.z = target.z;
        posture.target.y = -target.y;
        mirror.SetPosture(posture);
        const CameraData& data = camera.ref();
        if (data.flags & CameraData::FLAG_ORTHO) {
            mirror.SetOrtho(data.top, data.bottom, data.left, data.right, data.near, data.far);
        } else if (data.flags & CameraData::FLAG_FRUSTUM) {
            mirror.SetFrustum(data.top, data.bottom, data.left, data.right, data.near, data.far);
        } else {
            mirror.SetPerspective(data.fovY, data.aspect, data.near, data.far);
        }
    }
}

inline void CGameResult::Calc() {
    worlds_[WORLD_REAL]->SetOutlineAlpha(255);
    worlds_[WORLD_MIRROR]->SetOutlineAlpha(255);
    worlds_[WORLD_REAL]->Calc();
    worlds_[WORLD_MIRROR]->Calc();
    MoveMirrorCamera();
    uiManager_->Calc();
    if (messageWindow_) {
        messageWindow_->Calc();
    }
}

} // namespace
