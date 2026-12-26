#include "game/world/BWorldLightSet.h"

#include "game/core/Memory.h"
#include "game/graphics/ScnMdlSimpleData.h"
#include "game/io/CFileData.h"
#include "game/world/BWorld.h"
#include "game/world/CShadowCamera.h"

BWorldLightSet::BWorldLightSet(u32 type) : BWorldObj(type | TYPE), nextMotionID_(1) {}

BWorldLightSet::~BWorldLightSet() {}

bool BWorldLightSet::LoadAnimations(const char* path, bool background) {
    if (path == NULL) {
        return false;
    }
    std::tr1::shared_ptr<CFileData> file = LoadResourceFile(path, 0, background);
    return SetAnimations(file);
}

bool BWorldLightSet::SetAnimations(const std::tr1::shared_ptr<CFileData>& file) {
    if (!file || !file->IsLoaded()) {
        return false;
    }
    if (file.get() == file_.get()) {
        return true;
    }
    nw4r::g3d::ResFile resource(file->GetData());
    if (!resource.Bind() || !resource.HasResAnmScn()) {
        return false;
    }
    StopMotion();
    file_ = file;
    return true;
}

BWorldLightSet::MotionPtr BWorldLightSet::GetMotion() {
    if (!motions_.empty()) {
        return motions_.front();
    }
    return MotionPtr();
}

BWorldLightSet::MotionPtr BWorldLightSet::FindMotion(u32 id) {
    if (!motions_.empty()) {
        for (MotionList::iterator it = motions_.begin(); it != motions_.end(); ++it) {
            if ((*it)->id_ == id) {
                return *it;
            }
        }
    }
    return MotionPtr();
}

BWorldLightSet::MotionPtr BWorldLightSet::PlayMotion(MotionPtr& motion) {
    if (!motion) {
        return MotionPtr();
    }
    for (MotionList::iterator it = motions_.begin(); it != motions_.end(); ++it) {
        (*it)->SetState(CMotionProgram::FLAG_STOPPED);
    }
    motions_.clear();
    motions_.push_back(motion);
    motion->SetState(CMotionProgram::FLAG_PLAYING);
    float frame = frame_;
    if (motion->startFrame_ < 0.0f) {
        // Uses the time that the previous motion left after its end
        frame_ = 0.0f;
        Advance(frame);
        return !motions_.empty() ? motion : MotionPtr();
    }
    frame_ = motion->startFrame_;
    return motion;
}

BWorldLightSet::MotionPtr BWorldLightSet::PlayMotion(const char* name, float frame, float speed) {
    if (name == NULL) {
        return MotionPtr();
    }
    MotionPtr motion = CreateMotion(name, frame, speed);
    return PlayMotion(motion);
}

BWorldLightSet::MotionPtr BWorldLightSet::RequestMotion(MotionPtr& motion) {
    if (!motion) {
        return MotionPtr();
    }
    if (motions_.empty()) {
        return PlayMotion(motion);
    }
    if (motions_.size() >= 2) {
        // Only the current one stays
        MotionList current;
        current.push_back(motions_.front());
        motions_.pop_front();
        for (MotionList::iterator it = motions_.begin(); it != motions_.end(); ++it) {
            (*it)->SetState(CMotionProgram::FLAG_STOPPED);
        }
        motions_.clear();
        motions_.swap(current);
    }
    motions_.push_back(motion);
    return motion;
}

BWorldLightSet::MotionPtr BWorldLightSet::RequestMotion(const char* name, float frame, float speed) {
    if (name == NULL) {
        return MotionPtr();
    }
    MotionPtr motion = CreateMotion(name, frame, speed);
    return RequestMotion(motion);
}

BWorldLightSet::MotionPtr BWorldLightSet::RequestNextMotion(MotionPtr& motion) {
    if (!motion) {
        return MotionPtr();
    }
    if (motions_.empty()) {
        return PlayMotion(motion);
    }
    motions_.push_back(motion);
    return motion;
}

BWorldLightSet::MotionPtr BWorldLightSet::RequestNextMotion(const char* name, float frame, float speed) {
    if (name == NULL) {
        return MotionPtr();
    }
    MotionPtr motion = CreateMotion(name, frame, speed);
    return RequestNextMotion(motion);
}

void BWorldLightSet::StopMotion() {
    for (MotionList::iterator it = motions_.begin(); it != motions_.end(); ++it) {
        it->get()->SetState(CMotionProgram::FLAG_STOPPED);
    }
    motions_.clear();
}

void BWorldLightSet::PauseMotion(bool isPaused) {
    if (!motions_.empty()) {
        motions_.front().get()->SetPaused(isPaused);
    }
}

int BWorldLightSet::GetMotionLength(const char* name) {
    if (!file_ || !file_->IsLoaded()) {
        return 0;
    }
    nw4r::g3d::ResAnmScn animation = nw4r::g3d::ResFile(file_->GetData()).GetResAnmScn(name);
    if (!animation.IsValid() || !animation.HasResLightSet()) {
        return 0;
    }
    return animation.GetNumFrame();
}

void BWorldLightSet::Advance(float frameCount) {
    if (motions_.empty()) {
        frame_ += frameCount;
        return;
    }
    for (;;) {
        MotionPtr& motion = motions_.front();
        if (motion->flags_ & CMotionProgram::FLAG_PAUSED) {
            break;
        }
        float length = motion->length_;
        frame_ += frameCount * motion->speed_;
        if (frame_ < length) {
            break;
        }
        float lastFrame = frame_;
        frame_ -= length;
        if (motions_.size() >= 2) {
            frameCount = frame_ / motion->speed_;
            motion->SetState(CMotionProgram::FLAG_STOPPED);
            motions_.pop_front();
            float firstFrame = 0.0f;
            float startFrame = motions_.front()->startFrame_;
            frame_ = startFrame < firstFrame ? firstFrame : startFrame;
            motions_.front()->SetState(CMotionProgram::FLAG_PLAYING);
            continue;
        }
        if (motion->animation_.GetAnmPolicy() == nw4r::g3d::ANM_POLICY_LOOP) {
            motion->SetState(CMotionProgram::FLAG_LOOPED);
            frameCount = 0.0f;
            motion->flags_ += CMotionProgram::LOOP_COUNT_UNIT;
            continue;
        }
        // Shows the last frame, and keeps the time that is left for the next motion
        frameCount = frame_;
        frame_ = lastFrame;
        Apply(motion);
        frame_ = frameCount;
        frame_ /= motion->speed_;
        motion->SetState(CMotionProgram::FLAG_STOPPED);
        motions_.pop_front();
        break;
    }
}

BWorldLightSet::MotionPtr BWorldLightSet::CreateMotion(MotionPtr& motion, float frame, float speed) {
    if (!motion->animation_.IsValid() || !motion->animation_.Bind() || !motion->animation_.HasResLightSet()) {
        return MotionPtr();
    }
    motion->id_ = nextMotionID_;
    motion->startFrame_ = frame;
    motion->speed_ = speed;
    motion->unk10 = 0;
    motion->frame_ = &frame_;
    motion->length_ = motion->animation_.GetNumFrame();
    motion->SetState(CMotionProgram::FLAG_WAITING);
    motion->player_.reset(nw4r::g3d::AnmScnRes::Construct(GetGameAllocator(), NULL, motion->animation_, true),
                          DestroyG3dObj);
    if (++nextMotionID_ == 0) {
        ++nextMotionID_;
    }
    return motion;
}

BWorldLightSet::MotionPtr BWorldLightSet::CreateMotion(const char* name, float frame, float speed) {
    if (name == NULL) {
        return MotionPtr();
    }
    nw4r::g3d::ResFile resource(file_->GetData());
    MotionPtr motion(new CMotionProgram);
    motion->flags_ = 0;
    motion->flags_ |= CMotionProgram::FLAG_CREATED;
    motion->animation_ = resource.GetResAnmScn(name);
    motion->name_ = name;
    return CreateMotion(motion, frame, speed);
}

void BWorldLightSet::Calc() {
    Advance(1.0f);
    if (!motions_.empty()) {
        Apply(motions_.front());
    }
}

void BWorldLightSet::Apply(MotionPtr& motion) {
    motion->player_->SetFrame(frame_);
    if (motion->player_->GetLightSetMaxRefNumber() != 0) {
        BWorld* world = world_;
        motion->player_->GetLightSetting(&world->GetScene()->GetLightSetting());
        CShadowCamera* shadow = world->GetShadowCamera();
        if (shadow != NULL && shadow->FollowsLight()) {
            shadow->ChooseLight();
        }
    }
}

void BWorldLightSet::OnEnterWorld() {}

void BWorldLightSet::OnLeaveWorld(BWorld* world) {}
