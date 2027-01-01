#ifndef NW4R_SND_H
#define NW4R_SND_H

#include "nw4r/math.h"
#include "nw4r/ut.h"
#include "revolution/ai.h"
#include "revolution/ax.h"
#include "revolution/axfx.h"
#include "revolution/mem.h"
#include "revolution/wpad.h"

namespace nw4r {
namespace snd {

enum OutputMode {
    OUTPUT_MODE_STEREO,
    OUTPUT_MODE_SURROUND,
    OUTPUT_MODE_DPL2, // Dolby Pro Logic II
    OUTPUT_MODE_MONO,
};

enum SampleFormat {
    SAMPLE_FORMAT_PCM_S32,
    SAMPLE_FORMAT_PCM_S16,
    SAMPLE_FORMAT_PCM_S8,
    SAMPLE_FORMAT_DSP_ADPCM,
};

enum DebugWarningFlag {
    DEBUG_WARNING_NOT_ENOUGH_INSTANCE, // All the others
    DEBUG_WARNING_NOT_ENOUGH_SEQSOUND,
    DEBUG_WARNING_NOT_ENOUGH_STRMSOUND,
    DEBUG_WARNING_NOT_ENOUGH_WAVESOUND,
    DEBUG_WARNING_NOT_ENOUGH_SEQTRACK,
    DEBUG_WARNING_NOT_ENOUGH_STRMCHANNEL,
};

// The three places where the voices can have effects
enum AuxBus {
    AUX_A,
    AUX_B,
    AUX_C,
    AUX_BUS_NUM,
};

// How to place a sound of two channels
enum PanMode {
    PAN_MODE_DUAL, // Each channel has its own position
    PAN_MODE_BALANCE,
};

// How the volume changes from one side to the other. 0DB: full volume in the center.
enum PanCurve {
    PAN_CURVE_SQRT,
    PAN_CURVE_SQRT_0DB,
    PAN_CURVE_SQRT_0DB_CLAMP,
    PAN_CURVE_SINCOS,
    PAN_CURVE_SINCOS_0DB,
    PAN_CURVE_SINCOS_0DB_CLAMP,
    PAN_CURVE_LINEAR,
    PAN_CURVE_LINEAR_0DB,
    PAN_CURVE_LINEAR_0DB_CLAMP,
};

enum OutputLineFlag {
    OUTPUT_LINE_MAIN = 1 << 0,
    OUTPUT_LINE_REMOTE = 1 << 1,
};

enum {
    CHANNEL_MAX = 2,
    REMOTE_MAX = 4,
};

// Changes one of the outputs of a voice
struct VoiceOutParam {
    VoiceOutParam() : volume(1.0f), pitch(1.0f), pan(0.0f), surroundPan(0.0f), fxSend(0.0f), lpf(0.0f) {}

    float volume;
    float pitch;
    float pan;
    float surroundPan;
    float fxSend;
    float lpf;
};

// An effect for all the sounds
class FxBase : private ut::NonCopyable {
public:
    virtual ~FxBase() {}
    virtual bool StartUp() { return true; }
    virtual void Shutdown() {}
    virtual void UpdateBuffer(int, void**, u32, SampleFormat, float, OutputMode) {}
    virtual void OnChangeOutputMode();

public:
    ut::LinkListNode node;
};

void Debug_SetWarningFlag(DebugWarningFlag flag, bool enable);

namespace detail {

class BiquadFilterCallback;
class BiquadFilterLpf;
class BiquadFilterHpf;
class BiquadFilterBpf512;
class BiquadFilterBpf1024;
class BiquadFilterBpf2048;

// A value that goes to another one along some frames
template <typename TValue, typename TTime> class MoveValue {
public:
    MoveValue() : origin_(TValue()), target_(TValue()), duration_(TTime()), counter_(TTime()) {}

    void InitValue(TValue value) {
        origin_ = value;
        target_ = value;
        duration_ = 0;
        counter_ = 0;
    }
    bool IsFinished() const { return counter_ >= duration_; }
    TValue GetValue() const {
        if (IsFinished()) {
            return target_;
        }
        return origin_ + counter_ * (target_ - origin_) / duration_;
    }
    TTime GetRemainingTime() const { return IsFinished() ? 0 : duration_ - counter_; }
    void Update() {
        if (counter_ < duration_) {
            counter_++;
        }
    }
    void SetTarget(TValue target, TTime duration) {
        origin_ = GetValue();
        target_ = target;
        duration_ = duration;
        counter_ = 0;
    }

private:
    TValue origin_;
    TValue target_;
    TTime duration_;
    TTime counter_;
};

// The sound of the console: the volume, the effects and what to call in each frame of AX
class AxManager {
public:
    struct CallbackListNode {
        ut::LinkListNode node;
        AXFrameCallback callback;
    };
    typedef ut::LinkList<CallbackListNode, 0> CallbackList;
    typedef ut::LinkList<FxBase, 4> FxList;

    static AxManager& GetInstance();

    void Init();
    void Shutdown();
    void Update();
    void PrepareReset();
    bool CheckInit() { return isInitialized_; }
    bool IsResetReady() const { return resetCounter_ == 0; }

    float GetOutputVolume() const;
    void* GetZeroBufferAddress(); // A buffer of silence
    void RegisterCallback(CallbackListNode* node, AXFrameCallback callback);
    void UnregisterCallback(CallbackListNode* node);
    void SetOutputMode(OutputMode mode);
    OutputMode GetOutputMode();
    float GetMasterVolume() const { return masterVolume_.GetValue(); }
    void SetMasterVolume(float volume, int frames);

    bool AppendEffect(AuxBus bus, FxBase* effect);
    void ClearEffect(AuxBus bus, int fadeFrames);
    void ShutdownEffect(AuxBus bus);
    FxList& GetEffectList(AuxBus bus) { return effects_[bus]; }

    const BiquadFilterCallback* GetBiquadFilterCallback(int type) { return sFilters[static_cast<u8>(type)]; }
    void SetBiquadFilterCallback(int type, const BiquadFilterCallback* callback);

private:
    enum {
        ZERO_BUFFER_SIZE = 256,
        FILTER_MAX = 128,
    };

    AxManager();

    static void AxCallbackFunc();
    static void AuxCallbackFunc(void* channels, void* context);
    static void AiDmaCallbackFunc();

    OutputMode outputMode_;
    void* zeroBuffer_;
    CallbackList callbacks_;
    AXFrameCallback oldCallback_;
    bool isInitialized_;
    bool isVoicePriorityUpdated_;
    MoveValue<float, int> masterVolume_;
    MoveValue<float, int> mainVolume_;
    MoveValue<float, int> resetVolume_;
    AIDCallback oldDmaCallback_;
    volatile s32 resetCounter_;
    MoveValue<float, int> fadeVolumes_[AUX_BUS_NUM];
    MoveValue<float, int> userVolumes_[AUX_BUS_NUM];
    FxList effects_[AUX_BUS_NUM];
    AXAuxCallback oldAuxCallbacks_[AUX_BUS_NUM];
    void* oldAuxContexts_[AUX_BUS_NUM];
    u8 auxWaitFrames_[AUX_BUS_NUM];
    u32 effectTicks_[AUX_BUS_NUM]; // How long the effects took

    static u8 sZeroBuffer[ZERO_BUFFER_SIZE];
    static const BiquadFilterCallback* sFilters[FILTER_MAX];
    static BiquadFilterLpf sFilterLpf;
    static BiquadFilterHpf sFilterHpf;
    static BiquadFilterBpf512 sFilterBpf512;
    static BiquadFilterBpf1024 sFilterBpf1024;
    static BiquadFilterBpf2048 sFilterBpf2048;
};

// A sound that is playing
class BasicSound {
public:
    static const u32 INVALID_ID = 0xFFFFFFFF;

    virtual ~BasicSound();

    void Stop(int fadeFrames);
    void Pause(bool pause, int fadeFrames);
    void FadeIn(int frames);
    void SetVolume(float volume, int frames);

    u32 GetId() const { return id_; }

    class AmbientArgUpdateCallback {
    public:
        virtual ~AmbientArgUpdateCallback() {}
        virtual void detail_UpdateAmbientArg(void* arg, const BasicSound* sound) = 0;
    };

private:
    u8 unknown04_[0x98];
    u32 id_;
};

struct SoundActorParam {
    float volume;
    float pitch;
    float pan;
};

class ExternalSoundPlayer {
private:
    u32 sounds_[3]; // A ut::LinkList<BasicSound, 0xD8>
    int playableCount_;
};

// Has to stop to use some data that will be freed
class DisposeCallback {
public:
    ut::LinkListNode node;

    virtual ~DisposeCallback() {}
    virtual void InvalidateData(const void* start, const void* end) = 0;
    virtual void InvalidateWaveData(const void* start, const void* end) = 0;
};

} // namespace detail

class SoundSystem {
public:
    struct SoundSystemParam {
        SoundSystemParam()
            : soundThreadPriority(4), soundThreadStackSize(0x4000), dvdThreadPriority(3), dvdThreadStackSize(0x4000) {}

        int soundThreadPriority;
        u32 soundThreadStackSize;
        int dvdThreadPriority;
        u32 dvdThreadStackSize;
    };

    static u32 GetRequiredMemSize(const SoundSystemParam& param);
    static void InitSoundSystem(const SoundSystemParam& param, void* memory, u32 size);
    static void ShutdownSoundSystem();
    static bool IsInitializedSoundSystem();
    static void WaitForResetReady();

    static void PrepareReset() { detail::AxManager::GetInstance().PrepareReset(); }
    static OutputMode GetOutputMode() { return detail::AxManager::GetInstance().GetOutputMode(); }
    static void SetOutputMode(OutputMode mode) { detail::AxManager::GetInstance().SetOutputMode(mode); }
};

// Controls the sound that started with it, until the sound ends
class SoundHandle : private ut::NonCopyable {
public:
    SoundHandle() : sound_(NULL) {}
    ~SoundHandle() { DetachSound(); }

    void DetachSound();

    bool IsAttachedSound() const { return sound_ != NULL; }
    u32 GetId() const { return IsAttachedSound() ? sound_->GetId() : detail::BasicSound::INVALID_ID; }

    void Stop(int fadeFrames) {
        if (IsAttachedSound()) {
            sound_->Stop(fadeFrames);
        }
    }
    void Pause(bool pause, int fadeFrames) {
        if (IsAttachedSound()) {
            sound_->Pause(pause, fadeFrames);
        }
    }
    void FadeIn(int frames) {
        if (IsAttachedSound()) {
            sound_->FadeIn(frames);
        }
    }
    void SetVolume(float volume, int frames) {
        if (IsAttachedSound()) {
            sound_->SetVolume(volume, frames);
        }
    }

private:
    detail::BasicSound* sound_;
};

// What can start a sound
class SoundStartable {
public:
    enum StartResult {
        START_SUCCESS,
    };

    struct StartInfo;

    virtual ~SoundStartable() {}

    virtual StartResult detail_SetupSound(SoundHandle* handle, u32 id, bool hold, const StartInfo* info) = 0;
    virtual u32 detail_ConvertLabelStringToSoundId(const char* label) = 0;

    StartResult detail_StartSound(SoundHandle* handle, u32 id, const StartInfo* info);

    bool StartSound(SoundHandle* handle, u32 id) { return detail_StartSound(handle, id, NULL) == START_SUCCESS; }
};

// The sounds of the game, in a .brsar file
class SoundArchive {
public:
    virtual ~SoundArchive();

    u32 ConvertLabelStringToSoundId(const char* label) const;
    u32 GetSoundUserParam(u32 id) const; // A number of the game

private:
    u8 unknown04_[0x104];
};

// The whole file in memory
class MemorySoundArchive : public SoundArchive {
public:
    MemorySoundArchive();
    virtual ~MemorySoundArchive();

    bool Setup(const void* file);

private:
    u8 unknown108_[0x48];
};

// Sounds that share a volume. The archive says which ones.
class SoundPlayer {
public:
    void PauseAllSound(bool pause, int fadeFrames);
};

class SoundArchivePlayer : public detail::DisposeCallback, public SoundStartable {
public:
    SoundArchivePlayer();
    virtual ~SoundArchivePlayer();

    virtual void InvalidateData(const void* start, const void* end);
    virtual void InvalidateWaveData(const void* start, const void* end);
    virtual StartResult detail_SetupSound(SoundHandle* handle, u32 id, bool hold, const StartInfo* info);
    virtual u32 detail_ConvertLabelStringToSoundId(const char* label);

    u32 GetRequiredMemSize(const SoundArchive* archive);
    u32 GetRequiredStrmBufferSize(const SoundArchive* archive);
    bool Setup(const SoundArchive* archive, void* memory, u32 size, void* streamBuffer, u32 streamBufferSize);
    void Shutdown();
    void Update();

    const SoundArchive& GetSoundArchive() const;
    u32 GetSoundPlayerCount() const { return playerCount_; }
    SoundPlayer& GetSoundPlayer(u32 id);

private:
    const SoundArchive* archive_;
    u8 unknown14_[0x28];
    u32 playerCount_;
    u8 unknown40_[0xAC];
};

// A group of sounds, like all the sounds of a character
class SoundActor : public SoundStartable {
public:
    explicit SoundActor(SoundArchivePlayer& player);
    virtual ~SoundActor();

    virtual StartResult detail_SetupSound(SoundHandle* handle, u32 id, bool hold, const StartInfo* info);
    virtual u32 detail_ConvertLabelStringToSoundId(const char* label);
    virtual StartResult SetupSound(SoundHandle* handle, u32 id, const StartInfo* info, void* arg);

    void StopAllSound(int fadeFrames);
    void SetPlayableSoundCount(int player, int count);

    float GetPitch() const { return param_.pitch; }
    void SetPitch(float pitch) { param_.pitch = pitch; }

private:
    SoundArchivePlayer& player_;
    detail::ExternalSoundPlayer players_[4];
    detail::SoundActorParam param_;
};

// Who listens to the 3D sounds
class Sound3DListener : private ut::NonCopyable {
public:
    Sound3DListener();

    void SetMatrix(const math::MTX34& mtx);
    void SetInteriorSize(float size);
    void SetMaxVolumeDistance(float distance); // The volume is the highest until here
    void SetUnitDistance(float distance);

private:
    math::MTX34 matrix_;
    math::VEC3 position_;
    math::VEC3 velocity_;
    float interiorSize_;
    float maxVolumeDistance_;
    float unitDistance_;
    u32 userParam_;
    bool isMatrixReset_;
    float unitBiquadFilterValue_;
    float unitBiquadFilterMax_;

public:
    ut::LinkListNode node;
};

class Sound3DManager {
public:
    typedef ut::LinkList<Sound3DListener, 0x64> ListenerList;

    Sound3DManager();

    virtual void detail_UpdateAmbientParam(const void* arg, u32 id, int voiceCount, void* param);

    u32 GetRequiredMemSize(const SoundArchive* archive);
    bool Setup(const SoundArchive* archive, void* memory, u32 size);

    void AddListener(Sound3DListener* listener) { listeners_.PushBack(listener); }
    void SetMaxPriorityReduction(int reduction) { maxPriorityReduction_ = reduction; }

private:
    void* callbackVtable_; // Of a second base class
    void* params_;
    ListenerList listeners_;
    void* engine_;
    int maxPriorityReduction_;
    float panRange_;
    float sonicVelocity_;
    int biquadFilterType_;
};

// Sounds with a position
class Sound3DActor : public SoundActor, public detail::BasicSound::AmbientArgUpdateCallback {
public:
    Sound3DActor(SoundArchivePlayer& player, Sound3DManager& manager);
    virtual ~Sound3DActor();

    virtual StartResult SetupSound(SoundHandle* handle, u32 id, const StartInfo* info, void* arg);
    virtual void detail_UpdateAmbientArg(void* arg, const detail::BasicSound* sound);

    void SetPosition(const math::VEC3& position);

private:
    Sound3DManager& manager_;
    SoundArchivePlayer* archivePlayer_;
    u32 userParam_;
    math::VEC3 position_;
    math::VEC3 velocity_;
    bool isPositionReset_;
};

namespace detail {

// The memory of an effect. While the effect starts or stops, the functions of AXFX allocate from it.
struct AxfxImpl {
    static const u32 HEAP_SIZE_MIN = MEM_FRM_HEAP_MIN_SIZE + 32;

    AxfxImpl() : heap(NULL), blockCount(0) {}

    bool CreateHeap(void* memory, u32 size);
    void DestroyHeap();
    u32 GetHeapTotalSize() {
        if (heap == NULL) {
            return 0;
        }
        return MEMGetHeapTotalSize(heap);
    }

    void HookAlloc(AXFXAllocHook* oldAlloc, AXFXFreeHook* oldFree);
    u32 RestoreAlloc(AXFXAllocHook oldAlloc, AXFXFreeHook oldFree); // Returns how much the effect allocated

    static void* Alloc(u32 size);
    static void Free(void* block);

    MEMHeapHandle heap;
    u32 blockCount;

    static AxfxImpl* sCurrent;
    static u32 sAllocatedSize;
};

} // namespace detail

// The times of the effects are in seconds, except those of the delay, in milliseconds
namespace detail {

struct FxReverbStdParam {
    float preDelayTime;
    float fusedTime;
    float coloration;
    float damping;
    float outGain;
    u32 earlyMode;
    float preDelayTimeMax;
    u32 fusedMode;
    float earlyGain;
    float fusedGain;
};

// The values of an effect before the game sets others
struct FxReverbStdDefaultParam : FxReverbStdParam {
    FxReverbStdDefaultParam() {
        preDelayTime = 0.02f;
        fusedTime = 3.0f;
        coloration = 0.6f;
        damping = 0.4f;
        outGain = 1.0f;
        earlyMode = 5;
        preDelayTimeMax = 0.02f;
        fusedMode = 0;
        earlyGain = 0.0f;
        fusedGain = 1.0f;
    }
};

struct FxDelayParam {
    float delay;
    float feedback;
    float outGain;
    float maxDelay;
    float lpf;
};

struct FxDelayDefaultParam : FxDelayParam {
    FxDelayDefaultParam() {
        delay = 160.0f;
        feedback = 0.4f;
        outGain = 1.0f;
        maxDelay = 160.0f;
        lpf = 1.0f;
    }
};

struct FxChorusParam {
    float delayTime;
    float depth;
    float rate;
    float feedback;
    float outGain;
};

struct FxChorusDefaultParam : FxChorusParam {
    FxChorusDefaultParam() {
        delayTime = 10.0f;
        depth = 0.5f;
        rate = 1.0f;
        feedback = 0.0f;
        outGain = 1.0f;
    }
};

} // namespace detail

class FxReverbStd : public FxBase {
public:
    FxReverbStd();
    virtual ~FxReverbStd() {
        Shutdown();
        ReleaseWorkBuffer();
    }

    virtual bool StartUp();
    virtual void Shutdown();
    virtual void UpdateBuffer(int channels, void** buffers, u32 size, SampleFormat format, float rate, OutputMode mode);
    virtual bool AssignWorkBuffer(void* buffer, u32 size);
    virtual void ReleaseWorkBuffer();

    bool SetParam(const detail::FxReverbStdParam& param);
    u32 GetRequiredMemSize();

private:
    bool isActive_;
    detail::AxfxImpl impl_;
    detail::FxReverbStdDefaultParam param_;
    AXFX_REVERBSTD_EXP effect_;
};

class FxChorus : public FxBase {
public:
    FxChorus();
    virtual ~FxChorus() {
        Shutdown();
        ReleaseWorkBuffer();
    }

    virtual bool StartUp();
    virtual void Shutdown();
    virtual void UpdateBuffer(int channels, void** buffers, u32 size, SampleFormat format, float rate, OutputMode mode);
    virtual bool AssignWorkBuffer(void* buffer, u32 size);
    virtual void ReleaseWorkBuffer();

    bool SetParam(const detail::FxChorusParam& param);
    u32 GetRequiredMemSize();

private:
    bool isActive_;
    detail::AxfxImpl impl_;
    detail::FxChorusDefaultParam param_;
    AXFX_CHORUS_EXP effect_;
};

class FxDelay : public FxBase {
public:
    FxDelay();
    virtual ~FxDelay() {
        Shutdown();
        ReleaseWorkBuffer();
    }

    virtual bool StartUp();
    virtual void Shutdown();
    virtual void UpdateBuffer(int channels, void** buffers, u32 size, SampleFormat format, float rate, OutputMode mode);
    virtual bool AssignWorkBuffer(void* buffer, u32 size);
    virtual void ReleaseWorkBuffer();

    bool SetParam(const detail::FxDelayParam& param);
    u32 GetRequiredMemSize();

private:
    bool isActive_;
    detail::AxfxImpl impl_;
    detail::FxDelayDefaultParam param_;
    AXFX_DELAY_EXP effect_;
};

// The speaker of a Wii Remote
class RemoteSpeaker {
public:
    bool Setup(WPADCallback callback);
    void Shutdown(WPADCallback callback);
};

namespace detail {

class RemoteSpeakerManager {
public:
    static RemoteSpeakerManager& GetInstance();

    RemoteSpeaker& GetRemoteSpeaker(int channel);
};

} // namespace detail
} // namespace snd
} // namespace nw4r

#endif
