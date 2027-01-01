#include "nw4r/snd_sound.h"
#include "nw4r/snd_thread.h"

namespace nw4r {
namespace snd {

SoundPlayer::SoundPlayer()
    : playableCount_(1), playableLimit_(0x7FFFFFFF), volume_(1.0f), lpfFrequency_(0.0f),
      outputLines_(OUTPUT_LINE_MAIN), mainOutVolume_(1.0f), biquadType_(0), biquadValue_(0.0f), mainSend_(0.0f) {
    for (int i = 0; i < REMOTE_MAX; i++) {
        remoteOutVolumes_[i] = 1.0f;
    }
    for (int i = 0; i < AUX_BUS_NUM; i++) {
        fxSends_[i] = 0.0f;
    }
}

SoundPlayer::~SoundPlayer() {
    StopAllSound(0);
}

void SoundPlayer::Update() {
    detail::SoundThread::AutoLock lock;
    for (SoundList::Iterator it = sounds_.GetBeginIter(); it != sounds_.GetEndIter();) {
        SoundList::Iterator current = it++;
        current->Update();
    }
    detail_SortPriorityList();
}

void SoundPlayer::StopAllSound(int fadeFrames) {
    detail::SoundThread::AutoLock lock;
    for (SoundList::Iterator it = sounds_.GetBeginIter(); it != sounds_.GetEndIter();) {
        SoundList::Iterator current = it++;
        current->Stop(fadeFrames);
    }
}

void SoundPlayer::PauseAllSound(bool pause, int fadeFrames) {
    detail::SoundThread::AutoLock lock;
    for (SoundList::Iterator it = sounds_.GetBeginIter(); it != sounds_.GetEndIter();) {
        SoundList::Iterator current = it++;
        current->Pause(pause, fadeFrames);
    }
}

void SoundPlayer::SetVolume(float volume) {
    if (volume < 0.0f) {
        volume = 0.0f;
    }
    volume_ = volume;
}

void SoundPlayer::SetLpfFreq(float frequency) {
    lpfFrequency_ = frequency;
}

float SoundPlayer::GetRemoteOutVolume(int remote) const {
    return remoteOutVolumes_[remote];
}

void SoundPlayer::SetFxSend(AuxBus bus, float send) {
    fxSends_[bus] = send;
}

void SoundPlayer::RemoveSoundList(detail::BasicSound* sound) {
    detail::SoundThread::AutoLock lock;
    sounds_.Erase(sound);
    sound->DetachSoundPlayer(this);
}

void SoundPlayer::InsertPriorityList(detail::BasicSound* sound) {
    detail::SoundThread::AutoLock lock;
    PriorityList::Iterator it = priorities_.GetBeginIter();
    for (; it != priorities_.GetEndIter(); ++it) {
        if (sound->CalcCurrentPlayerPriority() < it->CalcCurrentPlayerPriority()) {
            break;
        }
    }
    priorities_.Insert(it, sound);
}

void SoundPlayer::RemovePriorityList(detail::BasicSound* sound) {
    detail::SoundThread::AutoLock lock;
    priorities_.Erase(sound);
}

void SoundPlayer::detail_SortPriorityList(detail::BasicSound* sound) {
    RemovePriorityList(sound);
    InsertPriorityList(sound);
}

void SoundPlayer::detail_SortPriorityList() {
    detail::SoundThread::AutoLock lock;
    if (priorities_.GetSize() < 2) {
        return;
    }

    static PriorityList lists[detail::BasicSound::PRIORITY_MAX + 1];
    while (!priorities_.IsEmpty()) {
        detail::BasicSound& sound = priorities_.GetFront();
        priorities_.PopFront();
        lists[sound.CalcCurrentPlayerPriority()].PushBack(&sound);
    }
    for (int i = 0; i < static_cast<int>(sizeof(lists) / sizeof(lists[0])); i++) {
        while (!lists[i].IsEmpty()) {
            detail::BasicSound& sound = lists[i].GetFront();
            lists[i].PopFront();
            priorities_.PushBack(&sound);
        }
    }
}

bool SoundPlayer::detail_AppendSound(detail::BasicSound* sound) {
    detail::SoundThread::AutoLock lock;
    int priority = sound->CalcCurrentPlayerPriority();
    if (GetPlayableSoundCount() == 0) {
        return false;
    }
    while (GetPlayingSoundCount() >= GetPlayableSoundCount()) {
        detail::BasicSound* lowest = GetLowestPrioritySound();
        if (lowest == NULL) {
            return false;
        }
        if (priority < lowest->CalcCurrentPlayerPriority()) {
            return false;
        }
        lowest->Shutdown();
    }
    sounds_.PushBack(sound);
    InsertPriorityList(sound);
    sound->AttachSoundPlayer(this);
    return true;
}

void SoundPlayer::detail_RemoveSound(detail::BasicSound* sound) {
    RemovePriorityList(sound);
    RemoveSoundList(sound);
}

void SoundPlayer::SetPlayableSoundCount(int count) {
    detail::SoundThread::AutoLock lock;
    playableCount_ = ut::Clamp(count, 0, playableLimit_);
    while (GetPlayingSoundCount() > GetPlayableSoundCount()) {
        detail::BasicSound* lowest = GetLowestPrioritySound();
        lowest->Shutdown();
    }
}

void SoundPlayer::detail_SetPlayableSoundLimit(int limit) {
    playableLimit_ = limit;
}

bool SoundPlayer::detail_CanPlaySound(int priority) {
    detail::SoundThread::AutoLock lock;
    if (GetPlayableSoundCount() == 0) {
        return false;
    }
    if (GetPlayingSoundCount() >= GetPlayableSoundCount()) {
        detail::BasicSound* lowest = GetLowestPrioritySound();
        if (lowest == NULL) {
            return false;
        }
        if (priority < lowest->CalcCurrentPlayerPriority()) {
            return false;
        }
    }
    return true;
}

void SoundPlayer::detail_AppendPlayerHeap(detail::PlayerHeap* heap) {
    detail::SoundThread::AutoLock lock;
    heap->AttachSoundPlayer(this);
    heaps_.PushBack(heap);
}

detail::PlayerHeap* SoundPlayer::detail_AllocPlayerHeap(detail::BasicSound* sound) {
    detail::SoundThread::AutoLock lock;
    if (heaps_.IsEmpty()) {
        return NULL;
    }
    detail::PlayerHeap& heap = heaps_.GetFront();
    heaps_.PopFront();
    heap.AttachSound(sound);
    sound->AttachPlayerHeap(&heap);
    heap.Clear();
    return &heap;
}

void SoundPlayer::detail_FreePlayerHeap(detail::BasicSound* sound) {
    detail::SoundThread::AutoLock lock;
    detail::PlayerHeap* heap = sound->GetPlayerHeap();
    if (heap == NULL) {
        return;
    }
    heap->DetachSound(sound);
    sound->DetachPlayerHeap(heap);
    heaps_.PushBack(heap);
}

} // namespace snd
} // namespace nw4r
