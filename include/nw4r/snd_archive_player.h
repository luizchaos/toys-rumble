#ifndef NW4R_SND_ARCHIVE_PLAYER_H
#define NW4R_SND_ARCHIVE_PLAYER_H

#include "nw4r/snd_archive.h"
#include "nw4r/snd_sequence.h"
#include "nw4r/snd_stream.h"
#include "nw4r/snd_wavesound.h"

namespace nw4r {
namespace snd {

// Another place to look for the files
class SoundArchivePlayer_FileManager {
public:
    virtual const void* GetFileAddress(u32 id) = 0;
    virtual const void* GetFileWaveDataAddress(u32 id) = 0;
};

// Plays the sounds of an archive. All its memory comes from the game.
class SoundArchivePlayer : public detail::DisposeCallback, public SoundStartable {
public:
    SoundArchivePlayer();
    virtual ~SoundArchivePlayer();

    virtual void InvalidateData(const void* start, const void* end);
    virtual void InvalidateWaveData(const void* start, const void* end);
    virtual u32 detail_ConvertLabelStringToSoundId(const char* label) {
        return archive_->ConvertLabelStringToSoundId(label);
    }
    virtual StartResult detail_SetupSound(SoundHandle* handle, u32 id, bool hold, const StartInfo* info);

    bool IsAvailable() const;
    bool Setup(const SoundArchive* archive, void* memory, u32 size, void* streamBuffer, u32 streamBufferSize);
    void Shutdown();
    u32 GetRequiredMemSize(const SoundArchive* archive);
    u32 GetRequiredStrmBufferSize(const SoundArchive* archive);
    void Update();

    const SoundArchive& GetSoundArchive() const;
    u32 GetSoundPlayerCount() const { return playerCount_; }
    SoundPlayer& GetSoundPlayer(u32 id);

    const void* detail_GetFileAddress(u32 id) const;
    const void* detail_GetFileWaveDataAddress(u32 id) const;
    StartResult detail_SetupSoundImpl(SoundHandle* handle, u32 id, detail::BasicSound::AmbientInfo* ambientInfo,
                                      SoundActor* actor, bool hold, const StartInfo* info);

private:
    struct DataAddress {
        const void* data;
        const void* waveData;
    };

    typedef detail::Util::Table<DataAddress> AddressTable;

    // Finds the instrument of a note in the archive
    class SeqNoteOnCallback : public detail::NoteOnCallback {
    public:
        explicit SeqNoteOnCallback(const SoundArchivePlayer& player) : player_(player) {}
        virtual ~SeqNoteOnCallback() {}

        virtual detail::Channel* NoteOn(detail::SeqPlayer* player, int bank, const detail::NoteOnInfo& info);

    private:
        const SoundArchivePlayer& player_;
    };

    class WsdCallback : public detail::WsdPlayer::WsdCallback {
    public:
        explicit WsdCallback(const SoundArchivePlayer& player) : player_(player) {}
        virtual ~WsdCallback() {}

        virtual bool GetWaveSoundData(detail::WaveSoundInfo* info, detail::WaveSoundNoteInfo* noteInfo,
                                      detail::WaveInfo* wave, const void* file, int index, int noteIndex,
                                      u32 arg) const;

    private:
        const SoundArchivePlayer& player_;
    };

    bool SetupMram(const SoundArchive* archive, void* memory, u32 size);
    detail::PlayerHeap* CreatePlayerHeap(void** memory, void* end, u32 size);
    bool SetupSoundPlayer(const SoundArchive* archive, void** memory, void* end);
    bool CreateGroupAddressTable(const SoundArchive* archive, void** memory, void* end);
    bool CreateFileAddressTable(const SoundArchive* archive, void** memory, void* end);
    bool SetupSeqSound(const SoundArchive* archive, int count, void** memory, void* end);
    bool SetupWaveSound(const SoundArchive* archive, int count, void** memory, void* end);
    bool SetupStrmSound(const SoundArchive* archive, int count, void** memory, void* end);
    bool SetupSeqTrack(const SoundArchive* archive, int count, void** memory, void* end);
    bool SetupStrmBuffer(const SoundArchive* archive, void* memory, u32 size);

    const void* GetGroupAddress(u32 id) const;
    void SetGroupAddress(u32 id, const void* address);
    const void* GetGroupWaveDataAddress(u32 id) const;
    void SetGroupWaveDataAddress(u32 id, const void* address);
    const void* GetFileAddress(u32 id) const;
    const void* GetFileWaveDataAddress(u32 id) const;

    template <typename TSound>
    TSound* AllocSound(detail::SoundInstanceManager<TSound>* manager, u32 id, int priority, int ambientPriority,
                       detail::BasicSound::AmbientInfo* ambientInfo);
    StartResult PrepareSeqImpl(detail::SeqSound* sound, const SoundArchive::SoundInfo* commonInfo,
                               const SoundArchive::SeqSoundInfo* info, StartInfo::StartOffsetType startType,
                               int startOffset, const void* externalData, const char* externalLabel);
    StartResult PrepareStrmImpl(detail::StrmSound* sound, const SoundArchive::SoundInfo* commonInfo,
                                const SoundArchive::StrmSoundInfo* info, StartInfo::StartOffsetType startType,
                                int startOffset);
    StartResult PrepareWaveSoundImpl(detail::WaveSound* sound, const SoundArchive::SoundInfo* commonInfo,
                                     const SoundArchive::WaveSoundInfo* info, StartInfo::StartOffsetType startType,
                                     int startOffset);
    void UpdateCommonSoundParam(detail::BasicSound* sound, const SoundArchive::SoundInfo* commonInfo);

    const SoundArchive* archive_;
    AddressTable* groups_;
    AddressTable* files_;
    SoundArchivePlayer_FileManager* fileManager_;
    SeqNoteOnCallback seqCallback_;
    WsdCallback wsdCallback_;
    detail::SeqTrackAllocator* trackAllocator_;
    detail::SeqPlayer::SeqUserprocCallback userCallback_;
    void* userCallbackArg_;
    u32 playerCount_;
    SoundPlayer* players_;
    detail::SoundInstanceManager<detail::SeqSound> seqSounds_;
    detail::SoundInstanceManager<detail::StrmSound> strmSounds_;
    detail::SoundInstanceManager<detail::WaveSound> waveSounds_;
    detail::MmlSeqTrackAllocator mmlTrackAllocator_;
    detail::StrmBufferPool strmBufferPool_;
    detail::MmlParser mmlParser_;
    void* memory_;
    u32 memorySize_;
};

} // namespace snd
} // namespace nw4r

#endif
