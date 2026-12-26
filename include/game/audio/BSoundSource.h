#ifndef GAME_AUDIO_BSOUNDSOURCE_H
#define GAME_AUDIO_BSOUNDSOURCE_H

#include "nw4r/math.h"
#include "nw4r/snd.h"
#include <memory>

// Plays sound effects at a point of the scene
class BSoundSource {
public:
    BSoundSource();

    void StartSE(u32 id);
    void StopSE(float fadeTime);
    void SetPosition(nw4r::math::VEC3 position);
    void SetPitch(float pitch);
    float GetPitch() const;

protected:
    void CreateActor(); // Only for a source that makes a sound

    nw4r::snd::SoundHandle handle_;
    std::tr1::shared_ptr<nw4r::snd::Sound3DActor> actor_;
    nw4r::math::VEC3 position_;

public:
    virtual ~BSoundSource();
};

#endif
