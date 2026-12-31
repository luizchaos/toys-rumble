#include "game/toys/CWaza.h"

#include "game/graphics/EffectInfo.h"
#include "game/script/CPpuEngine.h"
#include "game/session/AttackData.h"
#include "game/session/IGameSession.h"
#include "game/world/BModelObj.h"

CWaza::CWaza(u32 type) : BWorldObj(type | TYPE), attack_(0) {}

CWaza::~CWaza() {}

void CWaza::ClearThrowCounts() {
    std::map<u32, u32> empty;
    throwCounts_.swap(empty);
}

u32 CWaza::GetThrowCount(u32 id) {
    std::map<u32, u32>::iterator it = throwCounts_.find(id);
    if (it == throwCounts_.end()) {
        return 0;
    }
    return it->second;
}

void CWaza::AddThrow(u32 id) {
    std::map<u32, u32>::iterator it = throwCounts_.find(id);
    if (it == throwCounts_.end()) {
        throwCounts_[id] = 1;
    } else {
        ++it->second;
    }
}

bool CWaza::GetStartPosition(nw4r::math::VEC3& position) {
    BWorldObj* parent = GetParent();
    if (parent == NULL) {
        position = BWorldObj::position_;
        return false;
    }
    position = parent->GetCurrentPosition();
    IGameSession* session = GetGameSession();
    if (session == NULL) {
        return false;
    }
    int effect = session->GetAttackData()->Get(attack_, AttackColumn::COLUMN_EFFECT)->ToInt();
    if (!(0 <= effect && effect < EFFECT_COUNT)) {
        return false;
    }
    const EffectInfo& info = gEffectInfos[effect];
    if (info.nodeName == NULL) {
        return false;
    }
    BModelObj* object = DynamicCast<BModelObj>(parent);
    if (object == NULL) {
        return false;
    }
    if (!object->GetModel()) {
        return false;
    }
    nw4r::g3d::ScnMdlSimple* model = object->GetModel()->GetSceneObject();
    if (model == NULL) {
        return false;
    }
    nw4r::g3d::ResNode node = model->GetResMdl().GetResNode(info.nodeName);
    if (!node.IsValid()) {
        return false;
    }
    nw4r::math::MTX34 mtx;
    model->GetScnMtxPos(&mtx, nw4r::g3d::ScnObj::MTX_WORLD, node.GetID());
    position = nw4r::math::VEC3(mtx.m[0][3], mtx.m[1][3], mtx.m[2][3]);
    return true;
}

void CWaza::Init(int attack, std::tr1::shared_ptr<BWorldObj> toy, u32 flags) {
    attack_ = attack;
    SetParent(toy);
    if (toy) {
        SetRotation(toy->GetRotation());
        nw4r::math::VEC3 position;
        GetStartPosition(position);
        SetPosition(position);
    }
}

bool CWaza::LoadScript(int mode, const std::tr1::shared_ptr<CPpuEnv>& environment) {
    engine_.reset(new CPpuEngine);
    return engine_->Load(this, "CWaza.pkc", mode, environment);
}

void CWaza::Calc() {
    if (engine_) {
        engine_->Calc();
    }
    BSoundSource::SetPosition(BWorldObj::position_);
}

void CWaza::OnLeaveWorld(BWorld* world) {
    if (engine_) {
        engine_->Reset();
    }
}

CPpuEngine* CWaza::GetEngine() const {
    return engine_.get();
}
