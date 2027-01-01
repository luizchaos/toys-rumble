#ifndef NW4R_SND_STREAM_H
#define NW4R_SND_STREAM_H

#include "nw4r/snd_files.h"
#include "nw4r/snd_sound.h"
#include "nw4r/snd_thread.h"
#include "nw4r/ut_stream.h"

// The long sounds, that come from the disc while they play

namespace nw4r {
namespace snd {

class StrmSoundHandle;

struct StrmDataInfo {
    bool isLoop;
    int sampleRate;
    u32 loopStart;
    u32 loopEnd;
};

namespace detail {

// The buffers of the channels, all with the same size
class StrmBufferPool {
public:
    void Setup(void* memory, u32 size, int count);
    void Shutdown();
    void* Alloc();
    void Free(void* block);
    u32 GetBlockSize() const { return blockSize_; }

private:
    enum {
        BLOCK_MAX = 32,
        BITS_PER_BYTE = 8,
    };

    void* memory_;
    u32 size_;
    u32 blockSize_;
    int blockCount_;
    int usedCount_;
    u8 usedFlags_[BLOCK_MAX / BITS_PER_BYTE];
};

struct StrmChannel {
    void* buffer;
    AdpcmParam adpcmParam;
    AdpcmLoopParam adpcmLoopParam;
    u16 predScale; // Of the first block of the buffer
};

// A stream (.brstm)
struct StrmFile {
    enum {
        SIGNATURE = 'RSTM',
        VERSION = 0x0100,
    };

    enum Format {
        FORMAT_PCM8,
        FORMAT_PCM16,
        FORMAT_ADPCM,
    };

    enum { TRACK_CHANNEL_MAX = 32 };

    struct Header {
        ut::BinaryFileHeader header;
        u32 headOffset;
        u32 headSize;
        u32 adpcmOffset;
        u32 adpcmSize;
        u32 dataOffset;
        u32 dataSize;
    };

    struct DataInfo {
        u8 format;
        u8 isLoop;
        u8 channelCount;
        u8 sampleRateHigh;
        u16 sampleRate;
        u16 blockHeaderOffset;
        u32 loopStart;
        u32 loopEnd;
        u32 dataOffset;
        u32 blockCount;
        u32 blockSize;
        u32 blockSamples;
        u32 lastBlockSize;
        u32 lastBlockSamples;
        u32 lastBlockPaddedSize;
        u32 adpcmInterval;
        u32 adpcmSize;
    };

    struct TrackInfo {
        u8 channelCount;
        u8 channels[1];
    };

    struct TrackInfoEx {
        u8 volume;
        u8 pan;
        u8 padding[2];
        u32 reserved;
        u8 channelCount;
        u8 channels[1];
    };

    struct TrackTable {
        u8 count;
        u8 type; // 0: TrackInfo, 1: TrackInfoEx
        u8 padding[2];
        Util::DataRef<TrackInfo, TrackInfoEx> tracks[1];
    };

    struct AdpcmInfo {
        AdpcmParam param;
        AdpcmLoopParam loopParam;
    };

    struct ChannelInfo {
        Util::DataRef<AdpcmInfo> adpcm;
    };

    struct ChannelTable {
        u8 count;
        u8 padding[3];
        Util::DataRef<ChannelInfo> channels[1];
    };

    struct HeadBlock {
        ut::BinaryBlockHeader header;
        Util::DataRef<DataInfo> info; // The others are relative to here too
        Util::DataRef<TrackTable> tracks;
        Util::DataRef<ChannelTable> channels;
    };
};

class StrmFileReader {
    friend class StrmFileLoader;

public:
    struct StrmInfo {
        SampleFormat format;
        bool isLoop;
        int channelCount;
        int sampleRate;
        u16 blockHeaderOffset;
        u32 loopStart;
        u32 loopEnd;
        u32 dataOffset;
        u32 blockCount;
        u32 blockSize;
        u32 blockSamples;
        u32 lastBlockSize;
        u32 lastBlockSamples;
        u32 lastBlockPaddedSize;
        u32 adpcmInterval;
        u32 adpcmSize;
    };

    struct StrmTrackInfo {
        u8 volume;
        u8 pan;
        int channelCount;
        u8 channels[StrmFile::TRACK_CHANNEL_MAX];
    };

    StrmFileReader();

    void Setup(const void* file);
    bool IsAvailable() const { return header_ != NULL; }
    u32 GetAdpcBlockOffset() const {
        if (IsAvailable()) {
            return header_->adpcmOffset;
        }
        return 0;
    }
    int GetTrackCount() const;
    int GetChannelCount() const;
    bool ReadStrmInfo(StrmInfo* info) const;
    bool ReadStrmTrackInfo(StrmTrackInfo* info, int track) const;
    bool ReadAdpcmInfo(AdpcmParam* param, AdpcmLoopParam* loopParam, int channel) const;

private:
    static bool IsValidFileHeader(const void* file);
    static SampleFormat GetSampleFormatFromStrmFileFormat(u8 format);

    const StrmFile::Header* header_;
    const StrmFile::HeadBlock* head_;
};

// Reads the start of the file from the disc
class StrmFileLoader {
public:
    explicit StrmFileLoader(ut::FileStream& stream) : stream_(stream) {}

    bool LoadFileHeader(void* buffer, u32 size);
    int GetTrackCount() const;
    int GetChannelCount() const;
    bool ReadStrmInfo(StrmFileReader::StrmInfo* info) const;
    bool ReadStrmTrackInfo(StrmFileReader::StrmTrackInfo* info, int track) const;
    bool ReadAdpcmInfo(AdpcmParam* param, AdpcmLoopParam* loopParam, int channel) const;
    bool ReadAdpcBlockData(u16* yn1, u16* yn2, int block, int channelCount);

private:
    static const u32 HEADER_ALIGNED_SIZE = (sizeof(StrmFile::Header) + 31) & ~31;

    ut::FileStream& stream_;
    StrmFileReader reader_;
};

// Each channel has a buffer with some blocks of the file, which plays in a loop
class StrmPlayer : public BasicPlayer, public SoundThread::PlayerCallback {
public:
    enum {
        BUFFER_BLOCK_MAX = 32,
        STRM_CHANNEL_MAX = 16,
        STRM_TRACK_MAX = 8,
        BLOCK_SIZE_MAX = 0x2000,
        LOAD_BUFFER_SIZE = 0x4000,
    };

    enum StartOffsetType {
        START_OFFSET_TYPE_SAMPLE,
        START_OFFSET_TYPE_MILLISEC,
    };

    enum SetupResult {
        SETUP_SUCCESS,
        SETUP_ERR_CANNOT_ALLOCATE_BUFFER,
        SETUP_ERR_UNKNOWN,
    };

    struct StrmTrack {
        bool isActive;
        Voice* voice;
        StrmFileReader::StrmTrackInfo info;
        float volume;
        float pan;
    };

    class StrmHeaderLoadTask : public Task {
    public:
        StrmHeaderLoadTask();

        virtual void Execute();
        virtual void Cancel();
        virtual void OnCancel();

        StrmPlayer* player;
        ut::FileStream* stream;
        StartOffsetType startType;
        s32 startOffset;
    };

    class StrmDataLoadTask : public Task {
    public:
        typedef ut::LinkList<StrmDataLoadTask, 0x2C> LinkList;

        StrmDataLoadTask();

        virtual void Execute();
        virtual void Cancel();
        virtual void OnCancel();

        StrmPlayer* player;
        ut::FileStream* stream;
        u32 size;
        s32 offset;
        u32 blockSize;
        s32 bufferBlock;
        bool updatesAdpcmLoop;
        ut::LinkListNode node;
    };

    StrmPlayer();
    virtual ~StrmPlayer();

    virtual bool Start();
    virtual void Stop();
    virtual void Pause(bool pause);
    virtual bool IsActive() const { return isActive_; }
    virtual bool IsStarted() const { return isStarted_; }
    virtual bool IsPause() const { return isPaused_; }
    virtual void OnUpdateFrameSoundThread() { Update(); }
    virtual void OnUpdateVoiceSoundThread() { UpdateBuffer(); }
    virtual void OnShutdownSoundThread() { Stop(); }

    SetupResult Setup(StrmBufferPool* pool, int channelCount, u16 trackMask, int outCount);
    bool Prepare(ut::FileStream* stream, StartOffsetType startType, int startOffset);
    void Shutdown();
    bool IsPrepared() const { return isPrepared_; }
    StrmTrack* GetPlayerTrack(int index);
    void SetTrackVolume(u32 trackMask, float volume);
    u32 GetPlaySamplePosition() const;
    bool ReadStrmDataInfo(StrmDataInfo* info) const;

private:
    void InitParam();
    void Update();
    bool LoadHeader(ut::FileStream* stream, StartOffsetType startType, int startOffset);
    bool LoadStreamData(ut::FileStream* stream, int offset, u32 size, u32 blockSize, int bufferBlock,
                        bool updatesAdpcmLoop);
    bool SetupPlayer();
    bool AllocStrmBuffers();
    void FreeStrmBuffers();
    bool AllocVoices(int outCount);
    void FreeVoices();
    bool IsAdpcm() const { return info_.format == SAMPLE_FORMAT_DSP_ADPCM; }
    StrmChannel* GetTrackChannel(const StrmTrack& track, int channel);
    bool CheckDiskDriveError() const;
    void SetAdpcmLoopContext(int channelCount, u16* predScales);
    int CalcLoadingBufferBlockCount() const;
    bool CalcStartOffset(s32* block, u32* blockSample, s32* loopCount);
    void SetLoopEndToZeroBuffer(int bufferBlock);
    void UpdateBuffer();
    void UpdatePauseStatus();
    void UpdateLoadingBlockIndex();
    void UpdatePlayingBlockIndex();
    void UpdateLoopAddress(u32 start, u32 end);
    void UpdateDataLoopAddress(s32 endBufferBlock);
    void UpdateVoiceParams(StrmTrack* track);
    void SetTaskErrorFlag() { hasTaskError_ = true; }
    void SetTaskCancelFlag() { isTaskCancelled_ = true; }

    static u32 GetSampleByByte(u32 size, SampleFormat format);
    static void VoiceCallbackFunc(Voice* voice, Voice::VoiceCallbackStatus status, void* arg);

    static bool sIsInitialized;
    static OSMutex sLoadMutex;
    static u8 sLoadBuffer[LOAD_BUFFER_SIZE];

    StrmFileReader::StrmInfo info_;
    volatile bool isSetUp_;
    bool isActive_;
    bool isStarted_;
    bool isPrepared_;
    bool hasTaskError_;
    bool isTaskCancelled_;
    bool isLoadDelayed_;
    bool isPaused_;
    bool isVoicePaused_;
    bool waitsLoad_;
    bool isAllInBuffer_;
    bool skipsAdpcmLoop_;
    bool hasAdpcmLoop_;
    bool isPlayFinished_;
    bool isLoadFinished_;
    bool hasBuffers_;
    s32 loopCount_;
    int prepareCount_;
    int changedBlockCount_;
    int blockSize_;
    int bufferBlockCount_;
    int bufferBlockCountBase_;
    // The number of blocks of the buffer can change in each lap of it
    int loadingBufferBlockCount_;
    int loadingBufferBlock_;
    int loadingBlock_;
    int playingBufferBlockCount_;
    int playingBufferBlock_;
    int playingBlock_;
    int loopStartBlock_;
    int lastBlock_;
    int loadWaitCount_;
    StartOffsetType startType_;
    int startOffset_;
    StrmHeaderLoadTask headerTask_;
    StrmDataLoadTask::LinkList dataTasks_;
    InstancePool<StrmDataLoadTask> dataTaskPool_;
    StrmDataLoadTask dataTaskArea_[BUFFER_BLOCK_MAX];
    StrmBufferPool* bufferPool_;
    ut::FileStream* stream_;
    s32 trackCount_;
    s32 channelCount_;
    s32 outCount_;
    StrmChannel channels_[STRM_CHANNEL_MAX];
    StrmTrack tracks_[STRM_TRACK_MAX];
};

class StrmSound : public BasicSound {
    friend class nw4r::snd::StrmSoundHandle;

public:
    typedef ut::LinkList<StrmSound, 0xF0> PriorityList;

    StrmSound(SoundInstanceManager<StrmSound>* manager, int priority, int ambientPriority);

    virtual const ut::detail::RuntimeTypeInfo* GetRuntimeTypeInfo() const { return &typeInfo; }
    virtual ~StrmSound() {}
    virtual void Shutdown();
    virtual bool IsPrepared() const { return strmPlayer_.IsPrepared(); }
    virtual bool IsAttachedTempSpecialHandle();
    virtual void DetachTempSpecialHandle();
    virtual void InitParam();
    virtual BasicPlayer& GetBasicPlayer() { return strmPlayer_; }
    virtual const BasicPlayer& GetBasicPlayer() const { return strmPlayer_; }
    virtual void OnUpdatePlayerPriority();
    virtual void UpdateMoveValue();
    virtual void UpdateParam();

    StrmPlayer::SetupResult Setup(StrmBufferPool* pool, int channelCount, u16 trackMask);
    bool Prepare(StrmPlayer::StartOffsetType startType, s32 startOffset, ut::FileStream* stream);
    void* GetFileStreamBuffer() { return streamBuffer_; }
    s32 GetFileStreamBufferSize() { return sizeof(streamBuffer_); }
    void SetTrackVolume(u32 trackMask, float volume, int frames);

    static ut::detail::RuntimeTypeInfo typeInfo;

private:
    StrmPlayer strmPlayer_;
    StrmSoundHandle* tempSpecialHandle_;
    SoundInstanceManager<StrmSound>* manager_;
    MoveValue<float, int> trackVolumes_[StrmPlayer::STRM_TRACK_MAX];
    ut::FileStream* stream_;
    int streamBuffer_[128];
};

} // namespace detail

// A handle with what only a stream can do
class StrmSoundHandle : private ut::NonCopyable {
public:
    explicit StrmSoundHandle(SoundHandle* handle);
    ~StrmSoundHandle() { DetachSound(); }

    void DetachSound();
    bool IsAttachedSound() const { return sound_ != NULL; }

private:
    detail::StrmSound* sound_;
};

} // namespace snd
} // namespace nw4r

#endif
