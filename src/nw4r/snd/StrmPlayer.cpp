#include <string.h>

#include "nw4r/snd_stream.h"
#include "revolution/dvd.h"
#include "revolution/os/OSCache.h"

namespace nw4r {
namespace snd {
namespace detail {

u8 StrmPlayer::sLoadBuffer[LOAD_BUFFER_SIZE] __attribute__((aligned(32)));
OSMutex StrmPlayer::sLoadMutex;
bool StrmPlayer::sIsInitialized;

StrmPlayer::StrmPlayer() : isSetUp_(false), isActive_(false), stream_(NULL) {
    if (!sIsInitialized) {
        OSInitMutex(&sLoadMutex);
        sIsInitialized = true;
    }
    u32 taskCount = dataTaskPool_.Create(dataTaskArea_, sizeof(dataTaskArea_));
}

StrmPlayer::~StrmPlayer() {
    Shutdown();
}

StrmPlayer::SetupResult StrmPlayer::Setup(StrmBufferPool* pool, int channelCount, u16 trackMask, int outCount) {
    SoundThread::AutoLock lock;
    if (isSetUp_) {
        Shutdown();
    }
    InitParam();
    channelCount_ = ut::Min(channelCount, static_cast<int>(STRM_CHANNEL_MAX));
    u32 mask = trackMask;
    int i;
    for (i = 0; mask; mask >>= 1, i++) {
        if (!(mask & 1)) {
            continue;
        }
        if (i >= STRM_TRACK_MAX) {
            break;
        }
        tracks_[i].isActive = true;
    }
    trackCount_ = ut::Min(i, static_cast<int>(STRM_TRACK_MAX));
    if (trackCount_ == 0) {
        return SETUP_ERR_UNKNOWN;
    }
    outCount_ = outCount;
    bufferPool_ = pool;
    {
        ut::AutoInterruptLock interruptLock;
        if (channelCount_ > 0) {
            if (!AllocStrmBuffers()) {
                return SETUP_ERR_CANNOT_ALLOCATE_BUFFER;
            }
            hasBuffers_ = true;
        }
    }
    isSetUp_ = true;
    return SETUP_SUCCESS;
}

void StrmPlayer::Shutdown() {
    Stop();
    SoundThread::AutoLock lock;
    if (!isSetUp_) {
        return;
    }
    bufferPool_ = NULL;
    dataTaskPool_.Destroy(dataTaskArea_, sizeof(dataTaskArea_));
    isSetUp_ = false;
}

bool StrmPlayer::Prepare(ut::FileStream* stream, StartOffsetType startType, int startOffset) {
    SoundThread::AutoLock lock;
    stream_ = stream;
    startType_ = startType;
    startOffset_ = startOffset;
    hasTaskError_ = false;
    isTaskCancelled_ = false;
    isLoadDelayed_ = false;
    isActive_ = true;
    SoundThread::GetInstance().RegisterPlayerCallback(this);

    StrmHeaderLoadTask* task = &headerTask_;
    task->player = this;
    task->stream = stream_;
    task->startType = startType_;
    task->startOffset = startOffset_;
    TaskManager::GetInstance().AppendTask(task, TaskManager::PRIORITY_MIDDLE);
    return true;
}

bool StrmPlayer::Start() {
    SoundThread::AutoLock lock;
    if (!isPrepared_) {
        return false;
    }
    if (!isStarted_) {
        if (!AllocVoices(outCount_)) {
            FreeStrmBuffers();
            return false;
        }
        s32 block = 0;
        u32 blockSample = 0;
        s32 loopCount = 0;
        if (!CalcStartOffset(&block, &blockSample, &loopCount)) {
            return false;
        }
        loopCount_ += loopCount;
        u32 bufferSize = blockSize_ * playingBufferBlockCount_;
        u32 sampleCount = GetSampleByByte(bufferSize, info_.format);

        for (int i = 0; i < trackCount_; i++) {
            StrmTrack& track = tracks_[i];
            if (!track.isActive) {
                continue;
            }
            WaveInfo wave;
            wave.format = info_.format;
            wave.isLoop = true;
            wave.channelCount = track.info.channelCount;
            wave.sampleRate = info_.sampleRate;
            wave.loopStart = 0;
            wave.loopEnd = sampleCount;
            for (int j = 0; j < track.info.channelCount; j++) {
                StrmChannel* channel = GetTrackChannel(track, j);
                if (channel == NULL) {
                    continue;
                }
                ChannelParam& param = wave.channels[j];
                param.data = channel->buffer;
                param.adpcmParam = channel->adpcmParam;
                param.adpcmLoopParam = channel->adpcmLoopParam;
                param.adpcmParam.predScale = *static_cast<u8*>(channel->buffer);
            }
            {
                ut::AutoInterruptLock interruptLock;
                if (track.voice != NULL) {
                    track.voice->Setup(wave, blockSample);
                    track.voice->SetVoiceType(AxVoice::VOICE_TYPE_STREAM);
                    track.voice->Start();
                }
            }
        }

        if (block == info_.blockCount - 2) {
            UpdateDataLoopAddress(1);
        } else if (block == info_.blockCount - 1) {
            UpdateDataLoopAddress(0);
        }
        UpdatePauseStatus();
        isStarted_ = true;
    }
    return true;
}

// The linker discards it, but its constants stay
float CalcStrmProgress(s32 position, u32 total) {
    if (total == 0) {
        return 0.0f;
    }
    return static_cast<float>(position) / static_cast<float>(total);
}

inline u32 StrmPlayer::GetSampleByByte(u32 size, SampleFormat format) {
    u32 samples = 0;
    switch (format) {
    case SAMPLE_FORMAT_DSP_ADPCM:
        // 14 samples in each 8 bytes, and the first one is the header
        samples = (size >> 3) * 14;
        if (u32 rest = size & 7) {
            samples += (rest - 1) * 2;
        }
        break;
    case SAMPLE_FORMAT_PCM_S8:
        samples = size;
        break;
    case SAMPLE_FORMAT_PCM_S16:
        samples = size / 2;
        break;
    default:
        break;
    }
    return samples;
}

void StrmPlayer::Stop() {
    {
        SoundThread::AutoLock lock;
        for (int i = 0; i < STRM_TRACK_MAX; i++) {
            if (tracks_[i].isActive) {
                if (Voice* voice = tracks_[i].voice) {
                    voice->Stop();
                }
            }
        }
        if (isActive_) {
            SoundThread::GetInstance().UnregisterPlayerCallback(this);
        }
    }
    TaskManager::GetInstance().CancelTask(&headerTask_);
    {
        ut::AutoInterruptLock lock;
        while (!dataTasks_.IsEmpty()) {
            StrmDataLoadTask* task = &dataTasks_.GetBack();
            TaskManager::GetInstance().CancelTask(task);
        }
    }
    FreeStrmBuffers();
    FreeVoices();
    {
        SoundThread::AutoLock lock;
        if (stream_ != NULL) {
            stream_->Close();
            stream_ = NULL;
        }
    }
    isStarted_ = false;
    isPrepared_ = false;
    isActive_ = false;
}

void StrmPlayer::Pause(bool pause) {
    SoundThread::AutoLock lock;
    isPaused_ = pause;
    if (pause) {
        waitsLoad_ = true;
    }
    UpdatePauseStatus();
}

void StrmPlayer::InitParam() {
    BasicPlayer::InitParam();
    isStarted_ = false;
    isPrepared_ = false;
    isLoadFinished_ = false;
    isPaused_ = false;
    isVoicePaused_ = false;
    waitsLoad_ = false;
    isAllInBuffer_ = false;
    isPlayFinished_ = false;
    skipsAdpcmLoop_ = false;
    hasAdpcmLoop_ = false;
    hasBuffers_ = false;
    loopCount_ = 0;
    outCount_ = 1;
    loadWaitCount_ = 0;
    for (int i = 0; i < STRM_TRACK_MAX; i++) {
        StrmTrack& track = tracks_[i];
        track.isActive = false;
        track.volume = 1.0f;
        track.pan = 0.0f;
        track.voice = NULL;
    }
    for (int i = 0; i < STRM_CHANNEL_MAX; i++) {
        StrmChannel& channel = channels_[i];
        channel.buffer = NULL;
    }
}

bool StrmPlayer::LoadHeader(ut::FileStream* stream, StartOffsetType startType, int startOffset) {
    ut::AutoMutexLock lock(sLoadMutex);
    StrmFileLoader loader(*stream);
    if (!loader.LoadFileHeader(sLoadBuffer, LOAD_BUFFER_SIZE)) {
        return false;
    }
    if (!loader.ReadStrmInfo(&info_)) {
        return false;
    }
    if (channelCount_ == 0) {
        channelCount_ = ut::Min(loader.GetChannelCount(), static_cast<int>(STRM_CHANNEL_MAX));
    }
    for (int i = 0; i < trackCount_; i++) {
        if (!loader.ReadStrmTrackInfo(&tracks_[i].info, i)) {
            return false;
        }
    }
    if (IsAdpcm()) {
        for (int i = 0; i < channelCount_; i++) {
            if (!loader.ReadAdpcmInfo(&channels_[i].adpcmParam, &channels_[i].adpcmLoopParam, i)) {
                return false;
            }
        }
        if (startOffset != 0) {
            int startSample;
            if (startType == START_OFFSET_TYPE_SAMPLE) {
                startSample = startOffset;
            } else if (startType == START_OFFSET_TYPE_MILLISEC) {
                startSample = startOffset * info_.sampleRate / 1000;
            }
            s32 block = startSample / static_cast<s32>(info_.blockSamples);
            u16 yn1[STRM_CHANNEL_MAX];
            u16 yn2[STRM_CHANNEL_MAX];
            if (!loader.ReadAdpcBlockData(yn1, yn2, block, info_.channelCount)) {
                return false;
            }
            for (int i = 0; i < info_.channelCount; i++) {
                channels_[i].adpcmParam.yn1 = yn1[i];
                channels_[i].adpcmParam.yn2 = yn2[i];
            }
        }
    }
    if (!SetupPlayer()) {
        return false;
    }

    prepareCount_ = 0;
    for (int i = 0; i < bufferBlockCountBase_; i++) {
        UpdateLoadingBlockIndex();
        prepareCount_++;
        if (isLoadFinished_) {
            break;
        }
    }
    if (info_.blockCount <= 2 && !info_.isLoop) {
        SetLoopEndToZeroBuffer(info_.blockCount - 1);
    }
    return true;
}

// Reads a block of all the channels
bool StrmPlayer::LoadStreamData(ut::FileStream* stream, int offset, u32, u32 blockSize, int bufferBlock,
                                bool updatesAdpcmLoop) {
    if (ut::DvdFileStream* dvdStream = ut::DynamicCast<ut::DvdFileStream*>(stream)) {
        dvdStream->SetPriority(1);
    }
    ut::AutoMutexLock lock(sLoadMutex);
    DCInvalidateRange(sLoadBuffer, LOAD_BUFFER_SIZE);
    int loadOffset = offset + info_.blockHeaderOffset;
    u16 predScales[STRM_CHANNEL_MAX];
    int channel = 0;
    while (channel < channelCount_) {
        int count = CHANNEL_MAX;
        if (channel + count > channelCount_) {
            count = channelCount_ - channel;
        }
        u32 loadSize = blockSize * count;
        stream->Seek(loadOffset, ut::FileStream::SEEK_ORIGIN_BEG);
        s32 readSize = stream->Read(sLoadBuffer, loadSize);
        if (readSize != loadSize) {
            return false;
        }
        for (int i = 0; i < count; i++) {
            if (updatesAdpcmLoop) {
                predScales[channel] = sLoadBuffer[blockSize * i];
            }
            u32 size = blockSize;
            void* source = ut::AddOffset(sLoadBuffer, blockSize * i);
            void* target = ut::AddOffset(channels_[channel].buffer, blockSize_ * bufferBlock);
            memcpy(target, source, size);
            DCFlushRange(target, size);
            channel++;
        }
        loadOffset += loadSize;
    }
    if (updatesAdpcmLoop) {
        SetAdpcmLoopContext(channelCount_, predScales);
    }
    if (!isPrepared_) {
        prepareCount_--;
        if (prepareCount_ == 0) {
            isPrepared_ = true;
        }
    }
    return true;
}

bool StrmPlayer::SetupPlayer() {
    u32 bufferSize = bufferPool_->GetBlockSize();
    s32 block = 0;
    u32 blockSample = 0;
    s32 loopCount = 0;
    if (!CalcStartOffset(&block, &blockSample, &loopCount)) {
        return false;
    }
    loopStartBlock_ = info_.loopStart / info_.blockSamples;
    lastBlock_ = info_.blockCount - 1;
    blockSize_ = info_.blockSize;
    if (blockSize_ > BLOCK_SIZE_MAX) {
        return false;
    }
    bufferBlockCount_ = bufferSize / blockSize_;
    if (bufferBlockCount_ < 4) {
        return false;
    }
    if (bufferBlockCount_ > BUFFER_BLOCK_MAX) {
        bufferBlockCount_ = BUFFER_BLOCK_MAX;
    }
    bufferBlockCountBase_ = bufferBlockCount_ - 1;
    changedBlockCount_ = bufferBlockCountBase_;
    playingBlock_ = block;
    loadingBlock_ = block;
    loadingBufferBlock_ = 0;
    playingBufferBlock_ = 0;
    if (isAllInBuffer_) {
        loadingBufferBlockCount_ = info_.blockCount;
    } else {
        loadingBufferBlockCount_ = CalcLoadingBufferBlockCount();
    }
    playingBufferBlockCount_ = loadingBufferBlockCount_;

    ut::AutoInterruptLock lock;
    if (!hasBuffers_) {
        if (!AllocStrmBuffers()) {
            return false;
        }
        hasBuffers_ = true;
    }
    return true;
}

inline bool StrmPlayer::AllocStrmBuffers() {
    for (int i = 0; i < channelCount_; i++) {
        void* buffer = bufferPool_->Alloc();
        if (buffer == NULL) {
            for (int j = 0; j < i; j++) {
                bufferPool_->Free(channels_[j].buffer);
                channels_[j].buffer = NULL;
            }
            return false;
        }
        channels_[i].buffer = buffer;
    }
    return true;
}

inline void StrmPlayer::FreeStrmBuffers() {
    for (int i = 0; i < channelCount_; i++) {
        if (channels_[i].buffer == NULL) {
            continue;
        }
        bufferPool_->Free(channels_[i].buffer);
        channels_[i].buffer = NULL;
    }
}

bool StrmPlayer::AllocVoices(int outCount) {
    ut::AutoInterruptLock lock;
    for (int i = 0; i < trackCount_; i++) {
        StrmTrack& track = tracks_[i];
        if (!track.isActive) {
            continue;
        }
        Voice* voice = VoiceManager::GetInstance().AllocVoice(track.info.channelCount, outCount, Voice::PRIORITY_MAX,
                                                              &VoiceCallbackFunc, &tracks_[i]);
        if (voice == NULL) {
            for (int j = 0; j < i; j++) {
                StrmTrack& other = tracks_[j];
                if (other.voice != NULL) {
                    other.voice->Free();
                    other.voice = NULL;
                }
            }
            return false;
        }
        track.voice = voice;
        voice->SetVoiceOutParamPitchDisableFlag(true);
    }
    return true;
}

inline void StrmPlayer::FreeVoices() {
    ut::AutoInterruptLock lock;
    for (int i = 0; i < trackCount_; i++) {
        StrmTrack& track = tracks_[i];
        if (!track.isActive) {
            continue;
        }
        if (track.voice != NULL) {
            track.voice->Free();
            track.voice = NULL;
        }
    }
}

void StrmPlayer::Update() {
    if (!isActive_) {
        return;
    }
    if (hasTaskError_ && !isTaskCancelled_) {
        Stop();
        return;
    }
    if (isStarted_) {
        for (int i = 0; i < trackCount_; i++) {
            StrmTrack& track = tracks_[i];
            if (track.isActive && track.voice == NULL) {
                Stop();
                return;
            }
        }
    }
    if (waitsLoad_ && dataTasks_.IsEmpty() && !CheckDiskDriveError()) {
        waitsLoad_ = false;
        UpdatePauseStatus();
    }
    if (isLoadDelayed_) {
        isLoadDelayed_ = false;
    }
    for (int i = 0; i < trackCount_; i++) {
        UpdateVoiceParams(&tracks_[i]);
    }
}

void StrmPlayer::UpdateVoiceParams(StrmTrack* track) {
    if (!track->isActive) {
        return;
    }

    float volume = 1.0f;
    volume *= GetVolume();
    volume *= track->info.volume / 127.0f;
    volume *= track->volume;
    float pitch = 1.0f;
    pitch *= GetPitch();
    float pan = 0.0f;
    pan += GetPan();
    if (track->info.pan <= 1) {
        pan += (track->info.pan - 63) / 63.0f;
    } else {
        pan += (track->info.pan - 64) / 63.0f;
    }
    pan += track->pan;
    float surroundPan = 0.0f;
    surroundPan += GetSurroundPan();
    float lpfFrequency = 1.0f;
    lpfFrequency += GetLpfFreq();
    int biquadType = GetBiquadType();
    float biquadValue = GetBiquadValue();
    int remoteFilter = 0;
    remoteFilter += GetRemoteFilter();
    float mainSend = 0.0f;
    mainSend += GetMainSend();
    float fxSends[AUX_BUS_NUM];
    for (int i = 0; i < AUX_BUS_NUM; i++) {
        fxSends[i] = 0.0f;
        fxSends[i] += GetFxSend(static_cast<AuxBus>(i));
    }
    float remoteOutVolumes[REMOTE_MAX];
    for (int i = 0; i < REMOTE_MAX; i++) {
        remoteOutVolumes[i] = GetRemoteOutVolume(i);
    }

    ut::AutoInterruptLock lock;
    if (Voice* voice = track->voice) {
        voice->SetVolume(volume);
        voice->SetPitch(pitch);
        voice->SetPan(pan);
        voice->SetSurroundPan(surroundPan);
        voice->SetLpfFreq(lpfFrequency);
        voice->SetBiquadFilter(biquadType, biquadValue);
        voice->SetRemoteFilter(remoteFilter);
        voice->SetOutputLine(GetOutputLine());
        voice->SetMainOutVolume(GetMainOutVolume());
        voice->SetMainSend(mainSend);
        for (int i = 0; i < AUX_BUS_NUM; i++) {
            AuxBus bus = static_cast<AuxBus>(i);
            voice->SetFxSend(bus, fxSends[i]);
        }
        for (int i = 0; i < REMOTE_MAX; i++) {
            voice->SetRemoteOutVolume(i, remoteOutVolumes[i]);
        }
        for (int i = 0; i < outCount_; i++) {
            voice->SetVoiceOutParam(i, GetVoiceOutParam(i));
        }
    }
}

inline bool StrmPlayer::CheckDiskDriveError() const {
    ut::DvdFileStream* dvdStream = ut::DynamicCast<ut::DvdFileStream*>(stream_);
    if (dvdStream == NULL) {
        return false;
    }
    s32 status = DVDGetDriveStatus();
    switch (status) {
    case DVD_STATE_END:
    case DVD_STATE_BUSY:
        return false;
    default:
        return true;
    }
}

void StrmPlayer::UpdateBuffer() {
    if (!isStarted_) {
        return;
    }
    if (!tracks_[0].isActive) {
        return;
    }
    Voice* voice = tracks_[0].voice;
    if (voice == NULL) {
        return;
    }
    if (!voice->IsRun()) {
        return;
    }
    if (CheckDiskDriveError()) {
        waitsLoad_ = true;
        UpdatePauseStatus();
    }
    if (!isPlayFinished_ && !isAllInBuffer_ && !waitsLoad_) {
        u32 sample = voice->GetCurrentPlayingSample();
        int bufferBlock = sample / info_.blockSamples;
        while (playingBufferBlock_ != bufferBlock) {
            // The next blocks did not come in time
            if (!waitsLoad_ && !dataTasks_.IsEmpty() && loadWaitCount_ >= bufferBlockCountBase_ - 2) {
                isLoadDelayed_ = true;
                waitsLoad_ = true;
                UpdatePauseStatus();
                break;
            } else {
                UpdatePlayingBlockIndex();
                UpdateLoadingBlockIndex();
            }
        }
    }
}

void StrmPlayer::UpdateLoopAddress(u32 start, u32 end) {
    ut::AutoInterruptLock lock;
    for (int i = 0; i < trackCount_; i++) {
        StrmTrack& track = tracks_[i];
        if (!track.isActive) {
            continue;
        }
        Voice* voice = track.voice;
        if (voice == NULL) {
            continue;
        }
        for (int j = 0; j < track.info.channelCount; j++) {
            StrmChannel* channel = GetTrackChannel(tracks_[i], j);
            voice->SetLoopStart(j, channel->buffer, start);
            voice->SetLoopEnd(j, channel->buffer, end);
        }
        voice->SetLoopFlag(true);
    }
}

void StrmPlayer::UpdatePlayingBlockIndex() {
    playingBlock_++;
    if (playingBlock_ > lastBlock_) {
        if (info_.isLoop) {
            playingBlock_ = loopStartBlock_;
            if (loopCount_ < 0x7FFFFFFF) {
                loopCount_++;
            }
            UpdateLoopAddress(0, playingBufferBlockCount_ * info_.blockSamples);
        }
    }

    playingBufferBlock_++;
    if (playingBufferBlock_ >= playingBufferBlockCount_) {
        playingBufferBlock_ = 0;
        playingBufferBlockCount_ = loadingBufferBlockCount_;
        UpdateLoopAddress(0, playingBufferBlockCount_ * info_.blockSamples);
    }

    if (playingBufferBlock_ == playingBufferBlockCount_ - 1) {
        if (!skipsAdpcmLoop_ && hasAdpcmLoop_) {
            for (int i = 0; i < trackCount_; i++) {
                StrmTrack& track = tracks_[i];
                if (!track.isActive) {
                    continue;
                }
                Voice* voice = track.voice;
                if (voice == NULL) {
                    continue;
                }
                if (voice->GetFormat() == SAMPLE_FORMAT_DSP_ADPCM) {
                    ut::AutoInterruptLock lock;
                    for (int j = 0; j < track.info.channelCount; j++) {
                        StrmChannel* channel = GetTrackChannel(track, j);
                        AdpcmLoopParam loop;
                        loop.predScale = channel->predScale;
                        loop.yn1 = 0;
                        loop.yn2 = 0;
                        voice->SetAdpcmLoop(j, &loop);
                    }
                    voice->SetVoiceType(AxVoice::VOICE_TYPE_STREAM);
                }
            }
        }
        hasAdpcmLoop_ = false;
        skipsAdpcmLoop_ = false;
    }

    if (playingBlock_ == lastBlock_ - 1) {
        s32 endBufferBlock = playingBufferBlock_ + 1;
        UpdateDataLoopAddress(endBufferBlock);
    }
}

// The last block can end before the end of its space in the buffer
void StrmPlayer::UpdateDataLoopAddress(s32 endBufferBlock) {
    if (info_.isLoop) {
        s32 startBufferBlock = endBufferBlock + 1;
        if (startBufferBlock >= playingBufferBlockCount_) {
            startBufferBlock -= playingBufferBlockCount_;
        }
        ut::AutoInterruptLock lock;
        UpdateLoopAddress(startBufferBlock * info_.blockSamples,
                          info_.lastBlockSamples + endBufferBlock * info_.blockSamples);
        if (IsAdpcm()) {
            for (int i = 0; i < trackCount_; i++) {
                StrmTrack& track = tracks_[i];
                if (!track.isActive) {
                    continue;
                }
                Voice* voice = track.voice;
                if (voice == NULL) {
                    continue;
                }
                if (voice->GetFormat() == SAMPLE_FORMAT_DSP_ADPCM) {
                    voice->SetVoiceType(AxVoice::VOICE_TYPE_NORMAL);
                    for (int j = 0; j < track.info.channelCount; j++) {
                        StrmChannel* channel = GetTrackChannel(track, j);
                        voice->SetAdpcmLoop(j, &channel->adpcmLoopParam);
                    }
                }
            }
            if (endBufferBlock == playingBufferBlockCount_ - 1) {
                skipsAdpcmLoop_ = true;
            }
        }
    } else {
        SetLoopEndToZeroBuffer(endBufferBlock);
    }
}

void StrmPlayer::SetLoopEndToZeroBuffer(int bufferBlock) {
    {
        ut::AutoInterruptLock lock;
        for (int i = 0; i < trackCount_; i++) {
            StrmTrack& track = tracks_[i];
            if (!track.isActive) {
                continue;
            }
            Voice* voice = track.voice;
            if (voice == NULL) {
                continue;
            }
            for (int j = 0; j < track.info.channelCount; j++) {
                StrmChannel* channel = GetTrackChannel(track, j);
                voice->StopAtPoint(j, channel->buffer, info_.lastBlockSamples + bufferBlock * info_.blockSamples);
            }
        }
    }
    isPlayFinished_ = true;
}

void StrmPlayer::UpdateLoadingBlockIndex() {
    loadWaitCount_++;
    if (isLoadFinished_) {
        return;
    }

    u32 blockSize =
        loadingBlock_ < static_cast<s32>(info_.blockCount - 1) ? info_.blockSize : info_.lastBlockPaddedSize;
    u32 loadSize = info_.blockHeaderOffset + blockSize * channelCount_;
    s32 loadOffset =
        info_.dataOffset + loadingBlock_ * (info_.blockHeaderOffset + info_.blockSize * info_.channelCount);
    bool updatesAdpcmLoop = loadingBufferBlock_ == 0 && IsAdpcm();

    StrmDataLoadTask* task = dataTaskPool_.Alloc();
    task->player = this;
    task->stream = stream_;
    task->size = loadSize;
    task->offset = loadOffset;
    task->blockSize = blockSize;
    task->bufferBlock = loadingBufferBlock_;
    task->updatesAdpcmLoop = updatesAdpcmLoop;
    ut::AutoInterruptLock lock;
    dataTasks_.PushBack(task);
    TaskManager::GetInstance().AppendTask(task,
                                          isStarted_ ? TaskManager::PRIORITY_HIGH : TaskManager::PRIORITY_MIDDLE);

    loadingBlock_++;
    if (loadingBlock_ > lastBlock_) {
        if (info_.isLoop) {
            loadingBlock_ = loopStartBlock_;
        } else {
            isLoadFinished_ = true;
            return;
        }
    }
    loadingBufferBlock_++;
    if (loadingBufferBlock_ >= loadingBufferBlockCount_) {
        loadingBufferBlock_ = 0;
        loadingBufferBlockCount_ = CalcLoadingBufferBlockCount();
    }
}

void StrmPlayer::UpdatePauseStatus() {
    ut::AutoInterruptLock lock;
    bool isPaused = false;
    if (isPaused_) {
        isPaused = true;
    }
    if (waitsLoad_) {
        isPaused = true;
    }
    if (isPaused != isVoicePaused_) {
        for (int i = 0; i < trackCount_; i++) {
            if (!tracks_[i].isActive) {
                continue;
            }
            if (Voice* voice = tracks_[i].voice) {
                voice->Pause(isPaused);
            }
        }
        isVoicePaused_ = isPaused;
    }
}

// The last block cannot be the first one of the buffer, because the loop of ADPCM needs another one before it
inline int StrmPlayer::CalcLoadingBufferBlockCount() const {
    int remaining = lastBlock_ - loadingBlock_ + 1;
    int loopBlocks = lastBlock_ - loopStartBlock_ + 1;
    if ((bufferBlockCountBase_ + 1 - remaining) % loopBlocks == 0) {
        return bufferBlockCountBase_ + 1;
    } else {
        return bufferBlockCountBase_;
    }
}

bool StrmPlayer::CalcStartOffset(s32* block, u32* blockSample, s32* loopCount) {
    if (info_.blockSamples == 0) {
        return false;
    }
    int startSample;
    if (startType_ == START_OFFSET_TYPE_SAMPLE) {
        startSample = startOffset_;
    } else if (startType_ == START_OFFSET_TYPE_MILLISEC) {
        startSample = startOffset_ * static_cast<s64>(info_.sampleRate) / 1000;
    }
    *loopCount = 0;
    if (startSample >= info_.loopEnd) {
        if (info_.isLoop) {
            s32 loopStart = info_.loopStart;
            s32 loopEnd = info_.loopEnd;
            s32 loopLength = loopEnd - loopStart;
            s32 excess = startSample - loopEnd;
            *loopCount = excess / loopLength + 1;
            startSample = loopStart + excess % loopLength;
        } else {
            return false;
        }
    }
    *block = startSample / static_cast<int>(info_.blockSamples);
    *blockSample = startSample % info_.blockSamples;
    return true;
}

void StrmPlayer::VoiceCallbackFunc(Voice* voice, Voice::VoiceCallbackStatus status, void* arg) {
    StrmTrack* track = static_cast<StrmTrack*>(arg);
    ut::AutoInterruptLock lock;
    switch (status) {
    case Voice::CALLBACK_STATUS_FINISH_WAVE:
    case Voice::CALLBACK_STATUS_CANCEL:
        voice->Free();
        track->voice = NULL;
        break;
    case Voice::CALLBACK_STATUS_DROP_VOICE:
    case Voice::CALLBACK_STATUS_DROP_DSP:
        track->voice = NULL;
        break;
    default:
        return;
    }
}

inline void StrmPlayer::SetAdpcmLoopContext(int channelCount, u16* predScales) {
    if (!IsAdpcm()) {
        return;
    }
    for (int i = 0; i < channelCount && i < STRM_CHANNEL_MAX; i++) {
        channels_[i].predScale = predScales[i];
    }
    hasAdpcmLoop_ = true;
}

inline StrmChannel* StrmPlayer::GetTrackChannel(const StrmTrack& track, int channel) {
    if (channel >= CHANNEL_MAX) {
        return NULL;
    }
    int index = track.info.channels[channel];
    if (index >= STRM_CHANNEL_MAX) {
        return NULL;
    }
    return &channels_[index];
}

void StrmPlayer::SetTrackVolume(u32 trackMask, float volume) {
    ut::AutoInterruptLock lock;
    for (int i = 0; i < trackCount_ && trackMask; i++, trackMask >>= 1) {
        if (trackMask & 1) {
            tracks_[i].volume = volume;
        }
    }
}

StrmPlayer::StrmTrack* StrmPlayer::GetPlayerTrack(int index) {
    if (index > STRM_TRACK_MAX - 1) {
        return NULL;
    }
    return &tracks_[index];
}

StrmPlayer::StrmHeaderLoadTask::StrmHeaderLoadTask() : player(NULL), stream(NULL), startOffset(0) {}

void StrmPlayer::StrmHeaderLoadTask::Execute() {
    bool isOk = player->LoadHeader(stream, startType, startOffset);
    if (!isOk) {
        player->SetTaskErrorFlag();
    }
}

void StrmPlayer::StrmHeaderLoadTask::Cancel() {}

void StrmPlayer::StrmHeaderLoadTask::OnCancel() {
    player->SetTaskCancelFlag();
    if (stream != NULL && stream->CanCancel()) {
        if (stream->CanAsync()) {
            stream->CancelAsync(NULL, NULL);
        } else {
            stream->Cancel();
        }
    }
}

StrmPlayer::StrmDataLoadTask::StrmDataLoadTask()
    : player(NULL), stream(NULL), size(0), offset(0), blockSize(0), bufferBlock(-1), updatesAdpcmLoop(false) {}

void StrmPlayer::StrmDataLoadTask::Execute() {
    bool isOk = player->LoadStreamData(stream, offset, size, blockSize, bufferBlock, updatesAdpcmLoop);
    if (!isOk) {
        player->SetTaskErrorFlag();
    }
    ut::AutoInterruptLock lock;
    player->dataTasks_.Erase(this);
    player->dataTaskPool_.Free(this);
    player->loadWaitCount_--;
}

void StrmPlayer::StrmDataLoadTask::Cancel() {
    ut::AutoInterruptLock lock;
    player->dataTasks_.Erase(this);
    player->dataTaskPool_.Free(this);
}

void StrmPlayer::StrmDataLoadTask::OnCancel() {
    player->SetTaskCancelFlag();
    if (stream != NULL && stream->CanCancel()) {
        if (stream->CanAsync()) {
            stream->CancelAsync(NULL, NULL);
        } else {
            stream->Cancel();
        }
    }
}

} // namespace detail
} // namespace snd
} // namespace nw4r
