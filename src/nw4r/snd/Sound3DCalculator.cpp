#include <math.h>

#include "nw4r/snd_sound3d.h"

namespace nw4r {
namespace snd {

// The line that goes from y1 in x1 to y0 in x0
inline float Interpolate(float x, float x1, float x0, float y1, float y0) {
    if (x1 == x0) {
        return (y1 + y0) / 2.0f;
    }
    float length = x1 - x0;
    return x * (y0 - y1) / length + (x1 * y1 - x0 * y0) / length;
}

inline void CalcPanByOutputMode(const math::VEC3& position, float stereoAngle, float interiorSize, float distance,
                                float panRange, float frontAngle, float rearAngle, float initialSurroundPan,
                                float* pan, float* surroundPan) {
    switch (detail::AxManager::GetInstance().GetOutputMode()) {
    case OUTPUT_MODE_SURROUND:
    case OUTPUT_MODE_DPL2:
        Sound3DCalculator::CalcPanDpl2(position, interiorSize, distance, panRange, frontAngle, rearAngle,
                                       initialSurroundPan, pan, surroundPan);
        break;
    case OUTPUT_MODE_STEREO:
        Sound3DCalculator::CalcPanStereo(position, interiorSize, distance, panRange, stereoAngle, pan, surroundPan);
        break;
    default:
        *pan = 0.0f;
        *surroundPan = 0.0f;
        break;
    }
}

void Sound3DCalculator::CalcVolumeAndPriority(const Sound3DManager& manager, const Sound3DListener& listener,
                                              const Sound3DParam& param, float* volume, int* priority) {
    math::VEC3 relative;
    math::VEC3Sub(&relative, &param.position, &listener.GetPosition());
    float distance = math::VEC3Len(&relative);
    float decayRatio = param.decayRatio / 256.0f;
    float maxVolumeDistance = listener.GetMaxVolumeDistance();
    float unitDistance = listener.GetUnitDistance();
    int maxPriorityReduction = manager.GetMaxPriorityReduction();
    u8 decayCurve = param.decayCurve;
    float value = 1.0f;
    if (distance > maxVolumeDistance) {
        switch (decayCurve) {
        case Sound3DParam::DECAY_CURVE_LOGARITHMIC: {
            float units = (distance - maxVolumeDistance) / unitDistance;
            value = pow(decayRatio, units);
            break;
        }
        case Sound3DParam::DECAY_CURVE_LINEAR: {
            float decay = (distance - maxVolumeDistance) / unitDistance * (1.0f - decayRatio);
            value = 1.0f - decay;
            if (value < 0.0f) {
                value = 0.0f;
            }
            break;
        }
        }
    }
    *volume = value;
    *priority = -static_cast<int>((1.0f - value) * maxPriorityReduction);
}

void Sound3DCalculator::CalcPan(const Sound3DManager& manager, const Sound3DListener& listener,
                                const Sound3DParam& param, const CalcPanParam& panParam, float* pan,
                                float* surroundPan) {
    math::VEC3 relative;
    math::VEC3Transform(&relative, &listener.GetMatrix(), &param.position);
    float distance = math::VEC3Len(&relative);
    CalcPanByOutputMode(relative, panParam.stereoAngle, listener.GetInteriorSize(), distance, manager.GetPanRange(),
                        panParam.frontAngle, panParam.rearAngle, panParam.initialSurroundPan, pan, surroundPan);
}

void Sound3DCalculator::CalcPitch(const Sound3DManager& manager, const Sound3DListener& listener,
                                              const Sound3DParam& param, float* pitch) {
    float sonicVelocity = manager.GetSonicVelocity();
    if (sonicVelocity == 0.0f) {
        *pitch = 1.0f;
        return;
    }

    math::VEC3 relative;
    math::VEC3Sub(&relative, &param.position, &listener.GetPosition());
    float distance = math::VEC3Len(&relative);
    if (distance > 0.0f) {
        relative /= distance;
    }
    float dopplerFactor = param.dopplerFactor / 32.0f;
    float sourceVelocity;
    float listenerVelocity;
    if (distance > 0.0f) {
        sourceVelocity = -math::VEC3Dot(&relative, &param.velocity);
        listenerVelocity = -math::VEC3Dot(&relative, &listener.GetVelocity());
    } else {
        sourceVelocity = -math::VEC3Len(&param.velocity);
        listenerVelocity = math::VEC3Len(&listener.GetVelocity());
    }
    sourceVelocity *= dopplerFactor;
    listenerVelocity *= dopplerFactor;

    float value;
    if (listenerVelocity > sonicVelocity) {
        value = 0.0f;
    } else if (sourceVelocity >= sonicVelocity) {
        value = 65535.0f;
    } else {
        value = (sonicVelocity - listenerVelocity) / (sonicVelocity - sourceVelocity);
    }
    *pitch = value;
}

void Sound3DCalculator::CalcBiquadFilterValue(const Sound3DManager&, const Sound3DListener& listener,
                                              const Sound3DParam& param, float* value) {
    math::VEC3 relative;
    math::VEC3Sub(&relative, &param.position, &listener.GetPosition());
    float distance = math::VEC3Len(&relative);
    float result = 0.0f;
    float maxVolumeDistance = listener.GetMaxVolumeDistance();
    float max = listener.GetUnitBiquadFilterMax();
    if (distance > maxVolumeDistance) {
        result = (distance - maxVolumeDistance) / listener.GetUnitDistance() * listener.GetUnitBiquadFilterValue();
        if (result > max) {
            result = max;
        }
    }
    *value = result;
}

void Sound3DCalculator::CalcPanDpl2(const math::VEC3& position, float interiorSize, float distance, float panRange,
                                    float frontAngle, float rearAngle, float initialSurroundPan, float* pan,
                                    float* surroundPan) {
    float angle;
    float ratio;
    CalcAngleAndDistance(position, distance, interiorSize, &angle, &ratio);

    float rearLeft = -rearAngle;
    float frontLeft = -frontAngle;
    float frontRight = frontAngle;
    float rearRight = rearAngle;
    float panValue;
    float surroundValue;
    if (angle < rearLeft) {
        panValue = Interpolate(angle, -SND_PI, rearLeft, -1.0f, 0.0f);
        surroundValue = 1.0f;
    } else if (angle < -SND_PI / 2.0f) {
        panValue = -1.0f;
        surroundValue = Interpolate(angle, rearLeft, -SND_PI / 2.0f, 0.0f, 1.0f);
    } else if (angle < frontLeft) {
        panValue = -1.0f;
        surroundValue = Interpolate(angle, -SND_PI / 2.0f, frontLeft, -1.0f, 0.0f);
    } else if (angle < frontRight) {
        panValue = Interpolate(angle, frontLeft, frontRight, 1.0f, -1.0f);
        surroundValue = -1.0f;
    } else if (angle < SND_PI / 2.0f) {
        panValue = 1.0f;
        surroundValue = Interpolate(angle, frontRight, SND_PI / 2.0f, 0.0f, -1.0f);
    } else if (angle < rearRight) {
        panValue = 1.0f;
        surroundValue = Interpolate(angle, SND_PI / 2.0f, rearRight, 1.0f, 0.0f);
    } else {
        panValue = Interpolate(angle, rearRight, SND_PI, 0.0f, 1.0f);
        surroundValue = 1.0f;
    }

    float center = (cosf(frontAngle) + cosf(rearAngle)) / 2.0f;
    float centerSurroundPan = center / (center + -cosf(rearAngle));
    panValue *= panRange;
    surroundValue *= panRange;
    *pan = panValue * ratio;
    *surroundPan = initialSurroundPan + (1.0f + (surroundValue * ratio + centerSurroundPan * (1.0f - ratio)));
}

void Sound3DCalculator::CalcPanStereo(const math::VEC3& position, float interiorSize, float distance, float panRange,
                                      float speakerAngle, float* pan, float* surroundPan) {
    float angle;
    float ratio;
    CalcAngleAndDistance(position, distance, interiorSize, &angle, &ratio);

    float rearLeft = -SND_PI + speakerAngle;
    float frontLeft = -speakerAngle;
    float frontRight = speakerAngle;
    float rearRight = SND_PI - speakerAngle;
    float panValue;
    if (angle < rearLeft) {
        panValue = Interpolate(angle, -SND_PI, rearLeft, -1.0f, 0.0f);
    } else if (angle < frontLeft) {
        panValue = -1.0f;
    } else if (angle < frontRight) {
        panValue = Interpolate(angle, frontLeft, frontRight, 1.0f, -1.0f);
    } else if (angle < rearRight) {
        panValue = 1.0f;
    } else {
        panValue = Interpolate(angle, rearRight, SND_PI, 0.0f, 1.0f);
    }
    panValue *= panRange;
    *pan = panValue * ratio;
    *surroundPan = 0.0f;
}

// The ratio is 1 when the sound is out of the interior
void Sound3DCalculator::CalcAngleAndDistance(const math::VEC3& position, float distance, float interiorSize,
                                             float* angle, float* ratio) {
    math::VEC3 inner;
    if (0.0f == distance) {
        inner.z = 0.0f;
        inner.y = 0.0f;
        inner.x = 0.0f;
    } else {
        math::VEC3 horizontal(position.x, 0.0f, position.z);
        float horizontalDistance = math::VEC3Len(&horizontal);
        if (horizontalDistance > interiorSize) {
            horizontal.x *= interiorSize / horizontalDistance;
            horizontal.z *= interiorSize / horizontalDistance;
        }
        float scale = math::VEC3Len(&horizontal);
        inner.x = position.x * scale / distance;
        inner.y = 0.0f;
        inner.z = position.z * scale / distance;
    }
    *angle = atan2(inner.x, -inner.z);
    *ratio = math::VEC3Len(&inner) / interiorSize;
}

} // namespace snd
} // namespace nw4r
