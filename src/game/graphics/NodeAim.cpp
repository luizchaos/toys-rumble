#include "game/graphics/NodeAim.h"

#include "game/core/Math.h"
#include "nw4r/ut.h"
#include <math.h>

#define DEGREES(angle) ((angle) * (3.1415927f / 180.0f))

inline NodeAim::DefaultParameters::DefaultParameters() {
    pitchSpeed = DEGREES(1.0f);
    yawSpeed = DEGREES(1.0f);
    float missing = 0.9f; // After one frame
    pitchRate = 1.0f - missing;
    yawRate = 1.0f - missing;
    pitchMax = DEGREES(60.0f);
    pitchMin = DEGREES(-20.0f);
    pitchRangeMax = DEGREES(90.0f);
    pitchRangeMin = DEGREES(-80.0f);
    yawMax = DEGREES(80.0f);
    yawMin = DEGREES(-80.0f);
    yawRangeMax = DEGREES(180.0f);
    yawRangeMin = DEGREES(-180.0f);
}

NodeAim::DefaultParameters NodeAim::sDefaultParameters;

NodeAim::NodeAim() : model_(NULL), enabled_(true), parameters_(&sDefaultParameters) {}

NodeAim::~NodeAim() {
    if (parameters_ != &sDefaultParameters) {
        delete parameters_;
    }
}

bool NodeAim::Init(nw4r::g3d::ScnMdlSimple* model, nw4r::g3d::ResNode node) {
    model_ = NULL;
    if (!node.IsValid()) {
        return false;
    }

    model_ = model;
    nw4r::g3d::ResNode parent = node.GetParentNode();
    if (parent.IsValid()) {
        parentMatrix_ = parent.GetMtxID();
    } else {
        parentMatrix_ = NO_PARENT;
    }

    pitch_ = 0.0f;
    yaw_ = 0.0f;
    nw4r::math::MTX34RotXYZDeg(&transform_, node.ref().rotation.x, node.ref().rotation.y, node.ref().rotation.z);
    PSMTXTransApply(transform_, transform_, node.ref().translation.x, node.ref().translation.y,
                    node.ref().translation.z);
    return true;
}

void NodeAim::SetParameters(const Parameters& parameters) {
    if (parameters_ == &sDefaultParameters) {
        parameters_ = new Parameters(parameters);
    } else {
        *parameters_ = parameters;
    }
}

void NodeAim::Update(const nw4r::math::VEC3& target, int frames) {
    if (IsIdle()) {
        return;
    }

    nw4r::math::MTX34 transform;
    if (parentMatrix_ == NO_PARENT) {
        transform = transform_;
    } else {
        PSMTXConcat(model_->GetWldMtxArray()[parentMatrix_], transform_, transform);
    }

    nw4r::math::MTX34 inverse;
    if (PSMTXInverse(transform, inverse)) {
        nw4r::math::VEC3 local;
        nw4r::math::VEC3Transform(&local, &inverse, &target);
        Turn(local, frames);
    }
}

void NodeAim::UpdateToOrigin(const nw4r::math::MTX34& matrix, int frames) {
    if (IsIdle()) {
        return;
    }

    nw4r::math::MTX34 transform;
    nw4r::math::MTX34 complete;
    nw4r::math::MTX34 inverse;
    nw4r::math::VEC3 target;
    if (parentMatrix_ == NO_PARENT) {
        transform = transform_;
    } else {
        PSMTXConcat(model_->GetWldMtxArray()[parentMatrix_], transform_, transform);
    }
    PSMTXConcat(matrix, transform, complete);

    if (PSMTXInverse(complete, inverse)) {
        target.x = 0.0f;
        target.y = 0.0f;
        target.z = 0.0f;
        nw4r::math::VEC3Transform(&target, &inverse, &target);
        Turn(target, frames);
    }
}

// `target` is relative to the node
void NodeAim::Turn(const nw4r::math::VEC3& target, int frames) {
    float yaw = nw4r::math::Atan2Rad(target.x, target.z);
    float distance = nw4r::math::FSqrt(target.x * target.x + target.z * target.z);
    float pitch = nw4r::math::Atan2Rad(target.y, distance);
    if (enabled_ && parameters_->yawRangeMin <= yaw && yaw <= parameters_->yawRangeMax &&
        parameters_->pitchRangeMin <= pitch && pitch <= parameters_->pitchRangeMax) {
        if (parameters_->yawRangeMin <= yaw && yaw < parameters_->yawMin) {
            yaw = parameters_->yawMin;
        } else if (parameters_->yawMax <= yaw && yaw <= parameters_->yawRangeMax) {
            yaw = parameters_->yawMax;
        }
        if (parameters_->pitchRangeMin <= pitch && pitch < parameters_->pitchMin) {
            pitch = parameters_->pitchMin;
        } else if (parameters_->pitchMax <= pitch && pitch <= parameters_->pitchRangeMax) {
            pitch = parameters_->pitchMax;
        }
    } else {
        pitch = 0.0f;
        yaw = 0.0f;
    }

    float pitchMissing = pitch - pitch_;
    float pitchTurn;
    if (frames == 1) {
        pitchTurn = fabs(pitchMissing * parameters_->pitchRate);
    } else {
        pitchTurn = fabs(pitchMissing * Pow(1.0f - parameters_->pitchRate, frames) - pitchMissing);
    }
    float pitchStep = nw4r::ut::Max(pitchTurn, parameters_->pitchSpeed * frames);
    if (-pitchStep <= pitchMissing && pitchMissing <= pitchStep) {
        pitch_ = pitch;
    } else if (0.0f < pitchMissing) {
        pitch_ += pitchStep;
    } else {
        pitch_ -= pitchStep;
    }

    float yawMissing = yaw - yaw_;
    float yawTurn;
    if (frames == 1) {
        yawTurn = fabs(yawMissing * parameters_->yawRate);
    } else {
        yawTurn = fabs(yawMissing * Pow(1.0f - parameters_->yawRate, frames) - yawMissing);
    }
    float yawStep = nw4r::ut::Max(yawTurn, parameters_->yawSpeed * frames);
    if (-yawStep <= yawMissing && yawMissing <= yawStep) {
        yaw_ = yaw;
    } else if (0.0f < yawMissing) {
        yaw_ += yawStep;
    } else {
        yaw_ -= yawStep;
    }
}
