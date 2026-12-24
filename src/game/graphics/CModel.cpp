#include "game/graphics/CModel.h"

#include "game/core/CFiber.h"
#include "game/core/MainLoop.h"
#include "game/core/Memory.h"
#include "math.h"

using nw4r::g3d::AnmObj;
using nw4r::g3d::AnmObjChrOverride;
using nw4r::g3d::AnmObjChrRes;
using nw4r::g3d::AnmObjChrRootScale;
using nw4r::g3d::AnmObjVisRes;
using nw4r::g3d::ChrAnmResult;
using nw4r::g3d::FrameCtrl;
using nw4r::g3d::ResAnmChr;
using nw4r::g3d::ResAnmVis;
using nw4r::g3d::ResFile;
using nw4r::g3d::ResMdl;
using nw4r::g3d::ResNode;
using nw4r::g3d::ScnMdlSimple;
using nw4r::g3d::ScnObj;
using nw4r::math::MTX34;
using nw4r::math::VEC3;

void CModel::CMotionProgram::Wait() {
    while (!IsOver()) {
        CFiber::Yield();
    }
}

u32 CModel::CMotionProgram::TestFlags(u32 flags) const {
    return flags_ & flags;
}

void SetMotionNotify(const CModel::MotionPtr& motion, bool notify, CModel* model) {
    motion->SetFlags(CModel::CMotionProgram::FLAG_NOTIFY, notify);
    if (notify && model != NULL && motion->IsPlaying() && model->callback_) {
        model->callback_(model, motion);
    }
}

CModel::BPartialAnm::BPartialAnm() : frame_(0.0f) {}

CModel::BPartialAnm::~BPartialAnm() {
    Stop();
}

bool CModel::BPartialAnm::IsLastMotionOver() {
    return motions_.size() == 1 && motions_.front()->TestFlags(CMotionProgram::FLAG_FINISHED);
}

bool CModel::BPartialAnm::CreateAnimObj(ResMdl model) {
    if (motions_.empty()) {
        animation_.reset();
        return false;
    }

    MotionPtr& motion = motions_.front();
    bool isMissing = false;
    if (!animation_) {
        isMissing = true;
    } else if (motion->animation_.ptr() != animation_->GetResAnm().ptr()) {
        isMissing = true;
    }
    if (isMissing && motion->TestFlags(CMotionProgram::FLAG_UNUSABLE)) {
        return false;
    }
    if (!isMissing) {
        return false;
    }

    animation_.reset(AnmObjChrRes::Construct(GetGameAllocator(), NULL, motion->animation_, model, false),
                     DestroyG3dObj);
    animation_->SetFrame(motion->GetFrame());
    motion->SetFlags(CMotionProgram::FLAG_UNUSABLE, !animation_->Bind(model));
    if (motion->TestFlags(CMotionProgram::FLAG_UNUSABLE)) {
        animation_.reset();
        return false;
    }
    return true;
}

CModel::CModel() : nextMotionId_(1), rootChanged_(true), aimAtOnce_(false) {}

CModel::~CModel() {
    Unload();
}

ResFile CModel::GetResFile() const {
    return GetResMdl().GetParent();
}

void CModel::AddResourceFile(std::tr1::shared_ptr<CFileData> file) {
    ScnMdlSimpleData::FileVector& files = data_.GetFiles();
    for (ScnMdlSimpleData::FileVector::iterator other = files.begin(); other != files.end(); ++other) {
        if (*other == file) {
            return;
        }
    }
    files.push_back(file);
}

inline void ScnMdlSimpleData::Release() {
    model_.reset();
    FileVector empty;
    files_.swap(empty);
}

inline void ScnMdlSimpleData::Unload() {
    Release();
}

inline void CModel::Unload() {
    otherAnimations_.clear();
    partials_.reset();
    main_.Stop();
    data_.Unload();
}

bool CModel::Load(const LoadParams& params, bool background) {
    Unload();

    ScnMdlSimpleData::LoadParams dataParams = {
        params.paths, false, params.hasExactOptions, params.bufferOptions, params.viewCount, params.modelName,
    };
    if (!data_.Load(dataParams, NULL, background)) {
        return false;
    }

    data_.GetModel()->SetCallback(this);
    data_.GetModel()->EnableScnObjCallbackTiming(ScnObj::CALLBACK_TIMING_A);
    data_.GetModel()->EnableScnObjCallbackExecOp(ScnObj::EXECOP_CALC_WORLD);
    main_.frame_ = 0.0f;
    LoadBounds(&bounds_, GetResFile().GetResMdl(0));
    return true;
}

bool CModel::SetAimNode(const char* name) {
    motionAims_ = false;
    hasTarget_ = false;
    ResNode node = GetResMdl().GetResNode(name);
    if (!aim_.Init(data_.GetModel(), node)) {
        return false;
    }

    data_.GetModel()->EnableScnObjCallbackExecOp(ScnObj::EXECOP_CALC_VIEW);
    data_.GetModel()->SetScnMdlCallback(this);
    data_.GetModel()->SetScnMdlCallbackNodeID(node.GetID());
    data_.GetModel()->EnableScnMdlCallbackTiming(ScnObj::CALLBACK_TIMING_A);
    return true;
}

void CModel::StopAim() {
    aim_.SetEnabled(false);
}

void CModel::SetAimTarget(const VEC3& target, bool atOnce) {
    target_ = target;
    hasTarget_ = true;
    aim_.SetEnabled(true);
    if (atOnce) {
        aimAtOnce_ = true;
    }
}

// How to find each type of animation, and the object that plays it. `Find` takes the animation from the first file that
// has it, by its name or index. With one common function for the loop, the compiler writes other code.
namespace {

struct ChrTraits {
    typedef ResAnmChr Resource;

    template <typename Key> static Resource Find(const ScnMdlSimpleData::FileVector& files, Key key) {
        Resource animation(NULL);
        for (ScnMdlSimpleData::FileVector::const_iterator it = files.begin(); it != files.end(); ++it) {
            ResFile file((*it)->GetData());
            animation = file.GetResAnmChr(key);
            if (animation.IsValid()) {
                break;
            }
        }
        return animation;
    }
};

struct VisTraits {
    typedef ResAnmVis Resource;

    template <typename Key> static Resource Find(const ScnMdlSimpleData::FileVector& files, Key key) {
        Resource animation(NULL);
        for (ScnMdlSimpleData::FileVector::const_iterator it = files.begin(); it != files.end(); ++it) {
            ResFile file((*it)->GetData());
            animation = file.GetResAnmVis(key);
            if (animation.IsValid()) {
                break;
            }
        }
        return animation;
    }
};

struct ClrTraits {
    typedef nw4r::g3d::ResAnmClr Resource;
    typedef nw4r::g3d::AnmObjMatClrRes Object;

    template <typename Key> static Resource Find(const ScnMdlSimpleData::FileVector& files, Key key) {
        Resource animation(NULL);
        for (ScnMdlSimpleData::FileVector::const_iterator it = files.begin(); it != files.end(); ++it) {
            ResFile file((*it)->GetData());
            animation = file.GetResAnmClr(key);
            if (animation.IsValid()) {
                break;
            }
        }
        return animation;
    }
};

struct TexPatTraits {
    typedef nw4r::g3d::ResAnmTexPat Resource;
    typedef nw4r::g3d::AnmObjTexPatRes Object;

    template <typename Key> static Resource Find(const ScnMdlSimpleData::FileVector& files, Key key) {
        Resource animation(NULL);
        for (ScnMdlSimpleData::FileVector::const_iterator it = files.begin(); it != files.end(); ++it) {
            ResFile file((*it)->GetData());
            animation = file.GetResAnmTexPat(key);
            if (animation.IsValid()) {
                break;
            }
        }
        return animation;
    }
};

struct TexSrtTraits {
    typedef nw4r::g3d::ResAnmTexSrt Resource;
    typedef nw4r::g3d::AnmObjTexSrtRes Object;

    template <typename Key> static Resource Find(const ScnMdlSimpleData::FileVector& files, Key key) {
        Resource animation(NULL);
        for (ScnMdlSimpleData::FileVector::const_iterator it = files.begin(); it != files.end(); ++it) {
            ResFile file((*it)->GetData());
            animation = file.GetResAnmTexSrt(key);
            if (animation.IsValid()) {
                break;
            }
        }
        return animation;
    }
};

struct ShpTraits {
    typedef nw4r::g3d::ResAnmShp Resource;
    typedef nw4r::g3d::AnmObjShpRes Object;

    template <typename Key> static Resource Find(const ScnMdlSimpleData::FileVector& files, Key key) {
        Resource animation(NULL);
        for (ScnMdlSimpleData::FileVector::const_iterator it = files.begin(); it != files.end(); ++it) {
            ResFile file((*it)->GetData());
            animation = file.GetResAnmShp(key);
            if (animation.IsValid()) {
                break;
            }
        }
        return animation;
    }
};

} // namespace

int CModel::GetMotionLength(const char* name) const {
    ResAnmChr animation = ChrTraits::Find(data_.GetFiles(), name);
    return animation.IsValid() ? animation.GetNumFrame() : 0;
}

void CModel::SetRootScale(const std::tr1::shared_ptr<AnmObjChrRootScale>& rootScale) {
    if (rootScale.get() != rootScale_.get()) {
        if (partials_) {
            if (partials_->animation_) {
                partials_->animation_->DetachFromParent();
            }
        } else if (main_.animation_) {
            main_.animation_->DetachFromParent();
        }
        rootScale_ = rootScale;
        rootChanged_ = true;
    }
}

CModel::MotionPtr CModel::GetCurrentMotion() {
    if (!main_.motions_.empty()) {
        return main_.motions_.front();
    }
    return MotionPtr();
}

CModel::MotionPtr CModel::GetCurrentMotion(u32 node) {
    if (partials_) {
        PartialAnmMap::iterator part = partials_->parts_.find(node);
        if (part != partials_->parts_.end() && !part->second->motions_.empty()) {
            return part->second->motions_.front();
        }
    }
    return MotionPtr();
}

int CModel::GetMotionCount() const {
    int count = main_.motions_.size();
    if (partials_) {
        for (PartialAnmMap::iterator part = partials_->parts_.begin(); part != partials_->parts_.end(); ++part) {
            count += part->second->motions_.size();
        }
    }
    return count;
}

CModel::MotionPtr CModel::FindMotion(u32 id) {
    if (!main_.motions_.empty()) {
        for (MotionList::iterator motion = main_.motions_.begin(); motion != main_.motions_.end(); ++motion) {
            if ((*motion)->id_ == id) {
                return *motion;
            }
        }
    }

    if (partials_) {
        for (PartialAnmMap::iterator part = partials_->parts_.begin(); part != partials_->parts_.end(); ++part) {
            for (MotionList::iterator motion = part->second->motions_.begin(); motion != part->second->motions_.end();
                 ++motion) {
                if ((*motion)->id_ == id) {
                    return *motion;
                }
            }
        }
    }
    return MotionPtr();
}

CModel::MotionPtr CModel::Play(const char* name, float startFrame, float speed) {
    BPartialAnm* part = NULL;
    MotionPtr motion = CreateMotion(name, startFrame, speed, &part);
    if (motion && !part->Play(this, motion)) {
        otherAnimations_.clear();
    }
    return motion;
}

CModel::MotionPtr CModel::Play(int index, float startFrame, float speed) {
    BPartialAnm* part = NULL;
    MotionPtr motion = CreateMotion(index, startFrame, speed, &part);
    if (motion && !part->Play(this, motion)) {
        otherAnimations_.clear();
    }
    return motion;
}

CModel::MotionPtr CModel::PlayNext(const char* name, float startFrame, float speed) {
    BPartialAnm* part = NULL;
    MotionPtr motion = CreateMotion(name, startFrame, speed, &part);
    if (motion && !part->PlayNext(this, motion)) {
        otherAnimations_.clear();
    }
    return motion;
}

CModel::MotionPtr CModel::Enqueue(const char* name, float startFrame, float speed) {
    BPartialAnm* part = NULL;
    MotionPtr motion = CreateMotion(name, startFrame, speed, &part);
    if (motion && !part->Enqueue(this, motion)) {
        otherAnimations_.clear();
    }
    return motion;
}

void CModel::Stop() {
    otherAnimations_.clear();
    partials_.reset();
    main_.Stop();
}

void CModel::Pause(bool paused) {
    if (!main_.motions_.empty()) {
        main_.motions_.front()->SetFlags(CMotionProgram::FLAG_PAUSED, paused);
    }

    if (partials_) {
        for (PartialAnmMap::iterator part = partials_->parts_.begin(); part != partials_->parts_.end(); ++part) {
            if (!part->second->motions_.empty()) {
                part->second->motions_.front()->SetFlags(CMotionProgram::FLAG_PAUSED, paused);
            }
        }
    }
}

void CModel::UpdateFrame(float frames) {
    if (!main_.Update(this, frames)) {
        otherAnimations_.clear();
    }

    if (partials_) {
        bool isErased = false;
        PartialAnmMap::iterator part = partials_->parts_.begin();
        while (part != partials_->parts_.end()) {
            PartialAnmMap::iterator next = part;
            ++next;
            TPartialAnm<false>* animation = part->second.get();
            animation->Update(this, frames);
            if (animation->motions_.empty()) {
                isErased = true;
                partials_->parts_.erase(part);
            }
            part = next;
        }

        if (isErased) {
            if (!partials_->parts_.empty()) {
                partials_->animation_.reset();
            } else {
                partials_.reset();
                rootChanged_ = true;
            }
        }
    }
}

size_t CModel::GetPartCount() const {
    return partials_ ? partials_->parts_.size() : 0;
}

void CModel::SetMotionCallback(const MotionCallback& callback) {
    callback_ = callback;
}

CModel::BPartialAnm* CModel::GetPartialAnm(u32 node) {
    if (node == 0) {
        return &main_;
    }

    if (!partials_) {
        partials_.reset(new PartialAnmManager);
    } else {
        PartialAnmMap::iterator part = partials_->parts_.find(node);
        if (part != partials_->parts_.end()) {
            return part->second.get();
        }
    }

    partials_->animation_.reset();
    PartialAnmPtr created(new TPartialAnm<false>);
    partials_->parts_[node] = created;
    return created.get();
}

CModel::MotionPtr CModel::SetupMotion(MotionPtr& motion, float startFrame, float speed, BPartialAnm** part) {
    ResAnmChr animation = motion->animation_;
    if (!animation.IsValid()) {
        return MotionPtr();
    }

    nw4r::g3d::ResName name = animation.GetNodeName(0);
    ResMdl model = GetResMdl();
    ResNode node = model.GetResNode(name);
    if (!node.IsValid()) {
        return MotionPtr();
    }

    BPartialAnm* owner = GetPartialAnm(node.GetID());
    *part = owner;
    motion->id_ = nextMotionId_;
    motion->startFrame_ = startFrame;
    motion->speed_ = speed;
    motion->userData_ = NULL;
    motion->frame_ = &owner->frame_;
    motion->length_ = motion->animation_.GetNumFrame();
    motion->SetState(CMotionProgram::FLAG_WAITING);
    if (++nextMotionId_ == 0) {
        ++nextMotionId_;
    }
    return motion;
}

CModel::MotionPtr CModel::CreateMotion(const char* name, float startFrame, float speed, BPartialAnm** part) {
    if (name == NULL) {
        return MotionPtr();
    }

    MotionPtr motion(new CMotionProgram);
    motion->flags_ = 0;
    motion->SetFlags(CMotionProgram::FLAG_HAS_NAME);
    motion->animation_ = ChrTraits::Find(data_.GetFiles(), name);
    motion->name_ = name;
    return SetupMotion(motion, startFrame, speed, part);
}

CModel::MotionPtr CModel::CreateMotion(int index, float startFrame, float speed, BPartialAnm** part) {
    MotionPtr motion(new CMotionProgram);
    motion->flags_ = 0;
    motion->animation_ = ChrTraits::Find(data_.GetFiles(), index);
    motion->index_ = index;
    return SetupMotion(motion, startFrame, speed, part);
}

void CModel::UpdateAnimations() {
    motionAims_ = false;
    bool isJoinNew = false;
    bool isRootNew = rootChanged_;
    ResMdl model = GetResMdl();

    if (partials_) {
        if (!partials_->animation_) {
            partials_->animation_.reset(
                AnmObjChrOverride::Construct(GetGameAllocator(), NULL, model, partials_->parts_.size() + 1),
                DestroyG3dObj);
            isJoinNew = true;
            isRootNew = true;
        }

        int child = 1;
        for (PartialAnmMap::iterator it = partials_->parts_.begin(); it != partials_->parts_.end(); ++it, ++child) {
            TPartialAnm<false>* part = it->second.get();
            bool isNew = part->CreateAnimObj(model);
            AnmObjChrRes* animation = part->animation_.get();
            if (animation != NULL) {
                motionAims_ = motionAims_ || !part->motions_.front()->AllowsAim();
                if (isNew || isJoinNew) {
                    animation->DetachFromParent();
                    partials_->animation_->AttachChild(child, animation);
                }
                if (!isNew) {
                    float frame = animation->GetFrame();
                    FrameCtrl::SetBaseUpdateRate(part->frame_ - frame);
                    animation->UpdateFrame();
                }
            }
        }
    }

    TPartialAnm<true>& main = main_;
    bool isNew = main.CreateAnimObj(model);
    AnmObjChrRes* animation = main.animation_.get();
    if (animation != NULL) {
        motionAims_ = motionAims_ || !main.motions_.front()->AllowsAim();
        if (isNew || isJoinNew) {
            if (partials_) {
                animation->DetachFromParent();
                partials_->animation_->AttachChild(0, animation);
            } else {
                isRootNew = true;
            }
        }

        if (!isNew) {
            float frame = animation->GetFrame();
            FrameCtrl::SetBaseUpdateRate(main.motions_.front()->GetFrame() - frame);
            animation->UpdateFrame();
            for (std::vector<std::tr1::shared_ptr<AnmObj> >::iterator other = otherAnimations_.begin();
                 other != otherAnimations_.end(); ++other) {
                (*other)->UpdateFrame();
            }
        } else {
            otherAnimations_.clear();
            otherAnimations_.reserve(6);
            MotionPtr& motion = main.motions_.front();
            float frame = main.frame_;

            ResAnmVis vis(NULL);
            if (motion->TestFlags(CMotionProgram::FLAG_HAS_NAME)) {
                vis = FindVis(motion->name_.c_str());
            } else {
                vis = FindVis(motion->index_);
            }
            if (vis.IsValid()) {
                std::tr1::shared_ptr<AnmObjVisRes> visAnimation(
                    AnmObjVisRes::Construct(GetGameAllocator(), NULL, vis, model), DestroyG3dObj);
                visAnimation->SetFrame(frame);
                visAnimation->Bind(model);
                otherAnimations_.push_back(visAnimation);
                data_.GetModel()->SetAnmObj(visAnimation.get(), ScnMdlSimple::ANMOBJTYPE_NOT_SPECIFIED);
            }

            if (motion->TestFlags(CMotionProgram::FLAG_HAS_NAME)) {
                CreateAnimObj<ClrTraits>(motion->name_.c_str(), frame);
                CreateAnimObj<TexPatTraits>(motion->name_.c_str(), frame);
                CreateAnimObj<TexSrtTraits>(motion->name_.c_str(), frame);
                CreateAnimObj<ShpTraits>(motion->name_.c_str(), frame);
            } else {
                CreateAnimObj<ClrTraits>(motion->index_, frame);
                CreateAnimObj<TexPatTraits>(motion->index_, frame);
                CreateAnimObj<TexSrtTraits>(motion->index_, frame);
                CreateAnimObj<ShpTraits>(motion->index_, frame);
            }
        }
    }

    if (isRootNew) {
        nw4r::g3d::AnmObjChr* root;
        if (partials_) {
            root = partials_->animation_.get();
        } else {
            root = main.animation_.get();
        }
        if (root != NULL) {
            if (rootScale_) {
                root->DetachFromParent();
                rootScale_->AttachChild(0, root);
                data_.GetModel()->SetAnmObj(rootScale_.get(), ScnMdlSimple::ANMOBJTYPE_NOT_SPECIFIED);
            } else {
                data_.GetModel()->SetAnmObj(root, ScnMdlSimple::ANMOBJTYPE_NOT_SPECIFIED);
            }
        }
        rootChanged_ = false;
    }
}

ResAnmVis CModel::FindVis(const char* name) const {
    return VisTraits::Find(data_.GetFiles(), name);
}

ResAnmVis CModel::FindVis(int index) const {
    return VisTraits::Find(data_.GetFiles(), index);
}

void CModel::AddAnimation(std::tr1::shared_ptr<AnmObj> animation) {
    otherAnimations_.push_back(animation);
}

void CModel::ExecCallback_CALC_WORLD(ScnObj::Timing timing, ScnObj* object, u32 param, void* info) {
    if (timing == ScnObj::CALLBACK_TIMING_A) {
        UpdateAnimations();
    }
}

void CModel::ExecCallbackA(ChrAnmResult* result, ResMdl model, nw4r::g3d::FuncObjCalcWorld* function) {
    if (aim_.GetModel() == NULL) {
        return;
    }

    if (motionAims_) {
        // Follow the motion, to go on from there when it ends
        MTX34 transform;
        result->GetRotTrans(&transform);
        MTX34 inverse;
        if (nw4r::math::MTX34Inv(&inverse, &aim_.GetTransform())) {
            MTX34 rotation;
            PSMTXConcat(inverse, transform, rotation);
            VEC3 direction;
            VEC3 forward(0.0f, 0.0f, 1.0f);
            nw4r::math::VEC3Transform(&direction, &rotation, &forward);
            if (0.0f != direction.x || 0.0f != direction.z) {
                aim_.SetYaw(nw4r::math::Atan2Rad(direction.x, direction.z));
                aim_.SetPitch(asin(direction.y));
            }
        }
    } else {
        if (aimAtOnce_) {
            aimAtOnce_ = false;
            aim_.Update(target_, 1000);
        }
        MTX34 transform;
        nw4r::math::MTX34RotXYZRad(&transform, -aim_.GetPitch(), aim_.GetYaw(), 0.0f);
        PSMTXConcat(aim_.GetTransform(), transform, transform);
        result->SetRotTrans(&transform);
    }
}

void CModel::ExecCallback_CALC_VIEW(ScnObj::Timing timing, ScnObj* object, u32 param, void* info) {
    if (timing == ScnObj::CALLBACK_TIMING_A && aim_.GetModel() != NULL && !motionAims_) {
        if (!hasTarget_) {
            aim_.UpdateToOrigin(*static_cast<MTX34*>(info), ceilf(gFramesPerPicture));
        } else {
            aim_.Update(target_, gFramesPerPicture);
        }
    }
}

bool CModel::LoadBounds(nw4r::math::AABB* bounds, const ResMdl& model) {
    bool isLoaded = false;
    ResNode root = model.GetResNode(0);
    if (root.IsValid()) {
        nw4r::g3d::ResUserData userData = root.GetResUserData();
        if (userData.IsValid()) {
            nw4r::g3d::ResDic entries(&userData.ref().entries);
            nw4r::g3d::ResUserDataEntry entry(entries["COLL"]);
            if (entry.IsValid()) {
                const float* values = entry.GetFloats();
                isLoaded = true;
                bounds->min.x = values[0];
                bounds->min.y = values[1];
                bounds->min.z = values[2];
                bounds->max.x = values[3];
                bounds->max.y = values[4];
                bounds->max.z = values[5];
            }
        }
    }

    if (!isLoaded) {
        nw4r::g3d::ResMdlInfo info = model.GetResMdlInfo();
        if (info.IsValid() && info.ref().hasVolume) {
            isLoaded = true;
            bounds->min.x = info.ref().volumeMin.x;
            bounds->min.y = info.ref().volumeMin.y;
            bounds->min.z = info.ref().volumeMin.z;
            bounds->max.x = info.ref().volumeMax.x;
            bounds->max.y = info.ref().volumeMax.y;
            bounds->max.z = info.ref().volumeMax.z;
        }
    }

    if (!isLoaded) {
        bounds->min.x = 0.0f;
        bounds->min.y = 0.0f;
        bounds->min.z = 0.0f;
        bounds->max.x = 0.0f;
        bounds->max.y = 0.0f;
        bounds->max.z = 0.0f;
    }
    return isLoaded;
}

void CModel::ExecCallback_DRAW_XLU(ScnObj::Timing timing, ScnObj* object, u32 param, void* info) {}

void CModel::ExecCallback_DRAW_OPA(ScnObj::Timing timing, ScnObj* object, u32 param, void* info) {}

void CModel::ExecCallback_CALC_MAT(ScnObj::Timing timing, ScnObj* object, u32 param, void* info) {}

// Not in the game, because nothing uses it. It puts these two functions of the library in their original place.
void ExecDefaultCallbacks(nw4r::g3d::ICalcWorldCallback* callback, ResMdl model) {
    callback->ICalcWorldCallback::ExecCallbackC(NULL, model, NULL);
    callback->ICalcWorldCallback::ExecCallbackB(NULL, model, NULL);
}

template <> inline bool CModel::TPartialAnm<true>::IsFree() {
    bool isOver;
    bool isFree = true;
    if (!motions_.empty()) {
        isOver = false;
        if (motions_.size() == 1) {
            if (motions_.front()->TestFlags(CMotionProgram::FLAG_FINISHED)) {
                isOver = true;
            }
        }
        if (!isOver) {
            isFree = false;
        }
    }
    return isFree;
}

template <> inline bool CModel::TPartialAnm<false>::IsFree() {
    return motions_.empty();
}

template <bool IsMain> bool CModel::TPartialAnm<IsMain>::Play(CModel* model, const MotionPtr& motion) {
    StopMotions();
    motions_.push_back(motion);
    motion->SetState(CMotionProgram::FLAG_PLAYING);

    float previousFrame = frame_;
    if (motion->startFrame_ < 0.0f) {
        frame_ = 0.0f;
        if (model->callback_) {
            model->callback_(model, motion);
        }
        return Update(model, previousFrame);
    }

    frame_ = motion->startFrame_;
    if (model->callback_) {
        model->callback_(model, motion);
    }
    return true;
}

template <bool IsMain> bool CModel::TPartialAnm<IsMain>::PlayNext(CModel* model, const MotionPtr& motion) {
    if (IsFree()) {
        return Play(model, motion);
    }

    if (GetMotionCount() >= 2) {
        MotionList current;
        current.push_back(motions_.front());
        motions_.pop_front();
        StopMotions();
        motions_.swap(current);
    }
    motions_.push_back(motion);
    return true;
}

template <bool IsMain> bool CModel::TPartialAnm<IsMain>::Enqueue(CModel* model, const MotionPtr& motion) {
    if (IsFree()) {
        return Play(model, motion);
    }
    motions_.push_back(motion);
    return true;
}

template <bool IsMain> bool CModel::TPartialAnm<IsMain>::Update(CModel* model, float frames) {
    if (IsFree()) {
        frame_ += frames;
        return true;
    }

    bool isNext = false;
    while (true) {
        MotionPtr& motion = motions_.front();
        if (motion->TestFlags(CMotionProgram::FLAG_PAUSED)) {
            return true;
        }

        float length = motion->length_;
        frame_ += frames * motion->speed_;
        if (frame_ < length) {
            return !isNext;
        }

        frame_ -= length;
        if (motions_.size() >= 2) {
            // The next motion uses the rest of the time
            frames = frame_ / motion->speed_;
            motion->SetState(CMotionProgram::FLAG_STOPPED);
            motions_.pop_front();
            float startFrame = motions_.front()->startFrame_;
            frame_ = startFrame < 0.0f ? 0.0f : startFrame;
            animation_.reset();
            isNext = true;
            motions_.front()->SetState(CMotionProgram::FLAG_PLAYING);
            if (model->callback_) {
                model->callback_(model, motions_.front());
            }
        } else if (motion->animation_.GetAnmPolicy() == nw4r::g3d::ANM_POLICY_LOOP) {
            frames = 0.0f;
            motion->SetState(CMotionProgram::FLAG_LOOPED);
            motion->flags_ += CMotionProgram::LOOP_COUNT_ONE;
        } else {
            if (0.0f != motion->speed_) {
                frame_ = frame_ / motion->speed_;
            }
            motion->SetState(IsMain ? CMotionProgram::FLAG_FINISHED : CMotionProgram::FLAG_STOPPED);
            if (!IsMain) {
                motions_.pop_front();
                animation_.reset();
                return false;
            }
            return true;
        }
    }
}

template <typename Traits, typename Key>
std::tr1::shared_ptr<typename Traits::Object> CModel::CreateAnimObj(Key key, float frame) {
    typedef typename Traits::Object Object;

    typename Traits::Resource resource = Traits::Find(data_.GetFiles(), key);
    if (!resource.IsValid()) {
        return std::tr1::shared_ptr<Object>();
    }

    ResMdl model = GetResMdl();
    std::tr1::shared_ptr<Object> animation(Object::Construct(GetGameAllocator(), NULL, resource, model, false),
                                           DestroyG3dObj);
    animation->SetFrame(frame);
    if (!animation->Bind(model)) {
        return std::tr1::shared_ptr<Object>();
    }
    otherAnimations_.push_back(animation);
    data_.GetModel()->SetAnmObj(animation.get(), ScnMdlSimple::ANMOBJTYPE_NOT_SPECIFIED);
    return animation;
}

// The original has the two results of `IsFree` in the other order, which this setting gives
#pragma opt_optimizecontrolflow off
template class CModel::TPartialAnm<true>;
#pragma opt_optimizecontrolflow on
