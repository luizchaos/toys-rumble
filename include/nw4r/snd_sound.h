#ifndef NW4R_SND_SOUND_H
#define NW4R_SND_SOUND_H

#include "nw4r/snd_voice.h"
#include "revolution/os/OSMutex.h"

// What plays the sounds, and the memory for them

namespace nw4r {
namespace snd {

// Where a sound can put what it reads from the disc
class SoundMemoryAllocatable {
public:
    virtual ~SoundMemoryAllocatable() {}
    virtual void* Alloc(u32 size) = 0;
};

namespace detail {

struct PlayerParamSet {
    PlayerParamSet() { Init(); }

    void Init();

    float volume;
    float pitch;
    float pan;
    float surroundPan;
    float lpfFrequency;
    float biquadValue;
    u8 biquadType;
    u8 remoteFilter;
    int outputLines;
    float mainOutVolume;
    float mainSend;
    PanMode panMode;
    PanCurve panCurve;
    float fxSends[AUX_BUS_NUM];
    float remoteOutVolumes[REMOTE_MAX];
    VoiceOutParam outs[REMOTE_MAX];
};

// The base of what plays a music, a sound effect or a stream
class BasicPlayer {
public:
    BasicPlayer();

    virtual ~BasicPlayer() {}
    virtual bool Start() = 0;
    virtual void Stop() = 0;
    virtual void Pause(bool pause) = 0;
    virtual bool IsActive() const = 0;
    virtual bool IsStarted() const = 0;
    virtual bool IsPause() const = 0;

    void InitParam();
    u32 GetId() const { return id_; }
    void SetId(u32 id) { id_ = id; }

    float GetVolume() const { return params_.volume; }
    void SetVolume(float volume) { params_.volume = volume; }
    float GetPitch() const { return params_.pitch; }
    void SetPitch(float pitch) { params_.pitch = pitch; }
    float GetPan() const { return params_.pan; }
    void SetPan(float pan) { params_.pan = pan; }
    float GetSurroundPan() const { return params_.surroundPan; }
    void SetSurroundPan(float pan) { params_.surroundPan = pan; }
    float GetLpfFreq() const { return params_.lpfFrequency; }
    void SetLpfFreq(float frequency) { params_.lpfFrequency = frequency; }
    int GetOutputLine() const { return params_.outputLines; }
    void SetOutputLine(int lines) { params_.outputLines = lines; }
    float GetMainOutVolume() const { return params_.mainOutVolume; }
    void SetMainOutVolume(float volume) { params_.mainOutVolume = volume; }
    float GetMainSend() const { return params_.mainSend; }
    void SetMainSend(float send) { params_.mainSend = send; }
    PanMode GetPanMode() const { return params_.panMode; }
    void SetPanMode(PanMode mode) { params_.panMode = mode; }
    PanCurve GetPanCurve() const { return params_.panCurve; }
    void SetPanCurve(PanCurve curve) { params_.panCurve = curve; }
    int GetBiquadType() const { return params_.biquadType; }
    float GetBiquadValue() const { return params_.biquadValue; }
    void SetBiquadFilter(int type, float value);
    int GetRemoteFilter() const { return params_.remoteFilter; }
    void SetRemoteFilter(int filter);
    float GetFxSend(AuxBus bus) const;
    void SetFxSend(AuxBus bus, float send);
    float GetRemoteOutVolume(int remote) const;
    void SetRemoteOutVolume(int remote, float volume);
    const VoiceOutParam& GetVoiceOutParam(int out) const { return params_.outs[out]; }
    void SetVoiceOutParam(int out, const VoiceOutParam& param) { params_.outs[out] = param; }

private:
    PlayerParamSet params_;
    u32 id_;
};

// Memory of a SoundPlayer for the data of a sound
class PlayerHeap : public SoundMemoryAllocatable {
public:
    PlayerHeap();
    virtual ~PlayerHeap();
    virtual void* Alloc(u32 size);

    bool Create(void* memory, u32 size);
    void Destroy();
    void Clear();
    u32 GetFreeSize() const;
    void AttachSound(BasicSound* sound);
    void DetachSound(BasicSound* sound);
    void AttachSoundPlayer(SoundPlayer* player) { player_ = player; }

private:
    BasicSound* sound_;
    SoundPlayer* player_;
    void* start_;
    void* end_;
    void* next_;

public:
    ut::LinkListNode node;
};

// Creates the sounds of a type. When there is no place, the one with the lowest priority stops.
template <typename TSound> class SoundInstanceManager {
public:
    SoundInstanceManager() { OSInitMutex(&mutex_); }

    u32 Create(void* memory, u32 size) {
        ut::AutoMutexLock lock(mutex_);
        return pool_.Create(memory, size);
    }
    void Destroy(void* memory, u32 size) {
        ut::AutoMutexLock lock(mutex_);
        pool_.Destroy(memory, size);
    }

    TSound* Alloc(int priority, int ambientPriority) {
        int newPriority = ut::Clamp(priority + ambientPriority, static_cast<int>(TSound::PRIORITY_MIN),
                                    static_cast<int>(TSound::PRIORITY_MAX));
        ut::AutoMutexLock lock(mutex_);
        TSound* sound = NULL;
        while (sound == NULL) {
            if (void* memory = pool_.Alloc()) {
                sound = new (memory) TSound(this, priority, ambientPriority);
                continue;
            }
            TSound* lowest = GetLowestPrioritySound();
            if (lowest == NULL) {
                return NULL;
            }
            if (newPriority < lowest->CalcCurrentPlayerPriority()) {
                return NULL;
            }
            OSUnlockMutex(&mutex_);
            lowest->Stop(0);
            OSLockMutex(&mutex_);
        }
        InsertPriorityList(sound, newPriority);
        return sound;
    }
    void Free(TSound* sound) {
        ut::AutoMutexLock lock(mutex_);
        if (sounds_.IsEmpty()) {
            return;
        }
        RemovePriorityList(sound);
        sound->~TSound();
        pool_.Free(sound);
    }

    u32 GetActiveCount() const { return sounds_.GetSize(); }
    TSound* GetLowestPrioritySound() {
        if (sounds_.IsEmpty()) {
            return NULL;
        }
        return &sounds_.GetFront();
    }
    void UpdatePriority(TSound* sound, int priority) {
        ut::AutoMutexLock lock(mutex_);
        RemovePriorityList(sound);
        InsertPriorityList(sound, priority);
    }
    void SortPriorityList() {
        const int count = TSound::PRIORITY_MAX + 1;
        if (sounds_.GetSize() < 2) {
            return;
        }
        ut::AutoMutexLock lock(mutex_);
        typename TSound::PriorityList lists[count];
        while (!sounds_.IsEmpty()) {
            TSound& sound = sounds_.GetFront();
            sounds_.PopFront();
            lists[sound.CalcCurrentPlayerPriority()].PushBack(&sound);
        }
        for (int i = 0; i < count; i++) {
            while (!lists[i].IsEmpty()) {
                TSound& sound = lists[i].GetFront();
                lists[i].PopFront();
                sounds_.PushBack(&sound);
            }
        }
    }

private:
    void InsertPriorityList(TSound* sound, int priority) {
        typename TSound::PriorityList::Iterator it = sounds_.GetBeginIter();
        for (; it != sounds_.GetEndIter(); ++it) {
            if (priority < it->CalcCurrentPlayerPriority()) {
                break;
            }
        }
        sounds_.Insert(it, sound);
    }
    void RemovePriorityList(TSound* sound) { sounds_.Erase(sound); }

    MemoryPool<TSound> pool_;
    typename TSound::PriorityList sounds_;
    OSMutex mutex_;
};

} // namespace detail
} // namespace snd
} // namespace nw4r

#endif
