#include "nw4r/snd_sequence.h"
#include "revolution/dvd.h"

namespace nw4r {
namespace snd {
namespace detail {

ut::detail::RuntimeTypeInfo SeqSound::typeInfo(&BasicSound::typeInfo);

// The thread of tasks looks at the two flags, so they come before the rest
SeqSound::SeqSound(SoundInstanceManager<SeqSound>* manager, int priority, int ambientPriority)
    : BasicSound(priority, ambientPriority),
      tempSpecialHandle_((isLoading_ = false, isPrepared_ = false, static_cast<SeqSoundHandle*>(NULL))),
      manager_(manager), startOffset_(0), stream_(NULL) {}

void SeqSound::InitParam() {
    BasicSound::InitParam();
    startOffset_ = 0;
}

SeqPlayer::SetupResult SeqSound::Setup(SeqTrackAllocator* allocator, u32 trackMask, NoteOnCallback* callback) {
    InitParam();
    return seqPlayer_.Setup(allocator, trackMask, GetVoiceOutCount(), callback);
}

void SeqSound::Prepare(const void* base, s32 offset, SeqPlayer::OffsetType startType, int startOffset) {
    seqPlayer_.SetSeqData(base, offset);
    if (startOffset > 0) {
        Skip(startType, startOffset);
    }
    isPrepared_ = true;
}

void SeqSound::Prepare(ut::FileStream* stream, s32 offset, SeqPlayer::OffsetType startType, int startOffset) {
    stream_ = stream;
    dataOffset_ = offset;
    startType_ = startType;
    startOffset_ = startOffset;
    isLoading_ = true;
    if (!LoadData(&NotifyLoadAsyncEndSeqData, this)) {
        Shutdown();
    }
}

void SeqSound::NotifyLoadAsyncEndSeqData(bool isOk, const void* base, void* arg) {
    SeqSound* sound = static_cast<SeqSound*>(arg);
    sound->isLoading_ = false;
    if (isOk == false) {
        sound->Stop(0);
        return;
    }
    sound->seqPlayer_.SetSeqData(base, sound->dataOffset_);
    if (sound->startOffset_ > 0) {
        sound->seqPlayer_.Skip(sound->startType_, sound->startOffset_);
    }
    sound->isPrepared_ = true;
}

void SeqSound::Skip(SeqPlayer::OffsetType type, int offset) {
    seqPlayer_.Skip(type, offset);
}

void SeqSound::Shutdown() {
    if (isLoading_) {
        TaskManager::GetInstance().CancelTask(&loadTask_);
    }
    if (stream_ != NULL) {
        stream_->Close();
        stream_ = NULL;
    }
    BasicSound::Shutdown();
    manager_->Free(this);
}

void SeqSound::SetTempoRatio(float ratio) {
    seqPlayer_.SetTempoRatio(ratio);
}

void SeqSound::SetChannelPriority(int priority) {
    seqPlayer_.SetChannelPriority(priority);
}

void SeqSound::SetReleasePriorityFix(bool fix) {
    seqPlayer_.SetReleasePriorityFix(fix);
}

void SeqSound::SetSeqUserprocCallback(SeqPlayer::SeqUserprocCallback callback, void* arg) {
    seqPlayer_.SetSeqUserprocCallback(callback, arg);
}

void SeqSound::OnUpdatePlayerPriority() {
    manager_->UpdatePriority(this, CalcCurrentPlayerPriority());
}

void SeqSound::SetTrackMute(u32 trackMask, SeqMute mute) {
    seqPlayer_.SetTrackMute(trackMask, mute);
}

void SeqSound::SetTrackSilence(u32 trackMask, bool isSilent, int fadeTime) {
    seqPlayer_.SetTrackSilence(trackMask, isSilent, fadeTime);
}

void SeqSound::SetTrackVolume(u32 trackMask, float volume) {
    seqPlayer_.SetTrackVolume(trackMask, volume);
}

bool SeqSound::ReadVariable(int index, s16* value) const {
    if (!GetStartedFlag()) {
        *value = -1;
    } else {
        *value = seqPlayer_.GetLocalVariable(index);
    }
    return true;
}

bool SeqSound::WriteVariable(int index, s16 value) {
    seqPlayer_.SetLocalVariable(index, value);
    return true;
}

bool SeqSound::WriteGlobalVariable(int index, s16 value) {
    SeqPlayer::SetGlobalVariable(index, value);
    return true;
}

bool SeqSound::WriteTrackVariable(int track, int index, s16 value) {
    SeqTrack* seqTrack = seqPlayer_.GetPlayerTrack(track);
    if (seqTrack == NULL) {
        return false;
    }
    seqTrack->SetTrackVariable(index, value);
    return true;
}

u32 SeqSound::GetTick() const {
    return !GetStartedFlag() ? 0 : seqPlayer_.GetTickCounter();
}

bool SeqSound::IsAttachedTempSpecialHandle() {
    return tempSpecialHandle_ != NULL;
}

void SeqSound::DetachTempSpecialHandle() {
    tempSpecialHandle_->DetachSound();
}

// Reads the whole file to the heap of the player
bool SeqSound::LoadData(SeqLoadTask::Callback callback, void* arg) {
    PlayerHeap* heap = static_cast<BasicSound*>(arg)->GetPlayerHeap();
    if (heap == NULL) {
        return false;
    }
    int size = stream_->GetSize();
    void* buffer = heap->Alloc(size);
    if (buffer == NULL) {
        return false;
    }
    loadTask_.stream = stream_;
    loadTask_.buffer = buffer;
    loadTask_.bufferSize = size;
    loadTask_.callback = callback;
    loadTask_.callbackArg = this;
    TaskManager::GetInstance().AppendTask(&loadTask_, TaskManager::PRIORITY_MIDDLE);
    return true;
}

SeqSound::SeqLoadTask::SeqLoadTask() : stream(NULL), buffer(NULL), callback(NULL), callbackArg(NULL) {}

void SeqSound::SeqLoadTask::Execute() {
    stream->Seek(0, ut::FileStream::SEEK_ORIGIN_BEG);
    s32 readSize = stream->Read(buffer, bufferSize);
    stream = NULL;
    if (readSize == DVD_RESULT_CANCELED) {
        if (callback != NULL) {
            callback(false, NULL, callbackArg);
        }
        return;
    }
    if (readSize != bufferSize) {
        if (callback != NULL) {
            callback(false, NULL, callbackArg);
        }
        return;
    }

    SeqFileReader reader(buffer);
    const void* base = reader.GetBaseAddress();
    if (callback != NULL) {
        callback(true, base, callbackArg);
    }
}

void SeqSound::SeqLoadTask::Cancel() {
    if (callback != NULL) {
        callback(false, NULL, callbackArg);
    }
}

void SeqSound::SeqLoadTask::OnCancel() {
    callback = NULL;
    ut::FileStream* current = stream;
    if (current != NULL) {
        current->Cancel();
    }
}

} // namespace detail
} // namespace snd
} // namespace nw4r
