#include <limits.h>

#include "nw4r/snd_archive_player.h"

namespace nw4r {
namespace snd {

SoundActor::SoundActor(SoundArchivePlayer& player) : player_(player) {
    for (int i = 0; i < PLAYER_COUNT; i++) {
        players_[i].SetPlayableSoundCount(i == 0 ? INT_MAX : 1);
    }
}

SoundActor::~SoundActor() {
    for (int i = 0; i < PLAYER_COUNT; i++) {
        players_[i].DetachSoundActorAll(this);
    }
}

void SoundActor::StopAllSound(int fadeFrames) {
    for (int i = 0; i < PLAYER_COUNT; i++) {
        players_[i].StopAllSound(fadeFrames);
    }
}

void SoundActor::SetPlayableSoundCount(int player, int count) {
    players_[player].SetPlayableSoundCount(count);
}

SoundStartable::StartResult SoundActor::SetupSound(SoundHandle* handle, u32 id, const StartInfo* info, void* arg) {
    return player_.detail_SetupSoundImpl(handle, id, NULL, this, *static_cast<bool*>(arg), info);
}

SoundStartable::StartResult SoundActor::detail_SetupSoundWithAmbientInfo(SoundHandle* handle, u32 id,
                                                                         const StartInfo* info,
                                                                         detail::BasicSound::AmbientInfo* ambientInfo,
                                                                         void* arg) {
    return player_.detail_SetupSoundImpl(handle, id, ambientInfo, this, *static_cast<bool*>(arg), info);
}

SoundStartable::StartResult SoundActor::detail_SetupSound(SoundHandle* handle, u32 id, bool hold,
                                                          const StartInfo* info) {
    return SetupSound(handle, id, info, &hold);
}

u32 SoundActor::detail_ConvertLabelStringToSoundId(const char* label) {
    return player_.detail_ConvertLabelStringToSoundId(label);
}

} // namespace snd
} // namespace nw4r
