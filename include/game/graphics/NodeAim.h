#ifndef GAME_GRAPHICS_NODEAIM_H
#define GAME_GRAPHICS_NODEAIM_H

#include "nw4r/g3d.h"
#include "nw4r/math.h"

// Turns a node of a model, little by little, to look at a point. It only gets the angles.
class NodeAim {
public:
    // Angles in radians
    struct Parameters {
        // A turn takes the fastest of these: an angle for each frame, and a part of what is missing
        float pitchSpeed;
        float yawSpeed;
        float pitchRate;
        float yawRate;

        // The node stops here
        float pitchMax;
        float pitchMin;
        // Past these, the node gives up and looks forward again
        float pitchRangeMax;
        float pitchRangeMin;

        float yawMax;
        float yawMin;
        float yawRangeMax;
        float yawRangeMin;
    };

    NodeAim();
    ~NodeAim();

    bool Init(nw4r::g3d::ScnMdlSimple* model, nw4r::g3d::ResNode node);
    void SetParameters(const Parameters& parameters);
    const Parameters& GetParameters() const { return *parameters_; }

    // `target` is in the same space as the matrices of the model
    void Update(const nw4r::math::VEC3& target, int frames);
    // Looks at the origin of the space that `matrix` leads to, such as the camera
    void UpdateToOrigin(const nw4r::math::MTX34& matrix, int frames);

    void SetEnabled(bool enabled) { enabled_ = enabled; }

    nw4r::g3d::ScnMdlSimple* GetModel() const { return model_; }
    const nw4r::math::MTX34& GetTransform() const { return transform_; }

    float GetYaw() const { return yaw_; }
    float GetPitch() const { return pitch_; }
    void SetYaw(float yaw) { yaw_ = yaw; }
    void SetPitch(float pitch) { pitch_ = pitch; }

private:
    static const u32 NO_PARENT = 0xFFFFFFFF;

    // Without model, or already looking forward with nothing to look at
    bool IsIdle() const {
        bool idle = true;
        if (model_ != NULL) {
            bool atRest = !enabled_ && 0.0f == yaw_ && 0.0f == pitch_;
            if (!atRest) {
                idle = false;
            }
        }
        return idle;
    }

    void Turn(const nw4r::math::VEC3& target, int frames);

    struct DefaultParameters : Parameters {
        DefaultParameters();
    };

    static DefaultParameters sDefaultParameters;

    nw4r::g3d::ScnMdlSimple* model_;
    u32 parentMatrix_;
    nw4r::math::MTX34 transform_; // From the node to its parent, without animation
    float yaw_;
    float pitch_;
    bool enabled_; // When false, the node goes back to look forward
    Parameters* parameters_;
};

#endif
