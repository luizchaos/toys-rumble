#include "nw4r/snd_archive_player.h"

namespace nw4r {
namespace snd {

Sound3DActor::Sound3DActor(SoundArchivePlayer& player, Sound3DManager& manager)
    : SoundActor(player), manager_(manager), archivePlayer_(&player), userParam_(0), position_(0.0f, 0.0f, 0.0f),
      velocity_(0.0f, 0.0f, 0.0f), isPositionReset_(true) {}

Sound3DActor::~Sound3DActor() {
    ForEachSound(ClearUpdateCallback);
}

SoundStartable::StartResult Sound3DActor::SetupSound(SoundHandle* handle, u32 id, const StartInfo* info, void* arg) {
    Sound3DParam param;
    param.position = position_;
    param.velocity = velocity_;
    param.actorUserParam = userParam_;
    if (archivePlayer_ != NULL) {
        const SoundArchive& archive = archivePlayer_->GetSoundArchive();
        SoundArchive::Sound3DParam archiveParam;
        if (archive.detail_ReadSound3DParam(id, &archiveParam)) {
            param.flags = archiveParam.flags;
            param.decayRatio = archiveParam.decayRatio;
            param.dopplerFactor = archiveParam.dopplerFactor;
            switch (archiveParam.decayCurve) {
            case Sound3DParam::DECAY_CURVE_LOGARITHMIC:
                param.decayCurve = Sound3DParam::DECAY_CURVE_LOGARITHMIC;
                break;
            case Sound3DParam::DECAY_CURVE_LINEAR:
                param.decayCurve = Sound3DParam::DECAY_CURVE_LINEAR;
                break;
            default:
                param.decayCurve = Sound3DParam::DECAY_CURVE_LOGARITHMIC;
                break;
            }
        }
        param.soundUserParam = archive.GetSoundUserParam(id);
    }

    detail::BasicSound::AmbientInfo ambientInfo = {&manager_, this, &manager_, &param, sizeof(Sound3DParam)};
    StartResult result = SoundActor::detail_SetupSoundWithAmbientInfo(handle, id, info, &ambientInfo, arg);
    if (handle->detail_GetAttachedSound() != NULL) {
        handle->detail_GetAttachedSound()->SetPanCurve(PAN_CURVE_SINCOS);
    }
    return result;
}

void Sound3DActor::SetPosition(const math::VEC3& position) {
    if (!isPositionReset_) {
        math::VEC3Sub(&velocity_, &position, &position_);
    }
    position_ = position;
    isPositionReset_ = false;
}

void Sound3DActor::detail_UpdateAmbientArg(void* arg, const detail::BasicSound*) {
    Sound3DParam* param = static_cast<Sound3DParam*>(arg);
    param->position = position_;
    param->velocity = velocity_;
    param->actorUserParam = userParam_;
}

void Sound3DActor::ClearUpdateCallback(SoundHandle& handle) {
    if (handle.IsAttachedSound()) {
        handle.detail_GetAttachedSound()->ClearAmbientArgUpdateCallback();
    }
}

} // namespace snd
} // namespace nw4r
