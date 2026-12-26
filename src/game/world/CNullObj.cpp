#include "game/world/CNullObj.h"

#include "game/io/CFileData.h"
#include "game/world/BModelObj.h"

CNullObj::CNullObj(u32 type) : BWorldObj(type | TYPE), nextMotionID_(1) {}

CNullObj::~CNullObj() {}

void CNullObj::SetTarget(const std::tr1::shared_ptr<BWorldObj>& target) {
    target_ = target;
}

inline bool CNullObj::SetAnimations(const std::tr1::shared_ptr<CFileData>& file) {
    if (!file || !file->IsLoaded()) {
        return false;
    }
    if (file.get() == file_.get()) {
        return true;
    }
    nw4r::g3d::ResFile resource(file->GetData());
    if (!resource.Bind() || !resource.HasResAnmChr()) {
        return false;
    }
    file_ = file;
    return true;
}

bool CNullObj::LoadAnimations(const char* path, bool background) {
    if (path == NULL) {
        return false;
    }
    std::tr1::shared_ptr<CFileData> file = LoadResourceFile(path, 0, background);
    return SetAnimations(file);
}

CNullObj::MotionPtr CNullObj::GetMotion() {
    if (!motions_.empty()) {
        return motions_.front();
    }
    return MotionPtr();
}

CNullObj::MotionPtr CNullObj::FindMotion(u32 id) {
    if (!motions_.empty()) {
        for (MotionList::iterator it = motions_.begin(); it != motions_.end(); ++it) {
            if ((*it)->id_ == id) {
                return *it;
            }
        }
    }
    return MotionPtr();
}

CNullObj::MotionPtr CNullObj::PlayMotion(MotionPtr& motion) {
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

CNullObj::MotionPtr CNullObj::PlayMotion(const char* name, float frame, float speed) {
    if (name == NULL) {
        return MotionPtr();
    }
    MotionPtr motion = CreateMotion(name, frame, speed);
    return PlayMotion(motion);
}

CNullObj::MotionPtr CNullObj::RequestMotion(MotionPtr& motion) {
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

CNullObj::MotionPtr CNullObj::RequestMotion(const char* name, float frame, float speed) {
    if (name == NULL) {
        return MotionPtr();
    }
    MotionPtr motion = CreateMotion(name, frame, speed);
    return RequestMotion(motion);
}

CNullObj::MotionPtr CNullObj::RequestNextMotion(MotionPtr& motion) {
    if (!motion) {
        return MotionPtr();
    }
    if (motions_.empty()) {
        return PlayMotion(motion);
    }
    motions_.push_back(motion);
    return motion;
}

CNullObj::MotionPtr CNullObj::RequestNextMotion(const char* name, float frame, float speed) {
    if (name == NULL) {
        return MotionPtr();
    }
    MotionPtr motion = CreateMotion(name, frame, speed);
    return RequestNextMotion(motion);
}

void CNullObj::StopMotion() {
    for (MotionList::iterator it = motions_.begin(); it != motions_.end(); ++it) {
        it->get()->SetState(CMotionProgram::FLAG_STOPPED);
    }
    motions_.clear();
}

void CNullObj::PauseMotion(bool isPaused) {
    if (!motions_.empty()) {
        motions_.front().get()->SetPaused(isPaused);
    }
}

int CNullObj::GetMotionLength(const char* name) {
    if (!file_ || !file_->IsLoaded()) {
        return 0;
    }
    nw4r::g3d::ResAnmChr animation = nw4r::g3d::ResFile(file_->GetData()).GetResAnmChr(name);
    if (!animation.IsValid()) {
        return 0;
    }
    return animation.GetNumFrame();
}

void CNullObj::Advance(float frameCount) {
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
        Apply();
        frame_ = frameCount;
        frame_ /= motion->speed_;
        motion->SetState(CMotionProgram::FLAG_STOPPED);
        motions_.pop_front();
        break;
    }
}

CNullObj::MotionPtr CNullObj::CreateMotion(MotionPtr& motion, float frame, float speed) {
    if (!motion->animation_.IsValid()) {
        return MotionPtr();
    }
    motion->id_ = nextMotionID_;
    motion->startFrame_ = frame;
    motion->speed_ = speed;
    motion->unk10 = 0;
    motion->frame_ = &frame_;
    motion->length_ = motion->animation_.GetNumFrame();
    motion->SetState(CMotionProgram::FLAG_WAITING);
    if (++nextMotionID_ == 0) {
        ++nextMotionID_;
    }
    return motion;
}

CNullObj::MotionPtr CNullObj::CreateMotion(const char* name, float frame, float speed) {
    if (name == NULL) {
        return MotionPtr();
    }
    nw4r::g3d::ResFile resource(file_->GetData());
    MotionPtr motion(new CMotionProgram);
    motion->flags_ = 0;
    motion->flags_ |= CMotionProgram::FLAG_CREATED;
    motion->animation_ = resource.GetResAnmChr(name);
    motion->name_ = name;
    return CreateMotion(motion, frame, speed);
}

static inline nw4r::math::MTX34 MakeTranslation(const nw4r::math::VEC3& translation) {
    return nw4r::math::MTX34(1.0f, 0.0f, 0.0f, translation.x, 0.0f, 1.0f, 0.0f, translation.y, 0.0f, 0.0f, 1.0f,
                             translation.z);
}

static inline nw4r::math::MTX34 MakeScale(const nw4r::math::VEC3& scale) {
    return nw4r::math::MTX34(scale.x, 0.0f, 0.0f, 0.0f, 0.0f, scale.y, 0.0f, 0.0f, 0.0f, 0.0f, scale.z, 0.0f);
}

static inline nw4r::math::MTX34 MakeRotation(float angle) {
    float sin;
    float cos;
    nw4r::math::SinCosDeg(&sin, &cos, angle);
    return nw4r::math::MTX34(cos, 0.0f, sin, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, -sin, 0.0f, cos, 0.0f);
}

static inline nw4r::math::MTX34 Multiply(const nw4r::math::MTX34& a, const nw4r::math::MTX34& b) {
    nw4r::math::MTX34 result;
    nw4r::math::MTX34Mult(&result, &a, &b);
    return result;
}

#pragma push
#pragma auto_inline off
void CNullObj::Apply() {
    nw4r::g3d::ChrAnmResult result;
    motions_.front()->animation_.GetAnmResult(&result, 0, frame_);
    if (result.flags & nw4r::g3d::ChrAnmResult::FLAG_ANM_EXISTS) {
        nw4r::math::MTX34 mtx;
        result.GetMtx(&mtx);
        mtx = Multiply(Multiply(Multiply(MakeTranslation(position_), MakeScale(scale_)), MakeRotation(rotation_)), mtx);
        std::tr1::shared_ptr<BWorldObj> target = target_.lock();
        if (target) {
            std::tr1::shared_ptr<BModelObj> model = DynamicCast<BModelObj>(target);
            if (model) {
                model->SetBaseMtx(mtx);
            }
        }
    }
}
#pragma pop

void CNullObj::Calc() {
    Advance(1.0f);
    if (!motions_.empty()) {
        Apply();
    }
}
