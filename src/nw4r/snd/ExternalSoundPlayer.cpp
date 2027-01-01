#include "nw4r/snd_thread.h"

namespace nw4r {
namespace snd {
namespace detail {

ExternalSoundPlayer::ExternalSoundPlayer() : playableCount_(1) {}

ExternalSoundPlayer::~ExternalSoundPlayer() {
    for (SoundList::Iterator it = sounds_.GetBeginIter(); it != sounds_.GetEndIter();) {
        SoundList::Iterator current = it++;
        current->DetachExternalSoundPlayer(this);
    }
}

void ExternalSoundPlayer::StopAllSound(int fadeFrames) {
    for (SoundList::Iterator it = sounds_.GetBeginIter(); it != sounds_.GetEndIter();) {
        SoundList::Iterator current = it++;
        current->Stop(fadeFrames);
    }
}

void ExternalSoundPlayer::PauseAllSound(bool pause, int fadeFrames) {
    for (SoundList::Iterator it = sounds_.GetBeginIter(); it != sounds_.GetEndIter();) {
        SoundList::Iterator current = it++;
        current->Pause(pause, fadeFrames);
    }
}

void ExternalSoundPlayer::DetachSoundActorAll(SoundActor* actor) {
    for (SoundList::Iterator it = sounds_.GetBeginIter(); it != sounds_.GetEndIter();) {
        SoundList::Iterator current = it++;
        current->DetachSoundActor(actor);
    }
}

bool ExternalSoundPlayer::AppendSound(BasicSound* sound) {
    SoundThread::AutoLock lock;
    int priority = sound->CalcCurrentPlayerPriority();
    if (GetPlayableSoundCount() == 0) {
        return false;
    }
    while (GetPlayingSoundCount() >= GetPlayableSoundCount()) {
        BasicSound* lowest = GetLowestPrioritySound();
        if (lowest == NULL) {
            return false;
        }
        if (priority < lowest->CalcCurrentPlayerPriority()) {
            return false;
        }
        lowest->Shutdown();
    }
    sounds_.PushBack(sound);
    sound->AttachExternalSoundPlayer(this);
    return true;
}

void ExternalSoundPlayer::SetPlayableSoundCount(int count) {
    playableCount_ = count;
    while (GetPlayingSoundCount() > GetPlayableSoundCount()) {
        GetLowestPrioritySound()->Shutdown();
    }
}

void ExternalSoundPlayer::RemoveSound(BasicSound* sound) {
    sounds_.Erase(sound);
    sound->DetachExternalSoundPlayer(this);
}

bool ExternalSoundPlayer::detail_CanPlaySound(int priority) {
    if (GetPlayableSoundCount() == 0) {
        return false;
    }
    if (GetPlayingSoundCount() >= GetPlayableSoundCount()) {
        BasicSound* lowest = GetLowestPrioritySound();
        if (lowest == NULL) {
            return false;
        }
        if (priority < lowest->CalcCurrentPlayerPriority()) {
            return false;
        }
    }
    return true;
}

BasicSound* ExternalSoundPlayer::GetLowestPrioritySound() {
    int lowestPriority = BasicSound::PRIORITY_MAX + 1;
    BasicSound* lowest = NULL;
    for (SoundList::Iterator it = sounds_.GetBeginIter(); it != sounds_.GetEndIter(); ++it) {
        int priority = it->CalcCurrentPlayerPriority();
        if (lowestPriority > priority) {
            lowest = &*it;
            lowestPriority = priority;
        }
    }
    return lowest;
}

} // namespace detail
} // namespace snd
} // namespace nw4r
