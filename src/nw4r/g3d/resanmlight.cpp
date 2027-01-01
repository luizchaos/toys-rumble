#include "nw4r/g3d_resanm.h"

namespace nw4r {
namespace g3d {

void ResAnmLight::GetAnmResult(LightAnmResult* result, float frame) const {
    const ResAnmLightData& data = ref();
    u32 flags = data.flags;
    const ResAnmScnData& scene = *GetPointer<ResAnmScnData>(data.sceneOffset);
    float position = detail::ClipFrame(scene, frame);
    result->flags = flags & (LightAnmResult::FLAG_TYPE_MASK | LightAnmResult::FLAG_ENABLE |
                             LightAnmResult::FLAG_SPECULAR | LightAnmResult::FLAG_COLOR | LightAnmResult::FLAG_ALPHA);

    bool isConstantEnable = (flags & ResAnmLightData::FLAG_CONSTANT_ENABLE) != 0;
    if (!isConstantEnable) {
        int index = static_cast<int>(math::FFloor(position));
        bool isEnabled = detail::GetResBoolAnmResult(&data.enable, index);
        if (isEnabled) {
            result->flags |= ResAnmLightData::FLAG_ENABLE;
        }
    }

    if (result->flags & ResAnmLightData::FLAG_ENABLE) {
        LightType type = static_cast<LightType>(flags & ResAnmLightData::FLAG_TYPE_MASK);
        bool hasSpecular = (flags & ResAnmLightData::FLAG_SPECULAR) != 0;
        bool hasTarget = type != LIGHTTYPE_POINT || hasSpecular;
        bool isConstantPositionX = (flags & ResAnmLightData::FLAG_CONSTANT_POSITION_X) != 0;
        bool isConstantPositionY = (flags & ResAnmLightData::FLAG_CONSTANT_POSITION_Y) != 0;
        bool isConstantPositionZ = (flags & ResAnmLightData::FLAG_CONSTANT_POSITION_Z) != 0;
        bool isConstantColor = (flags & ResAnmLightData::FLAG_CONSTANT_COLOR) != 0;
        result->position.x = detail::GetResAnmResult(&data.positionX, frame, isConstantPositionX);
        result->position.y = detail::GetResAnmResult(&data.positionY, frame, isConstantPositionY);
        result->position.z = detail::GetResAnmResult(&data.positionZ, frame, isConstantPositionZ);
        result->color = detail::GetResColorAnmResult(&data.color, position, isConstantColor);

        if (hasTarget) {
            bool isConstantTargetX = (flags & ResAnmLightData::FLAG_CONSTANT_TARGET_X) != 0;
            bool isConstantTargetY = (flags & ResAnmLightData::FLAG_CONSTANT_TARGET_Y) != 0;
            bool isConstantTargetZ = (flags & ResAnmLightData::FLAG_CONSTANT_TARGET_Z) != 0;
            result->target.x = detail::GetResAnmResult(&data.targetX, frame, isConstantTargetX);
            result->target.y = detail::GetResAnmResult(&data.targetY, frame, isConstantTargetY);
            result->target.z = detail::GetResAnmResult(&data.targetZ, frame, isConstantTargetZ);
        }

        switch (type) {
        case LIGHTTYPE_POINT: {
            bool isConstantDistance = (flags & ResAnmLightData::FLAG_CONSTANT_DISTANCE) != 0;
            bool isConstantBrightness = (flags & ResAnmLightData::FLAG_CONSTANT_BRIGHTNESS) != 0;
            result->distanceFunction = data.distanceFunction;
            result->distance = detail::GetResAnmResult(&data.distance, frame, isConstantDistance);
            result->brightness = detail::GetResAnmResult(&data.brightness, frame, isConstantBrightness);
            break;
        }
        case LIGHTTYPE_DIRECTIONAL: {
            break;
        }
        case LIGHTTYPE_SPOT: {
            bool isConstantCutoff = (flags & ResAnmLightData::FLAG_CONSTANT_CUTOFF) != 0;
            bool isConstantDistance = (flags & ResAnmLightData::FLAG_CONSTANT_DISTANCE) != 0;
            bool isConstantBrightness = (flags & ResAnmLightData::FLAG_CONSTANT_BRIGHTNESS) != 0;
            result->distanceFunction = data.distanceFunction;
            result->spotFunction = data.spotFunction;
            result->cutoff = detail::GetResAnmResult(&data.cutoff, frame, isConstantCutoff);
            result->distance = detail::GetResAnmResult(&data.distance, frame, isConstantDistance);
            result->brightness = detail::GetResAnmResult(&data.brightness, frame, isConstantBrightness);
            break;
        }
        }

        if (hasSpecular) {
            bool isConstantColor = (flags & ResAnmLightData::FLAG_CONSTANT_SPECULAR_COLOR) != 0;
            bool isConstantShininess = (flags & ResAnmLightData::FLAG_CONSTANT_SHININESS) != 0;
            result->specularColor = detail::GetResColorAnmResult(&data.specularColor, position, isConstantColor);
            result->shininess = detail::GetResAnmResult(&data.shininess, frame, isConstantShininess);
            result->specularId = data.specularId;
        }
    }
}

} // namespace g3d
} // namespace nw4r
