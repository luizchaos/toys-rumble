#include "game/world/BModelObj.h"

#include "game/animation/AnmObjChrRootScale.h"
#include "game/core/Memory.h"
#include "game/io/CFileData.h"
#include "game/world/BWorld.h"
#include "game/world/CKDTree.h"
#include "game/world/CShadowCamera.h"
#include "math.h"

using nw4r::g3d::AnmObjChrRootScale;
using nw4r::g3d::G3dObj;
using nw4r::g3d::ResAnmChr;
using nw4r::g3d::ResFile;
using nw4r::g3d::ResMdlInfo;
using nw4r::g3d::ResMdlInfoData;
using nw4r::g3d::ResNode;
using nw4r::g3d::ResUserData;
using nw4r::g3d::ResUserDataEntry;
using nw4r::g3d::ScnMdl;
using nw4r::g3d::ScnObj;
using nw4r::math::AABB;
using nw4r::math::MTX34;
using nw4r::math::VEC3;

inline BKDTreeLink::~BKDTreeLink() {
    Unlink();
}

BModelObj::BModelObj(u32 type)
    : BWorldObj(type | TYPE), modelFlags_(0), modelScale_(1.0f, 1.0f, 1.0f), size_(0.0f, 0.0f, 0.0f),
      velocity_(0.0f, 0.0f, 0.0f), outlineType_(OUTLINE_BY_ID) {}

BModelObj::~BModelObj() {}

inline void BModelObj::AddToScene() {
    BWorld* world = world_;
    if (world != NULL && model_) {
        if (modelFlags_ & FLAG_HAS_OUTLINE) {
            UpdateOutline();
            world->GetOutlineGroup()->PushBack(model_->GetSceneObject());
        } else {
            if (modelFlags_ & FLAG_HAS_SHADOWS) {
                CShadowCamera* camera = world->GetShadowCamera();
                if (camera != NULL) {
                    camera->SetupModel(model_);
                }
            }
            world->GetModelGroup()->PushBack(model_->GetSceneObject());
        }
    }
}

void BModelObj::ChangeModel(const std::tr1::shared_ptr<CModel>& model, u32 flags) {
    Unlink();
    SetModel(model, flags);
    AddToScene();
}

bool BModelObj::CanHaveOutline(const std::tr1::shared_ptr<CModel>& model) {
    ResNode node = model->GetSceneObject()->GetResMdl().GetResNode(0);
    if (node.IsValid()) {
        ResUserData userData = node.GetResUserData();
        if (userData.IsValid()) {
            ResUserDataEntry entry = userData.GetEntry("OUTLINED");
            if (entry.IsValid() && entry.GetType() == ResUserDataEntry::TYPE_INT && entry.GetInt() == 0) {
                return false;
            }
        }
    }

    // The outline needs a material that can change
    ScnMdl* scnMdl = G3dObj::DynamicCast<ScnMdl>(model->GetSceneObject());
    if (scnMdl == NULL) {
        return false;
    }
    if (scnMdl->GetResMdl().GetResMatNumEntries() == 0) {
        return false;
    }
    ScnMdl::CopiedMatAccess access(scnMdl, 0);
    return access.IsValid();
}

void BModelObj::SetModel(const std::tr1::shared_ptr<CModel>& model, u32 flags) {
    model_ = model;
    if (model_) {
        modelFlags_ |= FLAG_MOVED;
        modelFlags_ &= ~FLAG_HIDDEN;
        int kind = flags & MODEL_KIND;
        bool hasOutline = false;
        if (kind == MODEL_WITH_OUTLINE && CanHaveOutline(model)) {
            hasOutline = true;
        }
        if (hasOutline) {
            modelFlags_ |= FLAG_HAS_OUTLINE;
        } else {
            modelFlags_ &= ~FLAG_HAS_OUTLINE;
        }
        if (kind == MODEL_WITH_SHADOWS) {
            modelFlags_ |= FLAG_HAS_SHADOWS;
        } else {
            modelFlags_ &= ~FLAG_HAS_SHADOWS;
        }
        if (flags & MODEL_IS_SCALED) {
            modelFlags_ |= FLAG_MODEL_IS_SCALED;
        } else {
            modelFlags_ &= ~FLAG_MODEL_IS_SCALED;
        }

        ScnObj* object = model_->GetSceneObject();
        if (object->GetPriorityDrawXlu() == 0) {
            object->SetPriorityDrawXlu(50);
        }
    }
    size_ = CalcSize((modelFlags_ & FLAG_SMALLEST_SIZE) != 0);
    UpdateBounds();
}

void BModelObj::SetPosition(const VEC3& position) {
    Unlink();
    MoveNow(position, VEC3(0.0f, 0.0f, 0.0f));
    AddToTree();
}

void BModelObj::Move(const VEC3& position, const VEC3& velocity) {
    Unlink();
    MoveNow(position, velocity);
    AddToTree();
}

void BModelObj::MoveNow(const VEC3& position, const VEC3& velocity) {
    BWorldObj::position_ = position;
    velocity_ = velocity;
    modelFlags_ |= FLAG_MOVED;
    UpdateBounds();
}

void BModelObj::SetScale(const VEC3& scale) {
    Unlink();
    SetScaleNow(scale);
    AddToTree();
}

void BModelObj::SetScaleNow(const VEC3& scale) {
    scale_ = scale;
    modelFlags_ |= FLAG_MOVED;
    size_ = CalcSize((modelFlags_ & FLAG_SMALLEST_SIZE) != 0);
    UpdateBounds();
}

void BModelObj::SetModelScale(const VEC3& scale) {
    Unlink();
    SetModelScaleNow(scale);
    AddToTree();
}

void BModelObj::SetModelScaleNow(const VEC3& scale) {
    std::tr1::shared_ptr<AnmObjChrRootScale> rootScale;
    modelScale_ = scale;
    if (modelScale_.x != 1.0f || modelScale_.y != 1.0f || modelScale_.z != 1.0f) {
        if (model_->GetRootScale()) {
            model_->GetRootScale()->SetRootScale(modelScale_);
            return;
        }
        rootScale.reset(
            AnmObjChrRootScale::Construct(GetGameAllocator(), NULL, model_->GetSceneObject()->GetResMdl()),
            DestroyG3dObj);
        rootScale->SetRootScale(modelScale_);
    }
    model_->SetRootScale(rootScale);
    size_ = CalcSize((modelFlags_ & FLAG_SMALLEST_SIZE) != 0);
    UpdateBounds();
}

void BModelObj::SetBaseMtx(const MTX34& mtx) {
    baseMtx_ = mtx;
    modelFlags_ |= FLAG_HAS_BASE_MTX;
    Move(VEC3(mtx.m[0][3], mtx.m[1][3], mtx.m[2][3]), VEC3(0.0f, 0.0f, 0.0f));
}

void BModelObj::ClearBaseMtx() {
    modelFlags_ &= ~FLAG_HAS_BASE_MTX;
    Move(BWorldObj::position_, VEC3(0.0f, 0.0f, 0.0f));
}

int BModelObj::GetMotionLength(const char* name) {
    return model_->GetMotionLength(name);
}

float BModelObj::GetMotionSpeed(const char* name, float frame, float length) {
    ScnMdlSimpleData::FileVector::iterator file;
    CModel* model = model_.get();
    for (file = model->GetData().GetFiles().begin(); file != model->GetData().GetFiles().end(); ++file) {
        ResAnmChr animation = ResFile((*file)->GetData()).GetResAnmChr(name);
        if (animation.IsValid()) {
            return (animation.GetNumFrame() - frame) / length;
        }
    }
    return 1.0f;
}

CModel::MotionPtr BModelObj::PlayMotion(const char* name, float frame, float speed) {
    return model_->Play(name, frame, speed);
}

CModel::MotionPtr BModelObj::PlayNextMotion(const char* name, float frame, float speed) {
    return model_->PlayNext(name, frame, speed);
}

CModel::MotionPtr BModelObj::EnqueueMotion(const char* name, float frame, float speed) {
    return model_->Enqueue(name, frame, speed);
}

CModel::MotionPtr BModelObj::PlayMotionFor(const char* name, float frame, float length) {
    return model_->Play(name, frame, GetMotionSpeed(name, frame, length));
}

CModel::MotionPtr BModelObj::PlayNextMotionFor(const char* name, float frame, float length) {
    return model_->PlayNext(name, frame, GetMotionSpeed(name, frame, length));
}

CModel::MotionPtr BModelObj::EnqueueMotionFor(const char* name, float frame, float length) {
    return model_->Enqueue(name, frame, GetMotionSpeed(name, frame, length));
}

void BModelObj::PauseMotion(bool isPaused) {
    model_->Pause(isPaused);
}

void BModelObj::ResumeMotion() {
    model_->Pause(false);
}

void BModelObj::SetBoundsEnabled(bool isEnabled) {
    if (isEnabled) {
        modelFlags_ &= ~FLAG_NO_BOUNDS;
        CalcSize(SIZE_LARGEST);
    } else {
        modelFlags_ |= FLAG_NO_BOUNDS;
        if (model_) {
            model_->GetSceneObject()->SetBoundingVolume(ScnObj::BOUNDINGVOLUME_AABB_LOCAL, NULL);
        }
    }
}

void BModelObj::SetOutlineType(int type) {
    if (type != outlineType_) {
        outlineType_ = type;
        UpdateOutline();
    }
}

void BModelObj::UpdateOutline() {
    if (!(modelFlags_ & FLAG_HAS_OUTLINE) || world_ == NULL || !model_ || !world_->HasOutlines()) {
        return;
    }

    u8 level;
    switch (outlineType_) {
    case OUTLINE_NONE:
        level = 0;
        break;
    default:
        level = id_ & 0x3F;
        if (level == 0 || level == 0x20) {
            level++;
        }
        break;
    case OUTLINE_FIXED:
        level = 0x20;
        break;
    }

    // From 6 bits to 8
    u8 alpha = (level << 2) | (level >> 4);
    ScnMdl* scnMdl = G3dObj::DynamicCast<ScnMdl>(model_->GetSceneObject());
    u32 materialCount = scnMdl->GetResMdl().GetResMatNumEntries();
    for (u32 i = 0; i < materialCount; i++) {
        ScnMdl::CopiedMatAccess access(scnMdl, i);
        access.GetResMatPix(false).GXSetDstAlpha(true, alpha);
    }
}

void BModelObj::SetSizeMode(int mode) {
    if (mode != ((modelFlags_ & FLAG_SMALLEST_SIZE) != 0)) {
        Unlink();
        if (mode == SIZE_SMALLEST) {
            modelFlags_ |= FLAG_SMALLEST_SIZE;
        } else {
            modelFlags_ &= ~FLAG_SMALLEST_SIZE;
        }
        size_ = CalcSize((modelFlags_ & FLAG_SMALLEST_SIZE) != 0);
        UpdateBounds();
        AddToTree();
    }
}

inline void BModelObj::AddToTree() {
    if (IsVisible() && (modelFlags_ & FLAG_IN_TREE) && !IsLinked() && world_ != NULL) {
        world_->GetModelTree()->Insert(this);
    }
}

inline void BModelObj::CalcWidth(const AABB& bounds, int mode, VEC3& size) const {
    float maxX = fabs(bounds.max.x);
    float minX = fabs(bounds.min.x);
    maxX = (minX < maxX) ? maxX : minX;
    float x = scale_.x * maxX;
    x = static_cast<float>(x);
    float maxZ = fabs(bounds.max.z);
    float minZ = fabs(bounds.min.z);
    maxZ = (minZ < maxZ) ? maxZ : minZ;
    float z = scale_.z * maxZ;
    if (mode == SIZE_SMALLEST) {
        size.x = (z < x) ? z : x;
    } else {
        size.x = (x < z) ? z : x;
    }
}

VEC3 BModelObj::CalcSize(int mode) {
    if (!model_) {
        return VEC3(0.0f, 0.0f, 0.0f);
    }

    if (modelFlags_ & FLAG_MODEL_IS_SCALED) {
        VEC3 scale = modelScale_;
        VEC3 size;
        AABB bounds = model_->GetBounds();
        ResMdlInfo info = model_->GetSceneObject()->GetResMdl().GetResMdlInfo();
        bounds.min.x *= scale.x;
        bounds.min.y *= scale.y;
        bounds.min.z *= scale.z;
        bounds.max.x *= scale.x;
        bounds.max.y *= scale.y;
        bounds.max.z *= scale.z;
        if (info.ref().hasVolume) {
            AABB volume;
            const ResMdlInfoData& data = info.ref();
            volume.min.x = data.volumeMin.x * scale.x;
            volume.min.y = data.volumeMin.y * scale.y;
            volume.min.z = data.volumeMin.z * scale.z;
            volume.max.x = data.volumeMax.x * scale.x;
            volume.max.y = data.volumeMax.y * scale.y;
            volume.max.z = data.volumeMax.z * scale.z;
            if (!(modelFlags_ & FLAG_NO_BOUNDS)) {
                model_->GetSceneObject()->SetBoundingVolume(ScnObj::BOUNDINGVOLUME_AABB_LOCAL, &volume);
            } else {
                model_->GetSceneObject()->SetBoundingVolume(ScnObj::BOUNDINGVOLUME_AABB_LOCAL, NULL);
            }
            if (bounds.max - bounds.min == VEC3(0.0f, 0.0f, 0.0f)) {
                bounds = volume;
            }
        }
        CalcWidth(bounds, mode, size);
        if (0.0f < bounds.max.y) {
            size.y = (bounds.max.y * scale_.y) / 2.0f;
        } else {
            size.y = 0.0f;
        }
        size.z = size.x;
        return size;
    } else {
        VEC3 size;
        VEC3 scale = modelScale_;
        AABB bounds = model_->GetBounds();
        ResMdlInfo info = model_->GetSceneObject()->GetResMdl().GetResMdlInfo();
        if (info.ref().hasVolume) {
            const ResMdlInfoData& data = info.ref();
            bounds.min.x = data.volumeMin.x * scale.x;
            bounds.min.y = data.volumeMin.y * scale.y;
            bounds.min.z = data.volumeMin.z * scale.z;
            bounds.max.x = data.volumeMax.x * scale.x;
            bounds.max.y = data.volumeMax.y * scale.y;
            bounds.max.z = data.volumeMax.z * scale.z;
            if (!(modelFlags_ & FLAG_NO_BOUNDS)) {
                model_->GetSceneObject()->SetBoundingVolume(ScnObj::BOUNDINGVOLUME_AABB_LOCAL, &bounds);
            } else {
                model_->GetSceneObject()->SetBoundingVolume(ScnObj::BOUNDINGVOLUME_AABB_LOCAL, NULL);
            }
        } else {
            bounds.min.x *= scale.x;
            bounds.min.z *= scale.z;
            bounds.max.x *= scale.x;
            bounds.max.z *= scale.z;
        }
        CalcWidth(bounds, mode, size);
        size.z = size.x;
        size.y = scale_.y * (scale.y * static_cast<float>(fabs(bounds.max.y))) / 2.0f;
        return size;
    }
}

VEC3 BModelObj::GetSize() {
    return size_;
}

ObjectStatList* BModelObj::GetStats() {
    return &stats_;
}

void BModelObj::AddStat(const std::tr1::shared_ptr<IWorldObjStat>& stat) {
    if (stat) {
        stats_.insert(stat);
    }
}

void BModelObj::OnEnterWorld() {
    AddToScene();
    AddToTree();
}

void BModelObj::OnLeaveWorld(BWorld* world) {
    Unlink();
    if (model_) {
        model_->GetSceneObject()->DetachFromParent();
    }
}

void BModelObj::Calc() {
    if (model_) {
        model_->UpdateFrame(1.0f);
    }
    BSoundSource::SetPosition(BWorldObj::position_);
}

static inline MTX34 MakeObjectMtx(const VEC3& position, float rotation, const VEC3& scale) {
    float sin;
    float cos;
    nw4r::math::SinCosDeg(&sin, &cos, rotation);
    MTX34 rotationMtx;
    rotationMtx = MTX34(cos, 0.0f, sin, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, -sin, 0.0f, cos, 0.0f);
    MTX34 scaleMtx(scale.x, 0.0f, 0.0f, 0.0f, 0.0f, scale.y, 0.0f, 0.0f, 0.0f, 0.0f, scale.z, 0.0f);
    MTX34 translationMtx(1.0f, 0.0f, 0.0f, position.x, 0.0f, 1.0f, 0.0f, position.y, 0.0f, 0.0f, 1.0f, position.z);
    MTX34 mtx;
    MTX34 result;
    nw4r::math::MTX34Mult(&mtx, &translationMtx, &scaleMtx);
    nw4r::math::MTX34Mult(&result, &mtx, &rotationMtx);
    return result;
}

void BModelObj::CalcMtx() {
    bool isVisible = IsVisible();
    if (model_ != NULL) {
        ScnObj* object = model_->GetSceneObject();
        if (isVisible) {
            if (modelFlags_ & FLAG_HIDDEN) {
                modelFlags_ &= ~FLAG_HIDDEN;
                SetScnObjEnabled(object, true);
            }
        } else {
            if (!(modelFlags_ & FLAG_HIDDEN)) {
                modelFlags_ |= FLAG_HIDDEN;
                SetScnObjEnabled(object, false);
            }
        }
    }

    if (!IsVisible()) {
        return;
    }
    if (!(modelFlags_ & FLAG_MOVED)) {
        return;
    }
    if (!model_) {
        return;
    }
    modelFlags_ &= ~FLAG_MOVED;
    if (!(modelFlags_ & FLAG_HAS_BASE_MTX)) {
        MTX34 mtx = MakeObjectMtx(BWorldObj::position_, rotation_, scale_);
        model_->GetSceneObject()->SetMtx(ScnObj::MTX_LOCAL, mtx);
    } else {
        model_->GetSceneObject()->SetMtx(ScnObj::MTX_LOCAL, baseMtx_);
    }
}

inline void BModelObj::SetVisible(bool isVisible) {
    BWorldObj::SetVisible(isVisible);
    if (isVisible) {
        AddToTree();
    } else {
        Unlink();
    }
}

inline void BModelObj::SetRotation(float rotation) {
    rotation_ = rotation;
    modelFlags_ |= FLAG_MOVED;
}
