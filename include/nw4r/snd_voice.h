#ifndef NW4R_SND_VOICE_H
#define NW4R_SND_VOICE_H

#include <new>

#include "nw4r/snd.h"
#include "revolution/ax.h"

// The parts of a voice of the sound library

namespace nw4r {
namespace snd {
namespace detail {

// Changes the frequencies of a voice, like a wall between the listener and the sound
class BiquadFilterCallback {
public:
    struct BiquadCoef {
        u16 b0;
        u16 b1;
        u16 b2;
        u16 a1;
        u16 a2;
    };

    virtual ~BiquadFilterCallback() {}
    virtual void GetCoef(int type, float value, BiquadCoef* result) const = 0; // `value` from 0 to 1
};

// The filters of the library, with tables. The low frequencies pass.
class BiquadFilterLpf : public BiquadFilterCallback {
public:
    virtual void GetCoef(int type, float value, BiquadCoef* result) const;

private:
    static const int TABLE_SIZE = 112;
    static const BiquadCoef sTable[TABLE_SIZE];
};

// The high frequencies pass
class BiquadFilterHpf : public BiquadFilterCallback {
public:
    virtual void GetCoef(int type, float value, BiquadCoef* result) const;

private:
    static const int TABLE_SIZE = 97;
    static const BiquadCoef sTable[TABLE_SIZE];
};

// The frequencies around one pass, in Hz
class BiquadFilterBpf512 : public BiquadFilterCallback {
public:
    virtual void GetCoef(int type, float value, BiquadCoef* result) const;

private:
    static const int TABLE_SIZE = 122;
    static const BiquadCoef sTable[TABLE_SIZE];
};

class BiquadFilterBpf1024 : public BiquadFilterCallback {
public:
    virtual void GetCoef(int type, float value, BiquadCoef* result) const;

private:
    static const int TABLE_SIZE = 93;
    static const BiquadCoef sTable[TABLE_SIZE];
};

class BiquadFilterBpf2048 : public BiquadFilterCallback {
public:
    virtual void GetCoef(int type, float value, BiquadCoef* result) const;

private:
    static const int TABLE_SIZE = 93;
    static const BiquadCoef sTable[TABLE_SIZE];
};

// The volume of a note from its start to its end, in decibels. The settings go from 0 to 127.
class EnvGenerator {
public:
    enum Status {
        STATUS_ATTACK,
        STATUS_HOLD,
        STATUS_DECAY,
        STATUS_SUSTAIN,
        STATUS_RELEASE,
    };

    EnvGenerator();

    void Init(float decibels = VOLUME_INIT);
    void Reset(float decibels = VOLUME_INIT);
    float GetValue() const;
    void Update(int milliseconds);

    Status GetStatus() const { return status_; }
    void SetStatus(Status status) { status_ = status; }

    void SetAttack(int attack);
    void SetHold(int hold);
    void SetDecay(int decay);
    void SetSustain(int sustain);
    void SetRelease(int release);

private:
    static const int TABLE_SIZE = 128;
    static const volatile float VOLUME_INIT;

    float CalcRelease(int release);
    s16 CalcDecibelSquare(int scale);

    Status status_;
    float value_; // In tenths
    float decay_;
    float release_;
    float attack_;
    u8 sustain_;
    u16 hold_;
    u16 holdCounter_;

    static const s16 sDecibelTable[TABLE_SIZE];
};

struct LfoParam {
    LfoParam() { Init(); }

    void Init();

    float depth;
    float speed;
    u32 delay;
    u8 range;
    u8 padding[3];
};

// A slow wave for the volume, the pitch or the pan of a note
class Lfo {
public:
    Lfo() : delayCounter_(0), counter_(0.0f) {}

    LfoParam& GetParam() { return param_; }
    void SetParam(const LfoParam& param) { param_ = param; }

    void Reset();
    void Update(int milliseconds);
    float GetValue() const;

private:
    static const int TABLE_SIZE = 32; // A quarter of the wave

    static s8 GetSinIdx(int index);

    LfoParam param_;
    u32 delayCounter_;
    float counter_;
};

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

// The state of the decoder of a sound
struct AdpcmParam {
    u16 coefs[16];
    u16 gain;
    u16 predScale;
    u16 yn1;
    u16 yn2;
};

// The state when the sound goes back to the start of the loop
struct AdpcmLoopParam {
    u16 predScale;
    u16 yn1;
    u16 yn2;
};

// A voice of AX. Keeps which parts changed, and the DSP receives all of them in Sync.
class AxVoiceParamBlock {
public:
    AxVoiceParamBlock();

    operator AXVPB*() { return voice_; }

    bool IsAvailable() const { return voice_ != NULL; }
    bool IsRun() const { return IsAvailable() && voice_->pb.state == AX_VOICE_RUN; }
    u32 GetLoopAddress() const {
        if (!IsAvailable()) {
            return 0;
        }
        return (voice_->pb.addr.loopAddressHi << 16) + voice_->pb.addr.loopAddressLo;
    }
    u32 GetEndAddress() const {
        if (!IsAvailable()) {
            return 0;
        }
        return (voice_->pb.addr.endAddressHi << 16) + voice_->pb.addr.endAddressLo;
    }
    u32 GetCurrentAddress() const {
        if (!IsAvailable()) {
            return 0;
        }
        return (voice_->pb.addr.currentAddressHi << 16) + voice_->pb.addr.currentAddressLo;
    }
    bool IsLpfEnable() const { return IsAvailable() && voice_->pb.lpf.on == AX_FILTER_LPF; }
    bool IsBiquadEnable() const { return IsAvailable() && voice_->pb.biquad.on == AX_FILTER_BIQUAD; }
    bool IsRmtIirEnable() const;

    void SetVoiceAddr(const AXPBADDR& address) {
        if (IsAvailable()) {
            AXSetVoiceAddr(voice_, const_cast<AXPBADDR*>(&address));
        }
    }
    void SetVoicePriority(u32 priority) {
        if (IsAvailable()) {
            AXSetVoicePriority(voice_, priority);
        }
    }
    void SetVoiceStateRun() {
        if (IsAvailable()) {
            AXSetVoiceState(voice_, AX_VOICE_RUN);
        }
    }
    void SetVoiceStateStop() {
        if (IsRun()) {
            AXSetVoiceState(voice_, AX_VOICE_STOP);
        }
    }

    void Sync();
    void Set(AXVPB* voice);
    void Clear();

    void SetVoiceType(u16 type);
    void SetVoiceVe(u16 volume, u16 startVolume);
    void SetVoiceMix(const AXPBMIX& mix, bool isImmediate);
    void SetVoiceLoop(u16 isLoop);
    void SetVoiceLoopAddr(u32 address);
    void SetVoiceEndAddr(u32 address);
    void SetVoiceAdpcm(const AXPBADPCM& adpcm);
    void SetVoiceSrcType(u32 type); // From AxVoice::SrcType
    void SetVoiceSrc(const AXPBSRC& converter);
    void SetVoiceSrcRatio(float ratio);
    void SetVoiceAdpcmLoop(const AXPBADPCMLOOP& loop);
    void SetVoiceLpf(const AXPBLPF& filter);
    void SetVoiceLpfCoefs(u16 a0, u16 b0);
    void SetVoiceBiquad(const AXPBBIQUAD& filter);
    void SetVoiceBiquadCoefs(u16 b0, u16 b1, u16 b2, u16 a1, u16 a2);
    void SetVoiceRmtOn(u16 isOn);
    void SetVoiceRmtMix(const AXPBRMTMIX& mix);
    void SetVoiceRmtIIR(const AXPBRMTIIR& filter);
    void SetVoiceRmtIIRCoefs(u16 type, ...); // The number of coefficients depends on the type
    void UpdateDelta();

private:
    AXVPB* voice_;
    u32 sync_;
    volatile AXPBVE lastVolume_;
    bool isFirstVolume_;
    u16 volume_;
};

// A channel of a sound
class AxVoice {
    friend class AxVoiceManager;

public:
    enum AxVoiceCallbackStatus {
        CALLBACK_STATUS_CANCEL,
        CALLBACK_STATUS_DROP_DSP, // Another voice with more priority took its place
    };

    typedef void (*AxVoiceCallback)(AxVoice* voice, AxVoiceCallbackStatus status, void* arg);

    enum VoiceType {
        VOICE_TYPE_NORMAL,
        VOICE_TYPE_STREAM,
    };

    // How to change the sample rate
    enum SrcType {
        SRC_NONE,
        SRC_LINEAR,
        SRC_4TAP_8K,
        SRC_4TAP_12K,
        SRC_4TAP_16K,
        SRC_4TAP_AUTO,
    };

    struct MixParam {
        u16 vL;
        u16 vR;
        u16 vS;
        u16 vAuxAL;
        u16 vAuxAR;
        u16 vAuxAS;
        u16 vAuxBL;
        u16 vAuxBR;
        u16 vAuxBS;
        u16 vAuxCL;
        u16 vAuxCR;
        u16 vAuxCS;
    };

    // For the speakers of the remotes
    struct RemoteMixParam {
        u16 vMain0;
        u16 vAux0;
        u16 vMain1;
        u16 vAux1;
        u16 vMain2;
        u16 vAux2;
        u16 vMain3;
        u16 vAux3;
    };

    AxVoice();
    ~AxVoice();

    bool IsRun() const { return block_.IsRun(); }
    void Run() { block_.SetVoiceStateRun(); }
    void Stop() { block_.SetVoiceStateStop(); }
    void Sync() { block_.Sync(); }
    SampleFormat GetFormat() const { return format_; }
    float GetDspRatio(float ratio) const { return (ratio * sampleRate_) / AX_SAMPLE_RATE; }

    void Setup(const void* wave, SampleFormat format, int sampleRate);
    bool IsPlayFinished() const;
    void SetLoopStart(const void* base, u32 samples);
    void SetLoopEnd(const void* base, u32 samples);
    void SetLoopFlag(bool isLoop);
    void StopAtPoint(const void* base, u32 samples);
    bool IsDataAddressCoverd(const void* start, const void* end) const;
    u32 GetCurrentPlayingSample() const;
    u32 GetCurrentPlayingDspAddress() const;
    u32 GetLoopEndDspAddress() const;

    void SetPriority(u32 priority);
    void SetVoiceType(VoiceType type);
    void EnableRemote(bool enable);
    void ResetDelta();
    void SetAddr(bool isLoop, const void* wave, u32 offset, u32 loopStart, u32 loopEnd); // In samples
    void SetSrcType(SrcType type, float pitch);
    void SetAdpcm(const AdpcmParam* param);
    void SetAdpcmLoop(const AdpcmLoopParam* param);
    bool SetMix(const MixParam& param); // Returns if the next frame also changes the volume
    void SetRmtMix(const RemoteMixParam& param);
    void SetSrc(float ratio, bool isFirst);
    void SetVe(float volume, float startVolume);
    void SetLpf(u16 frequency);
    void SetBiquad(u8 type, float value);
    void SetRemoteFilter(u8 filter);

    static u32 GetDspAddressBySample(const void* base, u32 samples, SampleFormat format);
    static u32 GetSampleByDspAddress(const void* base, u32 address, SampleFormat format);
    static u16 GetAxFormatFromSampleFormat(SampleFormat format);
    // The state of the decoder after `offset` samples
    static void CalcOffsetAdpcmParam(u16* predScale, u16* yn1, u16* yn2, u32 offset, const void* wave,
                                     const AdpcmParam& param);

private:
    bool IsNeedNextUpdate(const MixParam& param) const;
    static void VoiceCallback(AXVPB* dropped);

    AxVoiceParamBlock block_;
    const void* wave_;
    SampleFormat format_;
    int sampleRate_;
    bool isFirstMix_;
    bool isReservedForFree_;
    MixParam lastMix_;
    AxVoiceCallback callback_;
    void* callbackArg_;

public:
    ut::LinkListNode node;
};

// Owns all the AxVoice
class AxVoiceManager {
public:
    enum { VOICE_MARGIN = 16 };

    static AxVoiceManager& GetInstance();

    u32 GetRequiredMemSize(int voiceCount);
    void Setup(void* memory, u32 size);
    void Shutdown();
    AxVoice* AcquireAxVoice(u32 priority, AxVoice::AxVoiceCallback callback, void* arg);
    void FreeAxVoice(AxVoice* voice);
    void ReserveForFreeAxVoice(AxVoice* voice); // To be freed by the sound thread
    void FreeAllReservedAxVoice();

private:
    typedef ut::LinkList<AxVoice, 0x40> VoiceList;

    AxVoiceManager();

    AxVoice* Alloc();
    void Free(AxVoice* voice);
    void ReserveForFree(AxVoice* voice);

    VoiceList activeVoices_;
    VoiceList freeVoices_;
    VoiceList reservedVoices_;
    bool isInitialized_;
    int voiceCount_;
};

// Conversions with tables
class Util {
public:
    enum PanCurve {
        PAN_CURVE_SQRT,
        PAN_CURVE_SINCOS,
        PAN_CURVE_LINEAR,
        PAN_CURVE_NUM,
    };

    struct PanInfo {
        PanInfo() : curve(PAN_CURVE_SQRT), isCenterZero(false), isClamped(false) {}

        PanCurve curve;
        bool isCenterZero; // Full volume in the center
        bool isClamped;
    };

    enum RefType {
        REF_TYPE_ADDRESS,
        REF_TYPE_OFFSET,
    };

    // A pointer in a file, to one of up to four types
    template <typename T0, typename T1 = void, typename T2 = void, typename T3 = void> struct DataRef {
        u8 refType;
        u8 dataType;
        u16 reserved;
        u32 value;
    };

    template <typename T> struct Table {
        u32 count;
        T items[1];
    };

    template <typename T0, typename T1, typename T2, typename T3>
    static const T0* GetDataRefAddress0(const DataRef<T0, T1, T2, T3>& ref, const void* base) {
        return static_cast<const T0*>(GetDataRefAddressImpl(static_cast<RefType>(ref.refType), ref.value, base));
    }
    template <typename T0, typename T1, typename T2, typename T3>
    static const T1* GetDataRefAddress1(const DataRef<T0, T1, T2, T3>& ref, const void* base) {
        return static_cast<const T1*>(GetDataRefAddressImpl(static_cast<RefType>(ref.refType), ref.value, base));
    }
    template <typename T0, typename T1, typename T2, typename T3>
    static const T2* GetDataRefAddress2(const DataRef<T0, T1, T2, T3>& ref, const void* base) {
        return static_cast<const T2*>(GetDataRefAddressImpl(static_cast<RefType>(ref.refType), ref.value, base));
    }
    template <typename T0, typename T1, typename T2, typename T3>
    static const T3* GetDataRefAddress3(const DataRef<T0, T1, T2, T3>& ref, const void* base) {
        return static_cast<const T3*>(GetDataRefAddressImpl(static_cast<RefType>(ref.refType), ref.value, base));
    }

    static u16 ReadBigEndian(u16 value) { return value; }
    static u32 ReadBigEndian(u32 value) { return value; }

    static float CalcPitchRatio(int pitch); // In 1/256 of a semitone
    static float CalcVolumeRatio(float decibels);
    static float CalcPanRatio(float pan, const PanInfo& info);
    static float CalcSurroundPanRatio(float pan, const PanInfo& info);
    static int CalcLpfFreq(float scale);
    static void GetRemoteFilterCoefs(int filter, u16* b0, u16* b1, u16* b2, u16* a1, u16* a2);
    static u16 CalcRandom();

private:
    enum {
        SEMITONE_MAX = 12,
        MICROTONE_MAX = 256,
        VOLUME_MIN = -904, // In 1/10 of a decibel
        VOLUME_MAX = 60,
        VOLUME_TABLE_SIZE = VOLUME_MAX - VOLUME_MIN + 1,
        PAN_TABLE_MAX = 256,
        LPF_TABLE_SIZE = 24,
        REMOTE_FILTER_MAX = 127,
    };

    static const void* GetDataRefAddressImpl(RefType type, u32 value, const void* base);

    static const float LPF_START;
    static const u16 sLpfFrequencies[LPF_TABLE_SIZE];
    static const float sNoteRatios[SEMITONE_MAX];
    static const float sPitchRatios[MICROTONE_MAX];
    static const float sVolumeRatios[VOLUME_TABLE_SIZE];
    static const float sPanSqrt[PAN_TABLE_MAX + 1];
    static const float sPanSinCos[PAN_TABLE_MAX + 1];
    static const float sPanLinear[PAN_TABLE_MAX + 1];
    static const float* sPanTables[PAN_CURVE_NUM];
    static const u16 sRemoteFilters[REMOTE_FILTER_MAX + 1][5];
};

struct ChannelParam {
    void* data;
    AdpcmParam adpcmParam;
    AdpcmLoopParam adpcmLoopParam;
};

// A sound in memory. The positions are in samples.
struct WaveInfo {
    SampleFormat format;
    bool isLoop;
    int channelCount;
    int sampleRate;
    u32 loopStart;
    u32 loopEnd;
    ChannelParam channels[CHANNEL_MAX];
};

// A sound of one or two channels, with an AxVoice for each output of each channel
class Voice : public DisposeCallback {
    friend class VoiceManager;

public:
    enum VoiceCallbackStatus {
        CALLBACK_STATUS_FINISH_WAVE,
        CALLBACK_STATUS_CANCEL,
        CALLBACK_STATUS_DROP_VOICE,
        CALLBACK_STATUS_DROP_DSP,
    };

    typedef void (*VoiceCallback)(Voice* voice, VoiceCallbackStatus status, void* arg);

    // What changed and has to go to the AxVoices
    enum VoiceSyncFlag {
        SYNC_AX_SRC_INITIAL = 1 << 0,
        SYNC_AX_VOICE = 1 << 1,
        SYNC_AX_SRC = 1 << 2,
        SYNC_AX_VE = 1 << 3,
        SYNC_AX_MIX = 1 << 4,
        SYNC_AX_LPF = 1 << 5,
        SYNC_AX_REMOTE = 1 << 7,
        SYNC_AX_BIQUAD = 1 << 8,
    };

    enum {
        OUT_MAX = 4,
        PRIORITY_MAX = 255,
        REMOTE_FILTER_MAX = 127,
    };

    static const float SEND_MAX;
    static const float SEND_MIN;
    static const float BIQUAD_VALUE_MAX;
    static const float BIQUAD_VALUE_MIN;
    static const float PAN_CENTER;
    static const float PAN_RIGHT;
    static const float PAN_LEFT;
    static const float VOLUME_MAX;
    static const float VOLUME_MIN;

    Voice();
    virtual ~Voice();
    virtual void InvalidateData(const void*, const void*) {}
    virtual void InvalidateWaveData(const void* start, const void* end);

    int GetPriority() const { return priority_; }
    int GetAxVoiceCount() const { return channelCount_ * outCount_; }
    bool IsActive() const { return voices_[0][0] != NULL; }
    bool IsPlayFinished() const { return IsActive() && voices_[0][0]->IsPlayFinished(); }
    bool IsRun() const { return IsActive() && voices_[0][0]->IsRun(); }

    void InitParam(int channelCount, int outCount, VoiceCallback callback, void* callbackArg);
    void StopFinished();
    void Calc();
    void Update();
    bool Acquire(int channelCount, int outCount, int priority, VoiceCallback callback, void* callbackArg);
    void Free();
    void Setup(const WaveInfo& wave, u32 offset);
    void Start();
    void Stop();
    void Pause(bool pause);

    SampleFormat GetFormat() const;
    void SetVolume(float volume);
    void SetVeVolume(float volume, float startVolume);
    void SetPitch(float pitch);
    void SetPanMode(PanMode mode);
    void SetPanCurve(PanCurve curve);
    void SetPan(float pan);
    void SetSurroundPan(float pan);
    void SetLpfFreq(float frequency);
    void SetBiquadFilter(int type, float value);
    void SetRemoteFilter(int filter);
    void SetOutputLine(int lines); // From OutputLineFlag
    void SetMainOutVolume(float volume);
    void SetMainSend(float send);
    void SetFxSend(AuxBus bus, float send);
    void SetRemoteOutVolume(int remote, float volume);
    void SetVoiceOutParam(int out, const VoiceOutParam& param);
    void SetVoiceOutParamPitchDisableFlag(bool isDisabled) { isOutPitchDisabled_ = isDisabled; }
    void SetPriority(int priority);
    void UpdateVoicesPriority();
    void SetAdpcmLoop(int channel, const AdpcmLoopParam* param);
    u32 GetCurrentPlayingSample() const;
    void SetLoopStart(int channel, const void* base, u32 samples);
    void SetLoopEnd(int channel, const void* base, u32 samples);
    void SetLoopFlag(bool isLoop);
    void StopAtPoint(int channel, const void* base, u32 samples);
    void SetVoiceType(AxVoice::VoiceType type);

private:
    void CalcAxSrc(bool isFirst);
    void CalcAxVe();
    bool CalcAxMix();
    void CalcAxLpf();
    void CalcAxBiquadFilter();
    void CalcAxRemoteFilter();
    void SyncAxVoice();
    void ResetDelta();
    static void AxVoiceCallbackFunc(AxVoice* dropped, AxVoice::AxVoiceCallbackStatus status, void* arg);
    void TransformDpl2Pan(float* outPan, float* outSurroundPan, float pan, float surroundPan);
    void CalcMixParam(int channel, int out, AxVoice::MixParam* mix, AxVoice::RemoteMixParam* remoteMix);
    void RunAllAxVoice();
    void StopAllAxVoice();

    AxVoice* voices_[CHANNEL_MAX][OUT_MAX];
    VoiceOutParam outs_[OUT_MAX];
    int channelCount_;
    int outCount_;
    VoiceCallback callback_;
    void* callbackArg_;
    bool isActive_;
    bool isStarting_;
    bool isStarted_;
    bool isPaused_;
    bool isPausing_;
    bool isOutPitchDisabled_;
    u16 sync_; // From VoiceSyncFlag
    u8 remoteFilter_;
    u8 biquadType_;
    int priority_;
    float pan_;
    float surroundPan_;
    float lpfFrequency_;
    float biquadValue_;
    int outputLines_;
    float mainOutVolume_;
    float mainSend_;
    float fxSends_[AUX_BUS_NUM];
    float remoteOutVolumes_[REMOTE_MAX];
    float pitch_;
    float volume_;
    float startVolume_;
    float targetVolume_;
    PanMode panMode_;
    PanCurve panCurve_;

public:
    ut::LinkListNode managerNode;

    typedef ut::LinkList<Voice, 0xFC> LinkList;
};

// Owns all the voices. When there are not enough, the one with the lowest priority stops.
class VoiceManager {
public:
    static VoiceManager& GetInstance();

    u32 GetRequiredMemSize(int voiceCount);
    void Setup(void* memory, u32 size);
    void Shutdown();
    void StopAllVoices();
    Voice* AllocVoice(int channelCount, int outCount, int priority, Voice::VoiceCallback callback, void* callbackArg);
    void FreeVoice(Voice* voice);
    void UpdateAllVoices();
    void NotifyVoiceUpdate();
    void ChangeVoicePriority(Voice* voice);
    void UpdateAllVoicesSync(u32 sync);
    const Voice::LinkList& GetVoiceList() const { return voices_; }

private:
    VoiceManager();

    void AppendVoiceList(Voice* voice);
    void RemoveVoiceList(Voice* voice);
    void UpdateEachVoicePriority(const Voice::LinkList::Iterator& begin, const Voice::LinkList::Iterator& end);
    int DropLowestPriorityVoice(int priority);

    bool isInitialized_;
    Voice::LinkList voices_; // Starts with the lowest priority
    Voice::LinkList freeVoices_;
};

// Who gave the position of a sound in memory, and has to know when it ends
class WaveDataLocationCallback {
public:
    virtual const WaveInfo* GetWaveInfo();
    virtual void ReleaseWaveInfo(const WaveInfo* wave);
};

// A note: a voice with an envelope and an oscillator
class Channel {
public:
    enum ChannelCallbackStatus {
        CALLBACK_STATUS_STOPPED,
        CALLBACK_STATUS_DROP,
        CALLBACK_STATUS_FINISH,
        CALLBACK_STATUS_CANCEL,
    };

    typedef void (*ChannelCallback)(Channel* channel, ChannelCallbackStatus status, u32 arg);

    enum LfoTarget {
        LFO_TARGET_PITCH,
        LFO_TARGET_VOLUME,
        LFO_TARGET_PAN,
    };

    enum {
        KEY_INIT = 60,
        PRIORITY_RELEASE = 1,
        SILENCE_VOLUME_MAX = 255,
    };

    Channel();
    ~Channel();

    static Channel* AllocChannel(int channelCount, int outCount, int priority, ChannelCallback callback,
                                 u32 callbackArg);
    static void FreeChannel(Channel* channel);

    void InitParam(ChannelCallback callback, u32 callbackArg);
    void Update(bool isPeriodic);
    void Start(const WaveInfo& wave, int length, u32 offset);
    void Release();
    void NoteOff();
    void Stop();
    void UpdateSweep(int count);
    void SetSweepParam(float pitch, int time, bool isAuto);
    float GetSweepValue() const;
    void SetBiquadFilter(int type, float value);

    void SetAttack(int attack) { envelope_.SetAttack(attack); }
    void SetHold(int hold) { envelope_.SetHold(hold); }
    void SetDecay(int decay) { envelope_.SetDecay(decay); }
    void SetSustain(int sustain) { envelope_.SetSustain(sustain); }
    void SetRelease(int release) { envelope_.SetRelease(release); }
    void SetLfoParam(const LfoParam& param) { lfo_.SetParam(param); }
    void SetLfoTarget(LfoTarget target) { lfoTarget_ = target; }
    void SetReleasePriorityFix(bool fix) { isReleasePriorityFixed_ = fix; }
    void SetReleaseIgnore(bool ignore) { ignoresRelease_ = ignore; }
    void Pause(bool pause) {
        isPaused_ = pause;
        voice_->Pause(pause);
    }

    bool IsRelease() const { return envelope_.GetStatus() == EnvGenerator::STATUS_RELEASE; }
    bool IsPause() const { return isPaused_ != false; }
    bool IsActive() const { return isActive_; }
    bool IsAutoUpdateSweep() const { return isSweepAuto_; }
    Voice* GetVoice() const { return voice_; }

    void SetUserVolume(float volume) { userVolume_ = volume; }
    void SetUserPitch(float pitch) { userPitch_ = pitch; }
    void SetUserPitchRatio(float ratio) { userPitchRatio_ = ratio; }
    void SetUserPan(float pan) { userPan_ = pan; }
    void SetUserSurroundPan(float pan) { userSurroundPan_ = pan; }
    void SetUserLpfFreq(float frequency) { userLpfFrequency_ = frequency; }
    void SetRemoteFilter(int filter) { remoteFilter_ = filter; }
    void SetOutputLine(int lines) { outputLines_ = lines; }
    void SetMainOutVolume(float volume) { mainOutVolume_ = volume; }
    void SetMainSend(float send) { mainSend_ = send; }
    void SetFxSend(AuxBus bus, float send) { fxSends_[bus] = send; }
    void SetRemoteOutVolume(int remote, float volume) { remoteOutVolumes_[remote] = volume; }
    void SetVoiceOutParam(int out, const VoiceOutParam& param) { voice_->SetVoiceOutParam(out, param); }

    int GetLength() const { return length_; }
    void SetLength(int length) { length_ = length; }
    void SetKey(int key) { key_ = key; }
    void SetOriginalKey(int key) { originalKey_ = key; }
    void SetInitVolume(float volume) { startVolume_ = volume; }
    void SetInitPan(float pan) { startPan_ = pan; }
    void SetInitSurroundPan(float pan) { startSurroundPan_ = pan; }
    void SetTune(float tune) { tune_ = tune; }
    void SetSilence(bool isSilent, int time) { silenceVolume_.SetTarget(isSilent ? 0 : SILENCE_VOLUME_MAX, time); }
    void SetPanMode(PanMode mode) { panMode_ = mode; }
    void SetPanCurve(PanCurve curve) { panCurve_ = curve; }
    int GetAlternateAssignId() const { return alternateAssign_; }
    void SetAlternateAssignId(int id) { alternateAssign_ = id; }
    void SetWaveDataLocationCallback(WaveDataLocationCallback* callback, const WaveInfo* wave) {
        waveCallback_ = callback;
        wave_ = wave;
    }
    Channel* GetNextTrackChannel() const { return nextTrackChannel_; }
    void SetNextTrackChannel(Channel* channel) { nextTrackChannel_ = channel; }

private:
    static void VoiceCallbackFunc(Voice* voice, Voice::VoiceCallbackStatus status, void* arg);

    EnvGenerator envelope_;
    Lfo lfo_;
    u8 lfoTarget_;
    bool isPaused_;
    bool isActive_;
    bool isAllocated_;
    bool isSweepAuto_;
    bool isReleasePriorityFixed_;
    u8 ignoresRelease_;
    u8 biquadType_;
    u8 remoteFilter_;
    float userVolume_;
    float userPitchRatio_;
    float userPan_;
    float userSurroundPan_;
    float userLpfFrequency_;
    float biquadValue_;
    int outputLines_;
    float mainOutVolume_;
    float mainSend_;
    float fxSends_[AUX_BUS_NUM];
    float remoteOutVolumes_[REMOTE_MAX];
    float userPitch_;
    float sweepPitch_;
    int sweepCounter_;
    int sweepLength_;
    float startVolume_;
    float startPan_;
    float startSurroundPan_;
    float tune_;
    MoveValue<u8, u16> silenceVolume_;
    int key_;
    int originalKey_;
    int length_;
    PanMode panMode_;
    PanCurve panCurve_;
    int alternateAssign_;
    ChannelCallback callback_;
    u32 callbackArg_;
    WaveDataLocationCallback* waveCallback_;
    const WaveInfo* wave_;
    Voice* voice_;
    Channel* nextTrackChannel_;

public:
    ut::LinkListNode node;
};

class ChannelManager {
    friend class Channel;

public:
    static ChannelManager& GetInstance();

    u32 GetRequiredMemSize(int channelCount);
    void Setup(void* memory, u32 size);
    void Shutdown();
    void UpdateAllChannel();

private:
    typedef ut::LinkList<Channel, 0xD8> ChannelList;

    ChannelManager();

    Channel* Alloc();
    void Free(Channel* channel);

    InstancePool<Channel> pool_;
    ChannelList channels_;
    bool isInitialized_;
    u32 channelCount_;
    void* memory_;
    u32 memorySize_;
};

// Decodes the next sample of a sound
s16 DecodeDspAdpcm(AXPBADPCM* state, u8 bits);

} // namespace detail
} // namespace snd
} // namespace nw4r

#endif
