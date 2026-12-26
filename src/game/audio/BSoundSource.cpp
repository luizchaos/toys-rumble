#include "game/audio/BSoundSource.h"
#include "game/audio/Sound.h"

#define MAX_SOUND_COUNT 4 // At the same time

BSoundSource::BSoundSource() {}

BSoundSource::~BSoundSource() {
    if (actor_) {
        actor_->StopAllSound(0);
        actor_.reset();
    }
    handle_.Stop(0);
}

inline void BSoundSource::CreateActor() {
    if (!actor_) {
        actor_.reset(new nw4r::snd::Sound3DActor(GetSoundArchivePlayer(), GetSound3DManager()));
        actor_->SetPlayableSoundCount(0, MAX_SOUND_COUNT);
    }
}

void BSoundSource::StartSE(u32 id) {
    CreateActor();
    actor_->SetPosition(position_);
    PlaySE(id, &handle_, actor_.get());
}

void BSoundSource::StopSE(float fadeTime) {
    if (actor_) {
        ::StopSE(NULL, actor_.get(), fadeTime);
    }
}

void BSoundSource::SetPosition(nw4r::math::VEC3 position) {
    if (actor_) {
        actor_->SetPosition(position);
    }
    position_ = position;
}

void BSoundSource::SetPitch(float pitch) {
    CreateActor();
    actor_->SetPitch(pitch);
}

float BSoundSource::GetPitch() const {
    return actor_ ? actor_->GetPitch() : 1.0f;
}
