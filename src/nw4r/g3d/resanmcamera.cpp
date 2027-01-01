#include "nw4r/g3d_resanm.h"

namespace nw4r {
namespace g3d {

void ResAnmCamera::GetAnmResult(CameraAnmResult* result, float frame) const {
    const ResAnmCameraData& data = ref();
    u32 flags = data.flags;
    bool isConstantPositionX = (flags & ResAnmCameraData::FLAG_CONSTANT_POSITION_X) != 0;
    bool isConstantPositionY = (flags & ResAnmCameraData::FLAG_CONSTANT_POSITION_Y) != 0;
    bool isConstantPositionZ = (flags & ResAnmCameraData::FLAG_CONSTANT_POSITION_Z) != 0;
    bool isConstantAspect = (flags & ResAnmCameraData::FLAG_CONSTANT_ASPECT) != 0;
    bool isConstantNear = (flags & ResAnmCameraData::FLAG_CONSTANT_NEAR) != 0;
    bool isConstantFar = (flags & ResAnmCameraData::FLAG_CONSTANT_FAR) != 0;
    CameraType type = static_cast<CameraType>(flags & ResAnmCameraData::FLAG_TYPE_MASK);
    result->flags = flags & (CameraAnmResult::FLAG_CAMERA_TYPE_MASK | CameraAnmResult::FLAG_ANM_EXISTS);
    result->projection = data.projection;
    result->position.x = detail::GetResAnmResult(&data.positionX, frame, isConstantPositionX);
    result->position.y = detail::GetResAnmResult(&data.positionY, frame, isConstantPositionY);
    result->position.z = detail::GetResAnmResult(&data.positionZ, frame, isConstantPositionZ);
    result->aspect = detail::GetResAnmResult(&data.aspect, frame, isConstantAspect);
    result->near = detail::GetResAnmResult(&data.near, frame, isConstantNear);
    result->far = detail::GetResAnmResult(&data.far, frame, isConstantFar);

    switch (type) {
    case CAMERATYPE_ROTATE: {
        bool isConstantRotationX = (flags & ResAnmCameraData::FLAG_CONSTANT_ROTATION_X) != 0;
        bool isConstantRotationY = (flags & ResAnmCameraData::FLAG_CONSTANT_ROTATION_Y) != 0;
        bool isConstantRotationZ = (flags & ResAnmCameraData::FLAG_CONSTANT_ROTATION_Z) != 0;
        result->rotate.rotation.x = detail::GetResAnmResult(&data.rotationX, frame, isConstantRotationX);
        result->rotate.rotation.y = detail::GetResAnmResult(&data.rotationY, frame, isConstantRotationY);
        result->rotate.rotation.z = detail::GetResAnmResult(&data.rotationZ, frame, isConstantRotationZ);
        break;
    }
    case CAMERATYPE_AIM: {
        bool isConstantTargetX = (flags & ResAnmCameraData::FLAG_CONSTANT_TARGET_X) != 0;
        bool isConstantTargetY = (flags & ResAnmCameraData::FLAG_CONSTANT_TARGET_Y) != 0;
        bool isConstantTargetZ = (flags & ResAnmCameraData::FLAG_CONSTANT_TARGET_Z) != 0;
        bool isConstantTwist = (flags & ResAnmCameraData::FLAG_CONSTANT_TWIST) != 0;
        result->aim.target.x = detail::GetResAnmResult(&data.targetX, frame, isConstantTargetX);
        result->aim.target.y = detail::GetResAnmResult(&data.targetY, frame, isConstantTargetY);
        result->aim.target.z = detail::GetResAnmResult(&data.targetZ, frame, isConstantTargetZ);
        result->aim.twist = detail::GetResAnmResult(&data.twist, frame, isConstantTwist);
        break;
    }
    default: {
        break;
    }
    }

    switch (data.projection) {
    case GX_PERSPECTIVE: {
        bool isConstantFovY = (flags & ResAnmCameraData::FLAG_CONSTANT_FOV_Y) != 0;
        result->fovY = detail::GetResAnmResult(&data.fovY, frame, isConstantFovY);
        break;
    }
    case GX_ORTHOGRAPHIC: {
        bool isConstantHeight = (flags & ResAnmCameraData::FLAG_CONSTANT_HEIGHT) != 0;
        result->height = detail::GetResAnmResult(&data.height, frame, isConstantHeight);
        break;
    }
    default: {
        break;
    }
    }
}

} // namespace g3d
} // namespace nw4r
