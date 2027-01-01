#ifndef NW4R_SND_H
#define NW4R_SND_H

#include <new>

#include "nw4r/math.h"
#include "nw4r/ut.h"
#include "revolution/ai.h"
#include "revolution/ax.h"
#include "revolution/axfx.h"
#include "revolution/mem.h"
#include "revolution/os/OSAlarm.h"
#include "revolution/wenc.h"
#include "revolution/wpad.h"

namespace nw4r {

namespace ut {
class FileStream;
}
namespace snd {

class Sound3DEngine;
class SoundActor;
class SoundArchivePlayer;
class SoundHandle;
class SoundPlayer;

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

class BasicPlayer;
class SoundArchiveFileReader;
class ExternalSoundPlayer;
class PlayerHeap;

// Blocks of the same size in a list of free ones
class PoolImpl {
public:
    PoolImpl() : next_(NULL) {}

protected:
    u32 CreateImpl(void* memory, u32 size, u32 blockSize); // Returns how many blocks
    void DestroyImpl(void* memory, u32 size);
    int CountImpl() const;
    void* AllocImpl();
    void FreeImpl(void* block);

private:
    PoolImpl* next_;
};

// A pool that constructs and destroys the objects
template <typename T> class InstancePool : private PoolImpl {
public:
    u32 Create(void* memory, u32 size) { return CreateImpl(memory, size, sizeof(T)); }
    void Destroy(void* memory, u32 size) { DestroyImpl(memory, size); }
    int Count() const { return CountImpl(); }

    T* Alloc() {
        void* memory = AllocImpl();
        if (memory == NULL) {
            return NULL;
        }
        return new (memory) T;
    }
    void Free(T* object) {
        if (object != NULL) {
            object->~T();
            FreeImpl(object);
        }
    }
};

template <typename T> class MemoryPool : private PoolImpl {
public:
    u32 Create(void* memory, u32 size) { return CreateImpl(memory, size, sizeof(T)); }
    void Destroy(void* memory, u32 size) { DestroyImpl(memory, size); }
    int Count() const { return CountImpl(); }

    T* Alloc() { return static_cast<T*>(AllocImpl()); }
    void Free(T* object) { FreeImpl(object); }
};

// How the place of a sound changes it
struct SoundParam {
    SoundParam()
        : volume(1.0f), pitch(1.0f), pan(0.0f), surroundPan(0.0f), fxSend(0.0f), lpf(0.0f), biquadValue(0.0f),
          biquadType(0), priority(0), userData(0) {}

    float volume;
    float pitch;
    float pan;
    float surroundPan;
    float fxSend;
    float lpf;
    float biquadValue;
    int biquadType;
    int priority;
    u32 userData;
};

struct SoundAmbientParam {
    SoundAmbientParam()
        : volume(1.0f), pitch(1.0f), pan(0.0f), surroundPan(0.0f), fxSend(0.0f), lpf(0.0f), biquadValue(0.0f),
          biquadType(0), priority(0), userData(0) {}

    float volume;
    float pitch;
    float pan;
    float surroundPan;
    float fxSend;
    float lpf;
    float biquadValue;
    int biquadType;
    int priority;
    u32 userData;
    VoiceOutParam outs[REMOTE_MAX];
};

struct SoundActorParam {
    SoundActorParam() : volume(1.0f), pitch(1.0f), pan(0.0f) {}

    float volume;
    float pitch;
    float pan;
};

// A sound that is playing
class BasicSound {
    friend class nw4r::snd::SoundHandle;

public:
    static const u32 INVALID_ID = 0xFFFFFFFF;

    enum {
        PRIORITY_MIN = 0,
        PRIORITY_MAX = 127,
    };

    // Changes the sound in each frame
    class AmbientParamUpdateCallback {
    public:
        virtual ~AmbientParamUpdateCallback() {}
        virtual void detail_UpdateAmbientParam(const void* arg, u32 id, int outCount, SoundAmbientParam* param) = 0;
        virtual int detail_GetAmbientPriority(const void* arg, u32 id) = 0;
        virtual int detail_GetRequiredVoiceOutCount(const void* arg, u32 id) = 0;
    };

    class AmbientArgUpdateCallback {
    public:
        virtual ~AmbientArgUpdateCallback() {}
        virtual void detail_UpdateAmbientArg(void* arg, const BasicSound* sound) = 0;
    };

    class AmbientArgAllocaterCallback {
    public:
        virtual ~AmbientArgAllocaterCallback() {}
        virtual void* detail_AllocAmbientArg(u32 size) = 0;
        virtual void detail_FreeAmbientArg(void* arg, const BasicSound* sound) = 0;
    };

    struct AmbientInfo {
        AmbientParamUpdateCallback* paramCallback;
        AmbientArgUpdateCallback* argCallback;
        AmbientArgAllocaterCallback* argAllocater;
        void* arg;
        u32 argSize;
    };

    BasicSound(int priority, int ambientPriority);

    virtual const ut::detail::RuntimeTypeInfo* GetRuntimeTypeInfo() const { return &typeInfo; }
    virtual ~BasicSound() {}
    virtual void Shutdown();
    virtual bool IsPrepared() const = 0;
    virtual bool IsAttachedTempSpecialHandle() = 0;
    virtual void DetachTempSpecialHandle() = 0;
    virtual void InitParam();
    virtual BasicPlayer& GetBasicPlayer() = 0;
    virtual const BasicPlayer& GetBasicPlayer() const = 0;
    virtual void OnUpdatePlayerPriority() {}
    virtual void UpdateMoveValue();
    virtual void UpdateParam();

    void StartPrepared();
    void Update();
    void Stop(int fadeFrames);
    void Pause(bool pause, int fadeFrames);
    bool IsPause() const;
    void SetAutoStopCounter(int frames);
    void FadeIn(int frames);
    bool GetStartedFlag() const { return isStarted_; }
    int GetRemainingFadeFrames() const;
    int GetVoiceOutCount() const;

    PlayerHeap* GetPlayerHeap() { return heap_; }
    void AttachPlayerHeap(PlayerHeap* heap);
    void DetachPlayerHeap(PlayerHeap* heap);
    SoundPlayer* GetSoundPlayer() { return player_; }
    void AttachSoundPlayer(SoundPlayer* player);
    void DetachSoundPlayer(SoundPlayer* player);
    void AttachSoundActor(SoundActor* actor);
    void DetachSoundActor(SoundActor* actor);
    void AttachExternalSoundPlayer(ExternalSoundPlayer* player);
    void DetachExternalSoundPlayer(ExternalSoundPlayer* player);
    bool IsAttachedGeneralHandle();
    void DetachGeneralHandle();
    bool IsAttachedTempGeneralHandle();
    void DetachTempGeneralHandle();

    int GetPriority() const { return priority_; }
    void SetPlayerPriority(int priority);
    int CalcCurrentPlayerPriority() const {
        return ut::Clamp(priority_ + ambientParam_.priority, static_cast<int>(PRIORITY_MIN),
                         static_cast<int>(PRIORITY_MAX));
    }

    void SetInitialVolume(float volume);
    void SetVolume(float volume, int frames);
    void SetPitch(float pitch);
    void SetPan(float pan);
    void SetSurroundPan(float pan);
    void SetLpfFreq(float frequency);
    void SetOutputLineFlag(int lines);
    void SetFxSend(AuxBus bus, float send);
    void SetRemoteFilter(int filter);
    void SetPanMode(PanMode mode);
    void SetPanCurve(PanCurve curve);
    void SetAmbientInfo(const AmbientInfo& info);
    void ClearAmbientArgUpdateCallback() { ambientInfo_.argCallback = NULL; }
    static int GetAmbientPriority(const AmbientInfo& info, u32 id);
    u32 GetId() const { return id_; }
    void SetId(u32 id);

    static ut::detail::RuntimeTypeInfo typeInfo;

private:
    enum PauseState {
        PAUSE_STATE_NORMAL,
        PAUSE_STATE_PAUSING,
        PAUSE_STATE_PAUSED,
        PAUSE_STATE_UNPAUSING,
    };

    PlayerHeap* heap_;
    SoundHandle* handle_;
    SoundHandle* tempHandle_;
    SoundPlayer* player_;
    SoundActor* actor_;
    ExternalSoundPlayer* externalPlayer_;
    AmbientInfo ambientInfo_;
    SoundParam ambientParam_;
    SoundActorParam actorParam_;
    MoveValue<float, int> fadeVolume_;
    MoveValue<float, int> pauseVolume_;
    bool isStarting_;
    bool isStarted_;
    bool isAutoStop_;
    bool isFadingOut_;
    PauseState pauseState_;
    bool isUnpausing_;
    int autoStopCounter_;
    u32 updateCount_;
    u8 priority_;
    u8 outCount_;
    u8 biquadType_;
    u32 id_;
    MoveValue<float, int> volume_;
    float startVolume_;
    float pan_;
    float surroundPan_;
    float pitch_;
    float lpfFrequency_;
    float biquadValue_;
    int outputLines_;
    float mainOutVolume_;
    float mainSend_;
    float fxSends_[AUX_BUS_NUM];
    float remoteOutVolumes_[REMOTE_MAX];

public:
    ut::LinkListNode priorityNode;
    ut::LinkListNode playerNode;
    ut::LinkListNode playerPriorityNode;
    ut::LinkListNode externalNode;
};

// The sounds of a group that a SoundActor has
class ExternalSoundPlayer {
public:
    ExternalSoundPlayer();
    ~ExternalSoundPlayer();

    int GetPlayingSoundCount() const { return sounds_.GetSize(); }
    int GetPlayableSoundCount() const { return playableCount_; }
    void SetPlayableSoundCount(int count);
    void StopAllSound(int fadeFrames);
    void PauseAllSound(bool pause, int fadeFrames);
    void DetachSoundActorAll(SoundActor* actor);
    bool AppendSound(BasicSound* sound);
    void RemoveSound(BasicSound* sound);
    bool detail_CanPlaySound(int priority);
    template <typename TFunction> TFunction ForEachSound(TFunction function);

private:
    typedef ut::LinkList<BasicSound, 0x108> SoundList;

    BasicSound* GetLowestPrioritySound();

    SoundList sounds_;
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

    void detail_AttachSound(detail::BasicSound* sound);
    void detail_AttachSoundAsTempHandle(detail::BasicSound* sound);
    void DetachSound();
    bool IsAttachedSound() const { return sound_ != NULL; }
    detail::BasicSound* detail_GetAttachedSound() { return sound_; }
    u32 GetId() const { return IsAttachedSound() ? sound_->GetId() : detail::BasicSound::INVALID_ID; }

    void StartPrepared() {
        if (IsAttachedSound()) {
            sound_->StartPrepared();
        }
    }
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

// Calls `function` with a handle for each sound
template <typename TFunction> TFunction detail::ExternalSoundPlayer::ForEachSound(TFunction function) {
    SoundList::Iterator it = sounds_.GetBeginIter();
    while (it != sounds_.GetEndIter()) {
        SoundList::Iterator current = it++;
        SoundHandle handle;
        handle.detail_AttachSoundAsTempHandle(&*current);
        function(handle);
    }
    return function;
}

// What can start a sound
class SoundStartable {
public:
    enum StartResult {
        START_SUCCESS,
        START_ERR_LOW_PRIORITY,
        START_ERR_INVALID_LABEL_STRING,
        START_ERR_INVALID_SOUNDID,
        START_ERR_NOT_DATA_LOADED,
        START_ERR_NOT_ENOUGH_PLAYER_HEAP,
        START_ERR_CANNOT_OPEN_FILE,
        START_ERR_NOT_AVAILABLE,
        START_ERR_CANNOT_ALLOCATE_TRACK,
        START_ERR_NOT_ENOUGH_INSTANCE,
        START_ERR_INVALID_PARAMETER,
        START_ERR_INVALID_SEQ_START_LOCATION_LABEL,
        START_ERR_USER = 128,
        START_ERR_UNKNOWN = 255,
    };

    // What to use in the place of the values of the archive
    struct StartInfo {
        enum EnableFlag {
            ENABLE_START_OFFSET = 1 << 0,
            ENABLE_PLAYER_ID = 1 << 1,
            ENABLE_PLAYER_PRIORITY = 1 << 2,
            ENABLE_ACTOR_PLAYER_ID = 1 << 3,
            ENABLE_SEQ_SOUND_INFO = 1 << 4,
        };

        enum StartOffsetType {
            START_OFFSET_TYPE_MILLISEC,
            START_OFFSET_TYPE_TICK,
            START_OFFSET_TYPE_SAMPLE,
        };

        struct SeqSoundInfo {
            SeqSoundInfo() : data(NULL), startLabel(NULL) {}

            void* data;
            const char* startLabel;
        };

        StartInfo() : enableFlag(0) {}

        u32 enableFlag;
        StartOffsetType startOffsetType;
        int startOffset;
        u32 playerId;
        int playerPriority;
        int actorPlayerId;
        SeqSoundInfo seqSoundInfo;
    };

    virtual ~SoundStartable() {}

    virtual StartResult detail_SetupSound(SoundHandle* handle, u32 id, bool hold, const StartInfo* info) = 0;
    virtual u32 detail_ConvertLabelStringToSoundId(const char* label) = 0;

    // Hold: the sound stops if this is not called in the next frame
    StartResult detail_StartSound(SoundHandle* handle, u32 id, const StartInfo* info);
    StartResult detail_StartSound(SoundHandle* handle, const char* label, const StartInfo* info);
    StartResult detail_HoldSound(SoundHandle* handle, u32 id, const StartInfo* info);
    StartResult detail_HoldSound(SoundHandle* handle, const char* label, const StartInfo* info);
    StartResult detail_PrepareSound(SoundHandle* handle, u32 id, const StartInfo* info);
    StartResult detail_PrepareSound(SoundHandle* handle, const char* label, const StartInfo* info);

    bool StartSound(SoundHandle* handle, u32 id) { return detail_StartSound(handle, id, NULL) == START_SUCCESS; }
};

// The sounds of the game, in a .brsar file
class SoundArchive {
public:
    static const int FILE_PATH_MAX = 255;
    static const u32 INVALID_ID = 0xFFFFFFFF;

    enum SoundType {
        SOUND_TYPE_INVALID,
        SOUND_TYPE_SEQ,
        SOUND_TYPE_STRM,
        SOUND_TYPE_WAVE,
    };

    struct BankInfo {
        u32 fileId;
    };

    struct FileInfo {
        u32 fileSize;
        u32 waveDataFileSize;
        const char* externalPath;
        u32 positionCount;
    };

    // A file can be in more than one group
    struct FilePos {
        u32 groupId;
        u32 index;
    };

    struct GroupInfo {
        u32 itemCount;
        const char* externalPath;
        u32 offset;
        u32 size;
        u32 waveDataOffset;
        u32 waveDataSize;
    };

    struct GroupItemInfo {
        u32 fileId;
        u32 offset;
        u32 size;
        u32 waveDataOffset;
        u32 waveDataSize;
    };

    struct PlayerInfo {
        int playableSoundCount;
        u32 heapSize;
    };

    struct SeqSoundInfo {
        u32 dataOffset;
        u32 bankId;
        u32 trackMask;
        int channelPriority;
        bool isReleasePriorityFixed;
    };

    struct StrmSoundInfo {
        u32 startPosition;
        u16 channelCount;
        u16 trackMask;
    };

    struct WaveSoundInfo {
        s32 index;
        int channelPriority;
        bool isReleasePriorityFixed;
    };

    struct Sound3DParam {
        u32 flags;
        u8 decayCurve;
        u8 decayRatio;
        u8 dopplerFactor;
    };

    // How many sounds can play at the same time
    struct SoundArchivePlayerInfo {
        int seqSoundCount;
        int seqTrackCount;
        int strmSoundCount;
        int strmTrackCount;
        int strmChannelCount;
        int waveSoundCount;
        int waveTrackCount;
    };

    struct SoundInfo {
        u32 fileId;
        u32 playerId;
        int actorPlayerId;
        int playerPriority;
        int volume;
        int remoteFilter;
        PanMode panMode;
        PanCurve panCurve;
    };

    SoundArchive();
    virtual ~SoundArchive();

    virtual const void* detail_GetFileAddress(u32 id) const = 0;
    virtual const void* detail_GetWaveDataFileAddress(u32 id) const = 0;
    virtual int detail_GetRequiredStreamBufferSize() const = 0;
    virtual ut::FileStream* OpenStream(void* buffer, int size, u32 offset, u32 length) const = 0;
    virtual ut::FileStream* OpenExtStream(void* buffer, int size, const char* path, u32 offset,
                                          u32 length) const = 0;

    void Setup(detail::SoundArchiveFileReader* reader);
    void Shutdown();
    bool IsAvailable() const;
    u32 GetPlayerCount() const;
    u32 GetGroupCount() const;
    u32 ConvertLabelStringToSoundId(const char* label) const;
    u32 GetSoundUserParam(u32 id) const; // A number of the game
    SoundType GetSoundType(u32 id) const;
    bool ReadSoundInfo(u32 id, SoundInfo* info) const;
    bool ReadSeqSoundInfo(u32 id, SeqSoundInfo* info) const;
    bool detail_ReadStrmSoundInfo(u32 id, StrmSoundInfo* info) const;
    bool detail_ReadWaveSoundInfo(u32 id, WaveSoundInfo* info) const;
    bool ReadPlayerInfo(u32 id, PlayerInfo* info) const;
    bool ReadSoundArchivePlayerInfo(SoundArchivePlayerInfo* info) const;
    bool detail_ReadSound3DParam(u32 id, Sound3DParam* param) const;
    bool ReadBankInfo(u32 id, BankInfo* info) const;
    bool detail_ReadGroupInfo(u32 id, GroupInfo* info) const;
    bool detail_ReadGroupItemInfo(u32 id, u32 index, GroupItemInfo* info) const;
    u32 detail_GetFileCount() const;
    bool detail_ReadFileInfo(u32 id, FileInfo* info) const;
    bool detail_ReadFilePos(u32 id, u32 index, FilePos* position) const;
    ut::FileStream* detail_OpenFileStream(u32 id, void* buffer, int size) const;

private:
    ut::FileStream* OpenExtStreamImpl(void* buffer, int size, const char* path, u32 offset, u32 length) const;

    detail::SoundArchiveFileReader* reader_;
    char externalRoot_[FILE_PATH_MAX + 1];
};

// Sounds that share a volume. The archive says which ones.
class SoundPlayer {
public:
    SoundPlayer();
    ~SoundPlayer();

    void Update();
    void StopAllSound(int fadeFrames);
    void PauseAllSound(bool pause, int fadeFrames);

    int GetPlayingSoundCount() const { return sounds_.GetSize(); }
    int GetPlayableSoundCount() const { return playableCount_; }
    void SetPlayableSoundCount(int count);
    float GetVolume() const { return volume_; }
    void SetVolume(float volume);
    float GetLpfFreq() const { return lpfFrequency_; }
    void SetLpfFreq(float frequency);
    int GetDefaultOutputLine() const { return outputLines_; }
    float GetMainOutVolume() const { return mainOutVolume_; }
    int GetBiquadFilterType() const { return biquadType_; }
    float GetBiquadFilterValue() const { return biquadValue_; }
    float GetRemoteOutVolume(int remote) const;
    float GetMainSend() const { return mainSend_; }
    float GetFxSend(int bus) const { return fxSends_[bus]; }
    void SetFxSend(AuxBus bus, float send);

    bool detail_AppendSound(detail::BasicSound* sound);
    void detail_RemoveSound(detail::BasicSound* sound);
    void detail_SetPlayableSoundLimit(int limit);
    bool detail_CanPlaySound(int priority);
    void detail_SortPriorityList(detail::BasicSound* sound);
    void detail_SortPriorityList();
    detail::PlayerHeap* detail_AllocPlayerHeap(detail::BasicSound* sound);
    void detail_FreePlayerHeap(detail::BasicSound* sound);
    void detail_AppendPlayerHeap(detail::PlayerHeap* heap);

private:
    typedef ut::LinkList<detail::BasicSound, 0xF8> SoundList;
    typedef ut::LinkList<detail::BasicSound, 0x100> PriorityList;
    typedef ut::LinkList<detail::PlayerHeap, 0x18> HeapList;

    detail::BasicSound* GetLowestPrioritySound() { return &priorities_.GetFront(); }
    void RemoveSoundList(detail::BasicSound* sound);
    void InsertPriorityList(detail::BasicSound* sound);
    void RemovePriorityList(detail::BasicSound* sound);

    SoundList sounds_;
    PriorityList priorities_; // Starts with the lowest one
    HeapList heaps_;
    int playableCount_;
    int playableLimit_;
    float volume_;
    float lpfFrequency_;
    int outputLines_;
    float mainOutVolume_;
    int biquadType_;
    float biquadValue_;
    float remoteOutVolumes_[REMOTE_MAX];
    float mainSend_;
    float fxSends_[AUX_BUS_NUM];
};

// A group of sounds, like all the sounds of a character
class SoundActor : public SoundStartable {
public:
    enum { PLAYER_COUNT = 4 };

    explicit SoundActor(SoundArchivePlayer& player);
    virtual ~SoundActor();

    virtual StartResult detail_SetupSound(SoundHandle* handle, u32 id, bool hold, const StartInfo* info);
    virtual u32 detail_ConvertLabelStringToSoundId(const char* label);
    virtual StartResult SetupSound(SoundHandle* handle, u32 id, const StartInfo* info, void* arg);
    virtual StartResult detail_SetupSoundWithAmbientInfo(SoundHandle* handle, u32 id, const StartInfo* info,
                                                         detail::BasicSound::AmbientInfo* ambientInfo, void* arg);

    void StopAllSound(int fadeFrames);
    void SetPlayableSoundCount(int player, int count);
    template <typename TFunction> TFunction ForEachSound(TFunction function) {
        for (int i = 0; i < PLAYER_COUNT; i++) {
            players_[i].ForEachSound(function);
        }
        return function;
    }

    detail::ExternalSoundPlayer* detail_GetActorPlayer(int index) {
        if (index < 0 || PLAYER_COUNT <= index) {
            return NULL;
        }
        return &players_[index];
    }
    const detail::SoundActorParam& detail_GetActorParam() const { return param_; }
    float GetPitch() const { return param_.pitch; }
    void SetPitch(float pitch) { param_.pitch = pitch; }

private:
    SoundArchivePlayer& player_;
    detail::ExternalSoundPlayer players_[PLAYER_COUNT];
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
    const math::MTX34& GetMatrix() const { return matrix_; }
    const math::VEC3& GetPosition() const { return position_; }
    const math::VEC3& GetVelocity() const { return velocity_; }
    float GetInteriorSize() const { return interiorSize_; }
    float GetMaxVolumeDistance() const { return maxVolumeDistance_; }
    float GetUnitDistance() const { return unitDistance_; }
    float GetUnitBiquadFilterValue() const { return unitBiquadFilterValue_; }
    float GetUnitBiquadFilterMax() const { return unitBiquadFilterMax_; }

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

// The position of a sound, and how the distance changes it
struct Sound3DParam {
    enum Flag {
        FLAG_NO_VOLUME = 1 << 0,
        FLAG_NO_PAN = 1 << 1,
        FLAG_NO_SURROUND_PAN = 1 << 2,
        FLAG_NO_PRIORITY = 1 << 3,
        FLAG_BIQUAD_FILTER = 1 << 4,
    };

    enum DecayCurve {
        DECAY_CURVE_LOGARITHMIC = 1,
        DECAY_CURVE_LINEAR = 2,
    };

    Sound3DParam();

    math::VEC3 position;
    math::VEC3 velocity;
    u32 flags;
    u8 decayCurve;
    u8 decayRatio; // The volume after each unit of distance
    u8 dopplerFactor;
    u32 actorUserParam;
    u32 soundUserParam;
};

class Sound3DManager : public detail::BasicSound::AmbientParamUpdateCallback,
                       public detail::BasicSound::AmbientArgAllocaterCallback {
public:
    typedef ut::LinkList<Sound3DListener, 0x64> ListenerList;

    Sound3DManager();

    virtual void detail_UpdateAmbientParam(const void* arg, u32 id, int outCount, detail::SoundAmbientParam* param);
    virtual int detail_GetAmbientPriority(const void* arg, u32 id);
    virtual int detail_GetRequiredVoiceOutCount(const void* arg, u32 id);
    virtual void* detail_AllocAmbientArg(u32 size);
    virtual void detail_FreeAmbientArg(void* arg, const detail::BasicSound* sound);

    u32 GetRequiredMemSize(const SoundArchive* archive);
    bool Setup(const SoundArchive* archive, void* memory, u32 size);

    void AddListener(Sound3DListener* listener) { listeners_.PushBack(listener); }
    const ListenerList& GetListenerList() const { return listeners_; }
    int GetMaxPriorityReduction() const { return maxPriorityReduction_; }
    void SetMaxPriorityReduction(int reduction) { maxPriorityReduction_ = reduction; }
    float GetPanRange() const { return panRange_; }
    float GetSonicVelocity() const { return sonicVelocity_; }
    int GetBiquadFilterType() const { return biquadFilterType_; }

private:
    detail::InstancePool<Sound3DParam> params_;
    ListenerList listeners_;
    Sound3DEngine* engine_;
    int maxPriorityReduction_;
    float panRange_;
    float sonicVelocity_; // 0: no Doppler effect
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
    static void ClearUpdateCallback(SoundHandle& handle);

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
    enum { SAMPLES_PER_PACKET = 40 };

    RemoteSpeaker();

    void InitParam();
    bool Setup(WPADCallback callback);
    void Shutdown(WPADCallback callback);
    bool EnableOutput(bool enable);
    bool IsEnabledOutput() const;
    void Update();
    void UpdateStreamData(const s16* samples);
    bool IsAvailable() const { return state_ == STATE_PLAY; }
    void SetChannelIndex(int channel) { channel_ = channel; }

private:
    enum State {
        STATE_INVALID,
        STATE_EXEC_ON,
        STATE_ON,
        STATE_EXEC_PLAY,
        STATE_PLAY,
        STATE_EXEC_OFF,
        STATE_OFF,
    };

    enum Command {
        COMMAND_NONE,
        COMMAND_ON,
        COMMAND_PLAY,
        COMMAND_OFF,
    };

    enum { ENCODED_PACKET_SIZE = (SAMPLES_PER_PACKET + 1) / 2 };

    void ClearParam();
    void ExecCommand(Command command);
    bool IsAllSampleZero(const s16* samples);
    void NotifyCallback(s32 chan, s32 result);

    static void SpeakerOnCallback(s32 chan, s32 result);
    static void SpeakerPlayCallback(s32 chan, s32 result);
    static void SpeakerOffCallback(s32 chan, s32 result);
    static void ContinueAlarmHandler(OSAlarm* alarm, OSContext* context);
    static void IntervalAlarmHandler(OSAlarm* alarm, OSContext* context);

    bool isSetUp_;
    bool isPlaying_;
    bool isEnabled_;
    bool isFirstEncode_;
    bool isCallbackValid_;
    bool isCommandBusy_;
    bool isContinuous_;
    volatile bool isInterval_;
    State state_;
    Command userCommand_;
    Command internalCommand_;
    WENCState encoder_;
    int channel_;
    WPADCallback callback_;
    OSAlarm continueAlarm_;
    OSAlarm intervalAlarm_;
    s64 continueStartTime_;
};

namespace detail {

class RemoteSpeakerManager {
public:
    static RemoteSpeakerManager& GetInstance();

    RemoteSpeaker& GetRemoteSpeaker(int channel);
    void Setup();
    void Shutdown();

private:
    enum {
        ALARM_FREQUENCY = 150,
        ALARM_PERIOD_NS = static_cast<int>(1.0f / ALARM_FREQUENCY * 1000 * 1000 * 1000),
    };

    RemoteSpeakerManager();

    static void RemoteSpeakerAlarmProc(OSAlarm* alarm, OSContext* context);

    bool isSetUp_;
    OSAlarm alarm_;
    RemoteSpeaker speakers_[WPAD_MAX_CONTROLLERS];
};

} // namespace detail
} // namespace snd
} // namespace nw4r

#endif
