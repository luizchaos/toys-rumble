#include "game/world/BWorldCamera.h"

#include "game/graphics/Screen.h"
#include "game/io/CFileData.h"
#include "game/world/BWorld.h"

BWorldCamera::BWorldCamera(u32 type) : BWorldObj(type | TYPE), index_(-1), nextMotionID_(1) {}

BWorldCamera::~BWorldCamera() {}

nw4r::g3d::Camera BWorldCamera::GetG3dCamera() {
    int index = index_;
    BWorld* world = world_;
    if (index >= 0 && world != NULL) {
        return world->GetScene()->GetCamera(index);
    }
    return nw4r::g3d::Camera(NULL);
}

inline bool BWorldCamera::SetAnimations(const std::tr1::shared_ptr<CFileData>& file) {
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

bool BWorldCamera::LoadAnimations(const char* path, bool background) {
    if (path == NULL) {
        return false;
    }
    std::tr1::shared_ptr<CFileData> file = LoadResourceFile(path, 0, background);
    return SetAnimations(file);
}

std::tr1::shared_ptr<CFileData> LoadResourceFile(const char* path, u32 flags, int background) {
    return CreateFileData(path, flags | FILE_FLAG_OPTIONAL, background);
}

BWorldCamera::MotionPtr BWorldCamera::GetMotion() {
    if (!motions_.empty()) {
        return motions_.front();
    }
    return MotionPtr();
}

BWorldCamera::MotionPtr BWorldCamera::FindMotion(u32 id) {
    if (!motions_.empty()) {
        for (MotionList::iterator it = motions_.begin(); it != motions_.end(); ++it) {
            if ((*it)->id_ == id) {
                return *it;
            }
        }
    }
    return MotionPtr();
}

BWorldCamera::MotionPtr BWorldCamera::PlayMotion(MotionPtr& motion) {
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

BWorldCamera::MotionPtr BWorldCamera::PlayMotion(const char* name, float frame, float speed) {
    if (name == NULL) {
        return MotionPtr();
    }
    MotionPtr motion = CreateMotion(name, frame, speed);
    return PlayMotion(motion);
}

BWorldCamera::MotionPtr BWorldCamera::RequestMotion(MotionPtr& motion) {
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

BWorldCamera::MotionPtr BWorldCamera::RequestMotion(const char* name, float frame, float speed) {
    if (name == NULL) {
        return MotionPtr();
    }
    MotionPtr motion = CreateMotion(name, frame, speed);
    return RequestMotion(motion);
}

BWorldCamera::MotionPtr BWorldCamera::RequestNextMotion(MotionPtr& motion) {
    if (!motion) {
        return MotionPtr();
    }
    if (motions_.empty()) {
        return PlayMotion(motion);
    }
    motions_.push_back(motion);
    return motion;
}

BWorldCamera::MotionPtr BWorldCamera::RequestNextMotion(const char* name, float frame, float speed) {
    if (name == NULL) {
        return MotionPtr();
    }
    MotionPtr motion = CreateMotion(name, frame, speed);
    return RequestNextMotion(motion);
}

void BWorldCamera::StopMotion() {
    for (MotionList::iterator it = motions_.begin(); it != motions_.end(); ++it) {
        it->get()->SetState(CMotionProgram::FLAG_STOPPED);
    }
    motions_.clear();
}

void BWorldCamera::PauseMotion(bool isPaused) {
    if (!motions_.empty()) {
        motions_.front().get()->SetPaused(isPaused);
    }
}

int BWorldCamera::GetMotionLength(const char* name) {
    if (!file_ || !file_->IsLoaded()) {
        return 0;
    }
    nw4r::g3d::ResAnmScn animation = nw4r::g3d::ResFile(file_->GetData()).GetResAnmScn(name);
    if (!animation.IsValid() || !animation.HasResAnmCamera()) {
        return 0;
    }
    return animation.GetNumFrame();
}

void BWorldCamera::Advance(float frameCount) {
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

BWorldCamera::MotionPtr BWorldCamera::CreateMotion(MotionPtr& motion, float frame, float speed) {
    if (!motion->animation_.IsValid() || !motion->animation_.HasResAnmCamera()) {
        return MotionPtr();
    }
    nw4r::g3d::ResAnmCamera camera = motion->animation_.GetResAnmCamera(0);
    if (!camera.IsValid()) {
        return MotionPtr();
    }
    motion->id_ = nextMotionID_;
    motion->startFrame_ = frame;
    motion->speed_ = speed;
    motion->unk10 = 0;
    motion->frame_ = &frame_;
    motion->length_ = motion->animation_.GetNumFrame();
    motion->SetState(CMotionProgram::FLAG_WAITING);
    motion->camera_ = camera;
    if (++nextMotionID_ == 0) {
        ++nextMotionID_;
    }
    return motion;
}

BWorldCamera::MotionPtr BWorldCamera::CreateMotion(const char* name, float frame, float speed) {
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

void BWorldCamera::Apply() {
    nw4r::g3d::Camera camera = GetG3dCamera();
    MotionPtr& motion = motions_.front();
    nw4r::g3d::CameraAnmResult result;
    motion->camera_.GetAnmResult(&result, frame_);
    if (!(result.flags & nw4r::g3d::CameraAnmResult::FLAG_ANM_EXISTS)) {
        return;
    }
    float aspect = camera.GetAspect();
    switch (result.projection) {
    case GX_PERSPECTIVE:
        camera.SetPerspective(result.fovY, aspect, result.near, result.far);
        break;
    case GX_ORTHOGRAPHIC: {
        float height = result.height;
        float top = height;
        top *= 0.5f;
        float right = top * aspect;
        camera.SetOrtho(top, -top, -right, right, result.near, result.far);
        break;
    }
    }

    nw4r::g3d::Camera::PostureInfo posture;
    switch (result.flags & nw4r::g3d::CameraAnmResult::FLAG_CAMERA_TYPE_MASK) {
    case nw4r::g3d::ResAnmCameraDataTypedef::CAMERATYPE_ROTATE:
        posture.type = nw4r::g3d::Camera::POSTURE_ROTATE;
        posture.rotation = result.rotate.rotation;
        break;
    case nw4r::g3d::ResAnmCameraDataTypedef::CAMERATYPE_AIM:
        if (motion->flags_ & CMotionProgram::FLAG_IGNORES_AIM) {
            // Moves around the target that the camera already has
            camera.GetPosture(&posture);
            result.position += posture.target;
        } else {
            posture.target = result.aim.target;
        }
        posture.type = nw4r::g3d::Camera::POSTURE_AIM;
        posture.twist = result.aim.twist;
        break;
    }
    SetPosition(result.position);
    camera.SetPosture(posture);
}

void BWorldCamera::SetPosition(const nw4r::math::VEC3& position) {
    position_ = position;
    nw4r::g3d::Camera camera = GetG3dCamera();
    if (camera.IsValid()) {
        camera.SetPosition(position_);
    }
}

void BWorldCamera::Calc() {
    Advance(1.0f);
    if (!motions_.empty()) {
        Apply();
    }
}

void BWorldCamera::OnEnterWorld() {}

void BWorldCamera::OnLeaveWorld(BWorld* world) {}

void BWorldCamera::OnIndexChange(int previousIndex) {
    if (index_ < 0) {
        return;
    }
    nw4r::g3d::Camera camera = GetG3dCamera();
    camera.SetPosition(position_);
    nw4r::g3d::Camera::PostureInfo posture;
    posture.type = nw4r::g3d::Camera::POSTURE_ROTATE;
    posture.rotation = nw4r::math::VEC3(-45.0f, 0.0f, 0.0f);
    camera.SetPosture(posture);
    camera.SetPerspective(20.256166f, Screen::GetAspectRatio(), 0.01f, 1000.0f);
}
