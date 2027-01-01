#ifndef NW4R_SND_SEQUENCE_H
#define NW4R_SND_SEQUENCE_H

#include "nw4r/snd_files.h"
#include "nw4r/snd_sound.h"
#include "nw4r/snd_thread.h"
#include "nw4r/ut_stream.h"

// The music: sequences of notes, in the MML format

namespace nw4r {
namespace snd {

enum SeqMute {
    MUTE_OFF,
    MUTE_NO_STOP,
    MUTE_RELEASE,
    MUTE_STOP,
};

class SeqSoundHandle;

// The variables that a music and the game can share
struct SeqUserprocCallbackParam {
    volatile s16* localVariable;
    volatile s16* globalVariable;
    volatile s16* trackVariable;
    bool cmpFlag;
};

namespace detail {

class MmlParser;
class SeqPlayer;

// One track of the music
class SeqTrack {
public:
    enum {
        CALL_STACK_DEPTH = 3,
        VARIABLE_NUM = 16,
        ENVELOPE_MAX = 127,
        ENVELOPE_INVALID = 255, // Uses the value of the bank
    };

    enum ParseResult {
        PARSE_RESULT_CONTINUE,
        PARSE_RESULT_FINISH,
    };

    // Where a call or a loop returns to
    struct CallStack {
        bool isLoop;
        u8 loopCount;
        const u8* address;
    };

    struct ParserTrackParam {
        const u8* base;
        const u8* current;
        bool cmpFlag;
        bool noteWait; // A note makes the track wait until its end
        bool tie;
        bool isMonophonic;
        CallStack callStack[CALL_STACK_DEPTH];
        u8 callStackDepth;
        s32 wait;
        bool isMuted;
        bool isSilent;
        bool waitsNoteFinish;
        bool hasPortamento;
        bool hasDamper;
        int bank;
        int program;
        LfoParam lfo;
        u8 lfoTarget;
        float sweepPitch;
        MoveValue<u8, s16> volume;
        MoveValue<s8, s16> pan;
        MoveValue<s8, s16> surroundPan;
        MoveValue<s8, s16> pitchBend;
        u8 volume2;
        u8 velocityRange;
        u8 bendRange;
        s8 startPan;
        s8 transpose;
        u8 priority;
        u8 portamentoKey;
        u8 portamentoTime;
        u8 attack;
        u8 decay;
        u8 sustain;
        u8 release;
        s16 hold;
        u8 mainSend;
        u8 fxSends[AUX_BUS_NUM];
        u8 biquadType;
        float lpfFrequency;
        float biquadValue;
    };

    SeqTrack();
    virtual ~SeqTrack();
    virtual ParseResult Parse(bool doNoteOn) = 0;

    void InitParam();
    void SetSeqData(const void* base, s32 offset);
    void Open();
    void Close();
    bool IsOpened() const { return isOpen_; }
    ParserTrackParam& GetParserTrackParam() { return params_; }
    volatile s16* GetVariablePtr(int index);
    SeqPlayer* GetSeqPlayer() { return player_; }
    void SetSeqPlayer(SeqPlayer* player) { player_ = player; }
    u8 GetPlayerTrackNo() const { return number_; }
    void SetPlayerTrackNo(int number);
    Channel* GetLastChannel() const { return channels_; }

    void SetVolume(float volume);
    void SetPitch(float pitch);
    void SetPan(float pan);
    void SetSurroundPan(float pan);
    void SetPanRange(float range);
    void SetMute(SeqMute mute);
    void SetSilence(bool isSilent, int fadeTime);
    void SetLpfFreq(float frequency);
    void SetBiquadFilter(int type, float value);
    void SetModDepth(float depth);
    void SetModSpeed(float speed);
    void SetTrackVariable(int index, s16 value);

    void AddChannel(Channel* channel);
    void UpdateChannelLength();
    void UpdateChannelParam();
    void UpdateChannelRelease(Channel* channel);
    void ReleaseAllChannel(int release);
    void PauseAllChannel(bool pause);
    void StopAllChannel();
    void FreeAllChannel();
    Channel* NoteOn(int key, int velocity, s32 length, bool tie);
    int ParseNextTick(bool doNoteOn);

    static void ChannelCallbackFunc(Channel* channel, Channel::ChannelCallbackStatus status, u32 arg);

private:
    u8 number_;
    bool isOpen_;
    float volume_;
    float pitch_;
    float pan_;
    float surroundPan_;
    float panRange_;
    ParserTrackParam params_;
    volatile s16 variables_[VARIABLE_NUM];
    SeqPlayer* player_;
    Channel* channels_;
};

class SeqTrackAllocator {
public:
    virtual ~SeqTrackAllocator() {}
    virtual SeqTrack* AllocTrack(SeqPlayer* player) = 0;
    virtual void FreeTrack(SeqTrack* track) = 0;
    virtual int GetAllocatableTrackCount() const = 0;
};

class NoteOnCallback {
public:
    virtual ~NoteOnCallback() {}
    virtual Channel* NoteOn(SeqPlayer* player, int bank, const NoteOnInfo& info) = 0;
};

// Plays the tracks of a music
class SeqPlayer : public BasicPlayer, public DisposeCallback, public SoundThread::PlayerCallback {
public:
    enum {
        TRACK_NUM = 16,
        VARIABLE_NUM = 16,
        GLOBAL_VARIABLE_NUM = 16,
        VARIABLE_DEFAULT = -1,
        TEMPO_DEFAULT = 120,
        TIMEBASE_DEFAULT = 48,
        SKIP_TICK_MAX = 768, // In each frame
    };

    enum OffsetType {
        OFFSET_TYPE_TICK,
        OFFSET_TYPE_MILLISEC,
    };

    enum SetupResult {
        SETUP_SUCCESS,
        SETUP_ERR_CANNOT_ALLOCATE_TRACK,
        SETUP_ERR_UNKNOWN,
    };

    struct ParserPlayerParam {
        u8 volume;
        u8 priority;
        u8 timebase;
        u16 tempo;
        NoteOnCallback* callback;
    };

    typedef void (*SeqUserprocCallback)(u16 id, SeqUserprocCallbackParam* param, void* arg);

    SeqPlayer();
    virtual ~SeqPlayer();

    virtual bool Start();
    virtual void Stop();
    virtual void Pause(bool pause);
    virtual bool IsActive() const { return isActive_; }
    virtual bool IsStarted() const { return isStarted_; }
    virtual bool IsPause() const { return isPaused_; }
    virtual void InvalidateData(const void* start, const void* end);
    virtual void InvalidateWaveData(const void*, const void*) {}
    virtual void ChannelCallback(Channel*) {}
    virtual void OnUpdateFrameSoundThread() { Update(); }
    virtual void OnShutdownSoundThread() { Stop(); }

    static void InitSeqPlayer();

    SetupResult Setup(SeqTrackAllocator* allocator, u32 trackMask, int outCount, NoteOnCallback* callback);
    void SetSeqData(const void* base, s32 offset);
    void Update();
    void Skip(OffsetType type, int offset);
    void Shutdown();

    bool IsReleasePriorityFix() const { return isReleasePriorityFixed_; }
    void SetReleasePriorityFix(bool fix);
    float GetPanRange() const { return panRange_; }
    int GetVoiceOutCount() const { return outCount_; }
    ParserPlayerParam& GetParserPlayerParam() { return params_; }
    u32 GetTickCounter() const { return tickCount_; }
    void SetTempoRatio(float ratio);
    void SetChannelPriority(int priority);

    SeqTrack* GetPlayerTrack(int index);
    void SetPlayerTrack(int index, SeqTrack* track);
    void SetTrackMute(u32 trackMask, SeqMute mute);
    void SetTrackSilence(u32 trackMask, bool isSilent, int fadeTime);
    void SetTrackVolume(u32 trackMask, float volume);

    volatile s16* GetVariablePtr(int index);
    s16 GetLocalVariable(int index) const;
    void SetLocalVariable(int index, s16 value);
    static void SetGlobalVariable(int index, s16 value);

    void SetSeqUserprocCallback(SeqUserprocCallback callback, void* arg);
    void CallSeqUserprocCallback(u16 id, SeqTrack* track);
    Channel* NoteOn(int bank, const NoteOnInfo& info);

private:
    void InitParam(int outCount, NoteOnCallback* callback);
    void UpdateChannelParam();
    void CloseTrack(int index);
    void FinishPlayer();
    int ParseNextTick(bool doNoteOn);
    void UpdateTick(int time);
    void SkipTick();

    float CalcTickPerMinute() const { return params_.timebase * params_.tempo * tempoRatio_; }
    float CalcTickPerMsec() const { return CalcTickPerMinute() / (60 * 1000); }

    template <typename T> void SetTrackParam(u32 trackMask, void (SeqTrack::*setter)(T), T value) {
        ut::AutoInterruptLock lock;
        for (int i = 0; i < TRACK_NUM && trackMask != 0; trackMask >>= 1, i++) {
            if (trackMask & 1) {
                SeqTrack* track = GetPlayerTrack(i);
                if (track != NULL) {
                    (track->*setter)(value);
                }
            }
        }
    }
    template <typename T, typename U>
    void SetTrackParam(u32 trackMask, void (SeqTrack::*setter)(T, U), T value, U value2) {
        ut::AutoInterruptLock lock;
        for (int i = 0; i < TRACK_NUM && trackMask != 0; trackMask >>= 1, i++) {
            if (trackMask & 1) {
                SeqTrack* track = GetPlayerTrack(i);
                if (track != NULL) {
                    (track->*setter)(value, value2);
                }
            }
        }
    }

    static s16 sGlobalVariables[GLOBAL_VARIABLE_NUM];

    bool isActive_;
    bool isStarted_;
    bool isPaused_;
    bool isReleasePriorityFixed_;
    float panRange_;
    float tempoRatio_;
    float tickFraction_;
    u32 skipTicks_;
    float skipTime_;
    int outCount_;
    ParserPlayerParam params_;
    SeqTrackAllocator* allocator_;
    SeqUserprocCallback userCallback_;
    void* userCallbackArg_;
    SeqTrack* tracks_[TRACK_NUM];
    volatile s16 variables_[VARIABLE_NUM];
    u32 tickCount_;
};

// The library can also play MIDI, but the game does not use it
class MidiSeqPlayer : public SeqPlayer {
private:
    MidiSeqPlayer();

    virtual void ChannelCallback(Channel*) {}
};

class MmlSeqTrack : public SeqTrack {
public:
    MmlSeqTrack();

    virtual ParseResult Parse(bool doNoteOn);

    void SetMmlParser(const MmlParser* parser) { parser_ = parser; }

private:
    const MmlParser* parser_;
};

// Reads the commands of a track
class MmlParser {
public:
    enum {
        TEMPO_MIN = 0,
        TEMPO_MAX = 1023,
        PAN_CENTER = 64,
    };

    virtual void CommandProc(MmlSeqTrack* track, u32 command, s32 arg1, s32 arg2) const;
    virtual Channel* NoteOnCommandProc(MmlSeqTrack* track, int key, int velocity, s32 length, bool tie) const;

    MmlSeqTrack::ParseResult Parse(MmlSeqTrack* track, bool doNoteOn) const;
    volatile s16* GetVariablePtr(SeqPlayer* player, SeqTrack* track, int index) const;
    static void EnablePrintVar(bool enable) { sIsPrintVarEnabled = enable; }
    static u32 ParseAllocTrack(const void* base, u32 offset, u32* trackMask);

private:
    // How the file has the argument of a command
    enum ArgType {
        ARG_NONE,
        ARG_U8,
        ARG_S16,
        ARG_VMIDI, // As many bytes as it needs
        ARG_RANDOM,
        ARG_VARIABLE,
    };

    // Below 0x80, they are notes
    enum Command {
        COMMAND_MASK = 0x80,
        COMMAND_GROUP_MASK = 0xF0,
        COMMAND_MAX = 0xFF,

        COMMAND_WAIT = 0x80,
        COMMAND_PROGRAM,
        COMMAND_OPEN_TRACK = 0x88,
        COMMAND_JUMP,
        COMMAND_CALL,
        // These change how to read the next one
        COMMAND_RANDOM = 0xA0,
        COMMAND_VARIABLE,
        COMMAND_IF,
        COMMAND_ARG2_S16,
        COMMAND_ARG2_RANDOM,
        COMMAND_ARG2_VARIABLE,
        COMMAND_TIMEBASE = 0xB0,
        COMMAND_ENV_HOLD,
        COMMAND_MONOPHONIC,
        COMMAND_VELOCITY_RANGE,
        COMMAND_BIQUAD_TYPE,
        COMMAND_BIQUAD_VALUE,
        COMMAND_PAN = 0xC0,
        COMMAND_VOLUME,
        COMMAND_PLAYER_VOLUME,
        COMMAND_TRANSPOSE,
        COMMAND_PITCH_BEND,
        COMMAND_BEND_RANGE,
        COMMAND_PRIORITY,
        COMMAND_NOTE_WAIT,
        COMMAND_TIE,
        COMMAND_PORTAMENTO,
        COMMAND_LFO_DEPTH,
        COMMAND_LFO_SPEED,
        COMMAND_LFO_TARGET,
        COMMAND_LFO_RANGE,
        COMMAND_PORTAMENTO_SWITCH,
        COMMAND_PORTAMENTO_TIME,
        COMMAND_ATTACK = 0xD0,
        COMMAND_DECAY,
        COMMAND_SUSTAIN,
        COMMAND_RELEASE,
        COMMAND_LOOP_START,
        COMMAND_VOLUME2,
        COMMAND_PRINT_VARIABLE,
        COMMAND_SURROUND_PAN,
        COMMAND_LPF_FREQUENCY,
        COMMAND_FX_SEND_A,
        COMMAND_FX_SEND_B,
        COMMAND_MAIN_SEND,
        COMMAND_START_PAN,
        COMMAND_MUTE,
        COMMAND_FX_SEND_C,
        COMMAND_DAMPER,
        COMMAND_LFO_DELAY = 0xE0,
        COMMAND_TEMPO,
        COMMAND_SWEEP_PITCH = 0xE3,
        COMMAND_EXTENDED = 0xF0,
        COMMAND_RESET_ENVELOPE = 0xFB,
        COMMAND_LOOP_END,
        COMMAND_RETURN,
        COMMAND_ALLOC_TRACK,
        COMMAND_END,
    };

    // They change or compare the variables
    enum ExtendedCommand {
        EXTENDED_MAX = 0xFFFF,

        EXTENDED_GROUP_ARITHMETIC = 0x80,
        EXTENDED_SET = 0x80,
        EXTENDED_ADD,
        EXTENDED_SUBTRACT,
        EXTENDED_MULTIPLY,
        EXTENDED_DIVIDE,
        EXTENDED_SHIFT,
        EXTENDED_RANDOM,
        EXTENDED_AND,
        EXTENDED_OR,
        EXTENDED_XOR,
        EXTENDED_NOT,
        EXTENDED_MODULO,
        EXTENDED_GROUP_COMPARE = 0x90,
        EXTENDED_EQUAL = 0x90,
        EXTENDED_GREATER_EQUAL,
        EXTENDED_GREATER,
        EXTENDED_LESS_EQUAL,
        EXTENDED_LESS,
        EXTENDED_NOT_EQUAL,
        EXTENDED_USER_PROC = 0xE0,
    };

    u8 ReadByte(const u8** data) const { return *(*data)++; }
    u16 Read16(const u8** data) const;
    u32 Read24(const u8** data) const;
    s32 ReadVar(const u8** data) const;
    s32 ReadArg(const u8** data, SeqPlayer* player, SeqTrack* track, ArgType type) const;

    static bool sIsPrintVarEnabled;
};

class MmlSeqTrackAllocator : public SeqTrackAllocator {
public:
    explicit MmlSeqTrackAllocator(MmlParser* parser) : parser_(parser) {}

    virtual SeqTrack* AllocTrack(SeqPlayer* player);
    virtual void FreeTrack(SeqTrack* track);
    virtual int GetAllocatableTrackCount() const { return pool_.Count(); }

    u32 Create(void* memory, u32 size);
    void Destroy(void* memory, u32 size);

private:
    MmlParser* parser_;
    InstancePool<MmlSeqTrack> pool_;
};

// A music that is playing
class SeqSound : public BasicSound {
    friend class nw4r::snd::SeqSoundHandle;

public:
    typedef ut::LinkList<SeqSound, 0xF0> PriorityList;

    class SeqLoadTask : public Task {
    public:
        typedef void (*Callback)(bool isOk, const void* base, void* arg);

        SeqLoadTask();

        virtual void Execute();
        virtual void Cancel();
        virtual void OnCancel();

        ut::FileStream* stream;
        void* buffer;
        int bufferSize;
        Callback callback;
        void* callbackArg;
    };

    SeqSound(SoundInstanceManager<SeqSound>* manager, int priority, int ambientPriority);

    virtual const ut::detail::RuntimeTypeInfo* GetRuntimeTypeInfo() const { return &typeInfo; }
    virtual void Shutdown();
    virtual bool IsPrepared() const { return isPrepared_; }
    virtual bool IsAttachedTempSpecialHandle();
    virtual void DetachTempSpecialHandle();
    virtual void InitParam();
    virtual BasicPlayer& GetBasicPlayer() { return seqPlayer_; }
    virtual const BasicPlayer& GetBasicPlayer() const { return seqPlayer_; }
    virtual void OnUpdatePlayerPriority();

    SeqPlayer::SetupResult Setup(SeqTrackAllocator* allocator, u32 trackMask, NoteOnCallback* callback);
    void Prepare(const void* base, s32 offset, SeqPlayer::OffsetType startType, int startOffset);
    void Prepare(ut::FileStream* stream, s32 offset, SeqPlayer::OffsetType startType, int startOffset);
    void* GetFileStreamBuffer() { return streamBuffer_; }
    s32 GetFileStreamBufferSize() { return sizeof(streamBuffer_); }

    void Skip(SeqPlayer::OffsetType type, int offset);
    void SetTempoRatio(float ratio);
    void SetChannelPriority(int priority);
    void SetReleasePriorityFix(bool fix);
    void SetSeqUserprocCallback(SeqPlayer::SeqUserprocCallback callback, void* arg);
    void SetTrackMute(u32 trackMask, SeqMute mute);
    void SetTrackSilence(u32 trackMask, bool isSilent, int fadeTime);
    void SetTrackVolume(u32 trackMask, float volume);
    bool ReadVariable(int index, s16* value) const;
    bool WriteVariable(int index, s16 value);
    static bool WriteGlobalVariable(int index, s16 value);
    bool WriteTrackVariable(int track, int index, s16 value);
    u32 GetTick() const;

    static ut::detail::RuntimeTypeInfo typeInfo;

private:
    bool LoadData(SeqLoadTask::Callback callback, void* arg);
    static void NotifyLoadAsyncEndSeqData(bool isOk, const void* base, void* arg);

    SeqPlayer seqPlayer_;
    SeqSoundHandle* tempSpecialHandle_;
    SoundInstanceManager<SeqSound>* manager_;
    s32 dataOffset_;
    SeqPlayer::OffsetType startType_;
    int startOffset_;
    volatile bool isLoading_;
    volatile bool isPrepared_;
    ut::FileStream* stream_;
    int streamBuffer_[128];
    SeqLoadTask loadTask_;
};

} // namespace detail

// A handle with what only a music can do
class SeqSoundHandle : private ut::NonCopyable {
public:
    explicit SeqSoundHandle(SoundHandle* handle);
    ~SeqSoundHandle() { DetachSound(); }

    void DetachSound();
    bool IsAttachedSound() const { return sound_ != NULL; }

private:
    detail::SeqSound* sound_;
};

} // namespace snd
} // namespace nw4r

#endif
