#ifndef NW4R_SND_WAVESOUND_H
#define NW4R_SND_WAVESOUND_H

#include "nw4r/snd_files.h"
#include "nw4r/snd_sound.h"
#include "nw4r/snd_thread.h"

// The sound effects: each one plays a single wave

namespace nw4r {
namespace snd {

class WaveSoundHandle;

struct WsdDataInfo {
    bool isLoop;
    int sampleRate;
    u32 loopStart;
    u32 loopEnd;
};

namespace detail {

class WsdPlayer : public BasicPlayer, public DisposeCallback, public SoundThread::PlayerCallback {
public:
    enum { PRIORITY_DEFAULT = 64 };

    enum StartOffsetType {
        START_OFFSET_TYPE_SAMPLE,
        START_OFFSET_TYPE_MILLISEC,
    };

    // Finds the wave of a sound in the archive
    class WsdCallback {
    public:
        virtual ~WsdCallback() {}
        virtual bool GetWaveSoundData(WaveSoundInfo* info, WaveSoundNoteInfo* noteInfo, WaveInfo* wave,
                                      const void* file, int index, int noteIndex, u32 arg) const = 0;
    };

    WsdPlayer();

    virtual bool Start();
    virtual void Stop();
    virtual void Pause(bool pause);
    virtual bool IsActive() const { return isActive_ != false; }
    virtual bool IsStarted() const { return isStarted_ != false; }
    virtual bool IsPause() const { return isPaused_ != false; }
    virtual void InvalidateData(const void* start, const void* end);
    virtual void InvalidateWaveData(const void*, const void*) {}
    virtual void OnUpdateFrameSoundThread() { Update(); }
    virtual void OnShutdownSoundThread() { Stop(); }

    bool Prepare(const void* file, int index, StartOffsetType startType, int startOffset, int outCount,
                 const WsdCallback* callback, u32 callbackArg);

    float GetPanRange() const { return panRange_; }
    int GetVoiceOutCount() const { return outCount_; }
    int GetChannelPriority() const { return priority_; }
    void SetChannelPriority(int priority);
    void SetReleasePriorityFix(bool fix);
    const void* GetWsdDataAddress() const { return file_; }
    bool IsChannelActive() const { return channel_ != NULL && channel_->IsActive(); }
    bool ReadWsdDataInfo(WsdDataInfo* info) const;
    u32 GetPlaySamplePosition() const;

private:
    static void ChannelCallbackFunc(Channel* channel, Channel::ChannelCallbackStatus status, u32 arg);

    void InitParam(int outCount, const WsdCallback* callback, u32 callbackArg);
    void Update();
    bool StartChannel(const WsdCallback* callback, u32 callbackArg);
    void UpdateChannel();
    void CloseChannel();
    void FinishPlayer();

    bool isActive_;
    bool isStarted_;
    bool isPaused_;
    bool isWavePlaying_;
    bool isReleasePriorityFixed_;
    float panRange_;
    int outCount_;
    u8 priority_;
    const WsdCallback* callback_;
    u32 callbackArg_;
    const void* file_;
    int index_;
    StartOffsetType startType_;
    int startOffset_;
    LfoParam lfo_;
    WaveSoundInfo info_;
    Channel* channel_;
};

class WaveSound : public BasicSound {
    friend class nw4r::snd::WaveSoundHandle;

public:
    typedef ut::LinkList<WaveSound, 0xF0> PriorityList;

    WaveSound(SoundInstanceManager<WaveSound>* manager, int priority, int ambientPriority);

    virtual const ut::detail::RuntimeTypeInfo* GetRuntimeTypeInfo() const { return &typeInfo; }
    virtual ~WaveSound() {}
    virtual void Shutdown();
    virtual bool IsPrepared() const { return isPrepared_; }
    virtual bool IsAttachedTempSpecialHandle();
    virtual void DetachTempSpecialHandle();
    virtual BasicPlayer& GetBasicPlayer() { return wsdPlayer_; }
    virtual const BasicPlayer& GetBasicPlayer() const { return wsdPlayer_; }
    virtual void OnUpdatePlayerPriority();

    bool Prepare(const void* file, s32 index, WsdPlayer::StartOffsetType startType, s32 startOffset,
                 const WsdPlayer::WsdCallback* callback, u32 callbackArg);
    void SetChannelPriority(int priority);
    void SetReleasePriorityFix(bool fix);
    u32 GetPlaySamplePosition() const { return wsdPlayer_.GetPlaySamplePosition(); }

    static ut::detail::RuntimeTypeInfo typeInfo;

private:
    WsdPlayer wsdPlayer_;
    WaveSoundHandle* tempSpecialHandle_;
    SoundInstanceManager<WaveSound>* manager_;
    bool isPrepared_;
};

} // namespace detail

// A handle with what only a sound effect can do
class WaveSoundHandle : private ut::NonCopyable {
public:
    explicit WaveSoundHandle(SoundHandle* handle);
    ~WaveSoundHandle() { DetachSound(); }

    void DetachSound();
    bool IsAttachedSound() const { return sound_ != NULL; }

private:
    detail::WaveSound* sound_;
};

} // namespace snd
} // namespace nw4r

#endif
