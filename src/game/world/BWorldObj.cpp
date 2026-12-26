#include "game/world/BWorldObj.h"

BWorldObj::BWorldObj(u32 type)
    : flags_(FLAG_STOPS_WITH_HITS), type_(type | TYPE_ANY), world_(NULL), id_(0), rotation_(0.0f),
      position_(0.0f, 0.0f, 0.0f), scale_(1.0f, 1.0f, 1.0f) {}

BWorldObj::~BWorldObj() {}

void BWorldObj::SetParent(std::tr1::shared_ptr<BWorldObj> parent) {
    parent_ = parent;
}

BWorldObj* BWorldObj::GetParent() {
    return LockInWorld(parent_).get();
}

std::tr1::shared_ptr<BWorldObj> LockInWorld(std::tr1::weak_ptr<BWorldObj> object) {
    std::tr1::shared_ptr<BWorldObj> owner = object.lock();
    return owner && owner->IsInWorld() ? owner : std::tr1::shared_ptr<BWorldObj>();
}

NPpu::CValue BWorldObj::GetRegister(u32 index) {
    return register_.Get(index);
}

void BWorldObj::SetRegister(u32 index, const NPpu::CValue& value) {
    register_.Set(index, value);
}

void BWorldObj::SwapRegister(CPpuRegister* other) {
    register_.Swap(other);
}

void BWorldObj::Pause() {
    u32 flags = flags_;
    if (flags & (FLAG_NEVER_PAUSES | FLAG_PAUSED)) {
        return;
    }
    if (flags & FLAG_VISIBLE) {
        flags_ = flags | FLAG_PAUSED | FLAG_VISIBLE_BEFORE_PAUSE;
    } else {
        flags_ = flags | FLAG_PAUSED;
    }
    SetVisible(false);
}

void BWorldObj::Resume() {
    if (flags_ & FLAG_PAUSED) {
        SetVisible((flags_ & FLAG_VISIBLE_BEFORE_PAUSE) != 0);
        flags_ &= ~(FLAG_PAUSED | FLAG_VISIBLE_BEFORE_PAUSE);
    }
}
