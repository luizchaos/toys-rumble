#ifndef NW4R_SND_SOUND3D_H
#define NW4R_SND_SOUND3D_H

#include "nw4r/snd.h"

// How the distance and the direction change a sound

#define SND_PI 3.1415927f

namespace nw4r {
namespace snd {

class Sound3DCalculator {
public:
    // The angles of the speakers, from the front
    struct CalcPanParam {
        CalcPanParam()
            : stereoAngle(SND_PI / 4.0f), frontAngle(SND_PI / 6.0f), rearAngle(2.0f * SND_PI / 3.0f),
              initialSurroundPan(0.0f) {}

        float stereoAngle;
        float frontAngle;
        float rearAngle;
        float initialSurroundPan;
    };

    static void CalcVolumeAndPriority(const Sound3DManager& manager, const Sound3DListener& listener,
                                      const Sound3DParam& param, float* volume, int* priority);
    static void CalcPan(const Sound3DManager& manager, const Sound3DListener& listener, const Sound3DParam& param,
                        const CalcPanParam& panParam, float* pan, float* surroundPan);
    static void CalcPitch(const Sound3DManager& manager, const Sound3DListener& listener, const Sound3DParam& param,
                          float* pitch);
    static void CalcBiquadFilterValue(const Sound3DManager& manager, const Sound3DListener& listener,
                                      const Sound3DParam& param, float* value);
    static void CalcPanDpl2(const math::VEC3& position, float interiorSize, float distance, float panRange,
                            float frontAngle, float rearAngle, float initialSurroundPan, float* pan,
                            float* surroundPan);
    static void CalcPanStereo(const math::VEC3& position, float interiorSize, float distance, float panRange,
                              float speakerAngle, float* pan, float* surroundPan);
    static void CalcAngleAndDistance(const math::VEC3& position, float distance, float interiorSize, float* angle,
                                     float* ratio);
};

class Sound3DEngine {
public:
    enum UpdateFlag {
        UPDATE_VOLUME = 1 << 0,
        UPDATE_PAN = 1 << 1,
        UPDATE_SURROUND_PAN = 1 << 2,
        UPDATE_PRIORITY = 1 << 3,
        UPDATE_PITCH = 1 << 4,
        UPDATE_BIQUAD_FILTER = 1 << 5,
        UPDATE_START_PRIORITY = 1 << 24,
    };

    Sound3DEngine();
    virtual ~Sound3DEngine() {}

    virtual void UpdateAmbientParam(const Sound3DManager* manager, const Sound3DParam* param, u32 id, int outCount,
                                    detail::SoundAmbientParam* ambientParam);
    virtual int GetAmbientPriority(const Sound3DManager* manager, const Sound3DParam* param, u32 id);
    virtual int GetRequiredVoiceOutCount(const Sound3DManager* manager, const Sound3DParam* param, u32 id);

protected:
    virtual void UpdateAmbientParam(const Sound3DManager* manager, const Sound3DParam* param, u32 id, u32 flags,
                                    detail::SoundAmbientParam* ambientParam);

private:
    Sound3DCalculator::CalcPanParam panParam_;
};

} // namespace snd
} // namespace nw4r

#endif
