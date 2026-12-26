#ifndef GAME_WORLD_BMODELOBJ_H
#define GAME_WORLD_BMODELOBJ_H

#include <memory>

#include "game/audio/BSoundSource.h"
#include "game/graphics/CModel.h"
#include "game/world/BWorldObj.h"

// Incomplete. An object of a kd-tree is in a list of its leaf.
class BKDTreeLink {
public:
    ~BKDTreeLink();

private:
    BKDTreeLink* next_;
    BKDTreeLink* previous_;
    void* owner_;
};

// Incomplete. An object with a model.
class BModelObj : public BWorldObj, public BSoundSource, public BKDTreeLink {
public:
    enum { TYPE = TYPE_MODEL };

    virtual ~BModelObj();

    int GetMotionLength(const char* name);
    // Like the functions of the model
    CModel::MotionPtr PlayMotion(const char* name, float frame, float speed);
    CModel::MotionPtr PlayNextMotion(const char* name, float frame, float speed);
    CModel::MotionPtr EnqueueMotion(const char* name, float frame, float speed);
    // The speed is the one that gives the length, in frames
    CModel::MotionPtr PlayMotionFor(const char* name, float frame, float length);
    CModel::MotionPtr PlayNextMotionFor(const char* name, float frame, float length);
    CModel::MotionPtr EnqueueMotionFor(const char* name, float frame, float length);
    void PauseMotion(bool isPaused);
    void ResumeMotion();

    const std::tr1::shared_ptr<CModel>& GetModel() const { return model_; }

private:
    u32 modelFlags_;
    std::tr1::shared_ptr<CModel> model_;
};

#endif
