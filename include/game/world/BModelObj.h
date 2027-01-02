#ifndef GAME_WORLD_BMODELOBJ_H
#define GAME_WORLD_BMODELOBJ_H

#include <memory>

// In this order, because the compiler writes the names of the classes in the reverse one
#include "game/world/BWorldObj.h"
#include "game/world/BKDTreeLink.h"
#include "game/audio/BSoundSource.h"
#include "game/graphics/CModel.h"

class IWorldObjStat;

// An object with a model
class BModelObj : public BWorldObj, public BSoundSource, public BKDTreeLink {
public:
    enum { TYPE = TYPE_MODEL };

    explicit BModelObj(u32 type);
    virtual ~BModelObj();
    virtual void Calc();
    virtual void CalcMtx();
    virtual void SetPosition(const nw4r::math::VEC3& position);
    virtual void SetScale(const nw4r::math::VEC3& scale);
    virtual void SetRotation(float rotation);
    virtual nw4r::math::VEC3 GetSize();
    virtual void SetVisible(bool isVisible);
    virtual ObjectStatList* GetStats();
    virtual void OnEnterWorld();
    virtual void OnLeaveWorld(BWorld* world);

    virtual void SetModel(const std::tr1::shared_ptr<CModel>& model, u32 flags);
    virtual void Move(const nw4r::math::VEC3& position, const nw4r::math::VEC3& velocity);
    virtual void SetModelScale(const nw4r::math::VEC3& scale);
    // Goes before the position, the rotation and the scale
    virtual void SetBaseMtx(const nw4r::math::MTX34& mtx);
    virtual void ClearBaseMtx();
    // At once, without a new calculation of the size
    virtual void MoveNow(const nw4r::math::VEC3& position, const nw4r::math::VEC3& velocity);
    virtual void SetScaleNow(const nw4r::math::VEC3& scale);
    virtual void SetModelScaleNow(const nw4r::math::VEC3& scale);
    virtual void SetBoundsEnabled(bool isEnabled);
    virtual void SetSizeMode(int mode);
    virtual void AddStat(const std::tr1::shared_ptr<IWorldObjStat>& stat); // Something to draw over the object

    // SetModel for an object that can be in the world: also changes the scene
    void ChangeModel(const std::tr1::shared_ptr<CModel>& model, u32 flags);
    int GetMotionLength(const char* name);
    // Like the functions of the model
    CModel::MotionPtr PlayMotion(const char* name, float frame, float speed);
    CModel::MotionPtr PlayNextMotion(const char* name, float frame, float speed);
    CModel::MotionPtr EnqueueMotion(const char* name, float frame, float speed);
    // The speed is the one that gives the length, in frames
    CModel::MotionPtr PlayMotionFor(const char* name, float frame, float length);
    CModel::MotionPtr PlayNextMotionFor(const char* name, float frame, float length);
    CModel::MotionPtr EnqueueMotionFor(const char* name, float frame, float length);
    float GetMotionSpeed(const char* name, float frame, float length); // The one that gives the length
    void PauseMotion(bool isPaused);
    void ResumeMotion();

    const std::tr1::shared_ptr<CModel>& GetModel() const { return model_; }
    bool HasModel() const { return model_; }

    // The outlines have an alpha for each object, so that two of them do not mix
    enum OutlineType {
        OUTLINE_NONE,
        OUTLINE_BY_ID,
        OUTLINE_FIXED,
    };
    void SetOutlineType(int type);
    int GetOutlineType() const { return outlineType_; }
    void UpdateOutline();

    enum SizeMode {
        SIZE_LARGEST,  // The largest one of the width and the length
        SIZE_SMALLEST, // The smallest one
    };
    nw4r::math::VEC3 CalcSize(int mode);
    bool UsesSmallestSize() const { return HasModelFlag(FLAG_SMALLEST_SIZE) != 0; }
    const nw4r::math::VEC3& GetModelScale() const { return modelScale_; }
    const nw4r::math::AABB& GetBounds() const { return bounds_; }

    // For SetModel
    enum ModelFlags {
        MODEL_NORMAL = 0,
        MODEL_WITH_SHADOWS = 1, // Shows the shadows of the others
        MODEL_WITH_OUTLINE = 2,
        MODEL_KIND = 3,
        MODEL_IS_SCALED = 1 << 2, // The scale of the model changes the size of the object
    };

private:
    enum ObjectFlags {
        FLAG_MOVED = 1 << 0,
        FLAG_HIDDEN = 1 << 1,
        FLAG_HAS_BASE_MTX = 1 << 2,
        FLAG_IN_TREE = 1 << 3,
        FLAG_HAS_OUTLINE = 1 << 4,
        FLAG_SMALLEST_SIZE = 1 << 5,
        FLAG_NO_BOUNDS = 1 << 6,
        FLAG_HAS_SHADOWS = 1 << 7,
        FLAG_MODEL_IS_SCALED = 1 << 8,
    };

    bool HasModelFlag(u32 flag) const { return (modelFlags_ & flag) != 0; }
    static bool CanHaveOutline(const std::tr1::shared_ptr<CModel>& model);
    void AddToScene();
    void AddToTree();
    void CalcWidth(const nw4r::math::AABB& bounds, int mode, nw4r::math::VEC3& size) const;
    void UpdateBounds() {
        bounds_.min.x = BWorldObj::position_.x - size_.x;
        bounds_.min.y = BWorldObj::position_.y;
        bounds_.min.z = BWorldObj::position_.z - size_.z;
        bounds_.max.x = BWorldObj::position_.x + size_.x;
        bounds_.max.y = BWorldObj::position_.y + 2.0f * size_.y;
        bounds_.max.z = BWorldObj::position_.z + size_.z;
    }

    u32 modelFlags_;
    std::tr1::shared_ptr<CModel> model_;
    nw4r::math::VEC3 modelScale_;
    nw4r::math::VEC3 size_;
    nw4r::math::AABB bounds_;
    nw4r::math::VEC3 velocity_;
    nw4r::math::MTX34 baseMtx_;
    int outlineType_;
    ObjectStatList stats_;
};

#endif
