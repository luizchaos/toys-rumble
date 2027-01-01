#include "nw4r/snd_archive_player.h"

#define STRM_CHANNEL_BUFFER_SIZE 0xA000

namespace nw4r {
namespace snd {

SoundArchivePlayer::SoundArchivePlayer()
    : archive_(NULL), groups_(NULL), files_(NULL), fileManager_(NULL), seqCallback_(*this), wsdCallback_(*this),
      userCallback_(NULL), userCallbackArg_(NULL), playerCount_(0), players_(NULL), mmlTrackAllocator_(&mmlParser_),
      memory_(NULL), memorySize_(0) {
    detail::DisposeCallbackManager::GetInstance().RegisterDisposeCallback(this);
}

SoundArchivePlayer::~SoundArchivePlayer() {
    detail::DisposeCallbackManager::GetInstance().UnregisterDisposeCallback(this);
}

bool SoundArchivePlayer::IsAvailable() const {
    if (archive_ == NULL) {
        return false;
    }
    return archive_->IsAvailable();
}

bool SoundArchivePlayer::Setup(const SoundArchive* archive, void* memory, u32 size, void* streamBuffer,
                               u32 streamBufferSize) {
    if (!SoundSystem::IsInitializedSoundSystem()) {
        return false;
    }
    if (!SetupMram(archive, memory, size)) {
        return false;
    }
    if (!SetupStrmBuffer(archive, streamBuffer, streamBufferSize)) {
        return false;
    }
    trackAllocator_ = &mmlTrackAllocator_;
    return true;
}

void SoundArchivePlayer::Shutdown() {
    archive_ = NULL;
    groups_ = NULL;
    files_ = NULL;
    fileManager_ = NULL;
    trackAllocator_ = NULL;
    for (u32 i = 0; i < playerCount_; i++) {
        players_[i].~SoundPlayer();
    }
    playerCount_ = 0;
    players_ = NULL;
    strmBufferPool_.Shutdown();
    if (memory_ != NULL) {
        seqSounds_.Destroy(memory_, memorySize_);
        strmSounds_.Destroy(memory_, memorySize_);
        waveSounds_.Destroy(memory_, memorySize_);
        mmlTrackAllocator_.Destroy(memory_, memorySize_);
        memory_ = NULL;
        memorySize_ = 0;
    }
}

u32 SoundArchivePlayer::GetRequiredMemSize(const SoundArchive* archive) {
    u32 size = 0;
    u32 playerCount = archive->GetPlayerCount();
    size += ut::RoundUp(sizeof(SoundPlayer) * playerCount, 4);
    for (u32 i = 0; i < playerCount; i++) {
        SoundArchive::PlayerInfo player;
        if (!archive->ReadPlayerInfo(i, &player)) {
            continue;
        }
        for (int j = 0; j < player.playableSoundCount; j++) {
            if (player.heapSize == 0) {
                continue;
            }
            size += ut::RoundUp(sizeof(detail::PlayerHeap), 4);
            size = ut::RoundUp(size, 32);
            size += ut::RoundUp(player.heapSize, 4);
        }
    }
    size += ut::RoundUp(sizeof(u32) + archive->GetGroupCount() * sizeof(DataAddress), 4);

    SoundArchive::SoundArchivePlayerInfo info;
    if (archive->ReadSoundArchivePlayerInfo(&info)) {
        size += ut::RoundUp(info.seqSoundCount * sizeof(detail::SeqSound), 4);
        size += ut::RoundUp(info.strmSoundCount * sizeof(detail::StrmSound), 4);
        size += ut::RoundUp(info.waveSoundCount * sizeof(detail::WaveSound), 4);
        size += ut::RoundUp(info.seqTrackCount * sizeof(detail::MmlSeqTrack), 4);
    }
    size += ut::RoundUp(sizeof(u32) + archive->detail_GetFileCount() * sizeof(DataAddress), 4);
    return size;
}

u32 SoundArchivePlayer::GetRequiredStrmBufferSize(const SoundArchive* archive) {
    int channelCount = 0;
    SoundArchive::SoundArchivePlayerInfo info;
    if (archive->ReadSoundArchivePlayerInfo(&info)) {
        channelCount = info.strmChannelCount;
    }
    u32 size = channelCount * STRM_CHANNEL_BUFFER_SIZE;
    return size;
}

bool SoundArchivePlayer::SetupMram(const SoundArchive* archive, void* memory, u32 size) {
    void* end = static_cast<u8*>(memory) + size;
    void* next = memory;
    if (!SetupSoundPlayer(archive, &next, end)) {
        return false;
    }
    if (!CreateGroupAddressTable(archive, &next, end)) {
        return false;
    }
    if (!CreateFileAddressTable(archive, &next, end)) {
        return false;
    }

    SoundArchive::SoundArchivePlayerInfo info;
    if (archive->ReadSoundArchivePlayerInfo(&info)) {
        if (!SetupSeqSound(archive, info.seqSoundCount, &next, end)) {
            return false;
        }
        if (!SetupStrmSound(archive, info.strmSoundCount, &next, end)) {
            return false;
        }
        if (!SetupWaveSound(archive, info.waveSoundCount, &next, end)) {
            return false;
        }
        if (!SetupSeqTrack(archive, info.seqTrackCount, &next, end)) {
            return false;
        }
    }
    archive_ = archive;
    memory_ = memory;
    memorySize_ = size;
    return true;
}

detail::PlayerHeap* SoundArchivePlayer::CreatePlayerHeap(void** memory, void* end, u32 size) {
    void* next = ut::RoundUp(ut::AddOffset(*memory, sizeof(detail::PlayerHeap)), 4);
    if (ut::GetDistance(end, next) > 0) {
        return NULL;
    }
    void* start = *memory;
    *memory = next;
    detail::PlayerHeap* heap = new (start) detail::PlayerHeap;

    *memory = ut::RoundUp(*memory, 32);
    next = ut::RoundUp(ut::AddOffset(*memory, size), 4);
    if (ut::GetDistance(end, next) > 0) {
        return NULL;
    }
    start = *memory;
    *memory = next;
    bool isOk = heap->Create(start, size);
    if (!isOk) {
        return NULL;
    }
    return heap;
}

bool SoundArchivePlayer::SetupSoundPlayer(const SoundArchive* archive, void** memory, void* end) {
    u32 playerCount = archive->GetPlayerCount();
    u32 size = sizeof(SoundPlayer) * playerCount;
    void* next = ut::RoundUp(ut::AddOffset(*memory, size), 4);
    if (ut::GetDistance(end, next) > 0) {
        return false;
    }
    void* start = *memory;
    *memory = next;
    players_ = static_cast<SoundPlayer*>(start);
    playerCount_ = playerCount;
    u8* address = static_cast<u8*>(start);
    for (u32 i = 0; i < playerCount; i++, address += sizeof(SoundPlayer)) {
        SoundPlayer* player = new (address) SoundPlayer;
        SoundArchive::PlayerInfo info;
        if (!archive->ReadPlayerInfo(i, &info)) {
            continue;
        }
        player->SetPlayableSoundCount(info.playableSoundCount);
        if (info.heapSize == 0) {
            continue;
        }
        for (int j = 0; j < info.playableSoundCount; j++) {
            detail::PlayerHeap* heap = CreatePlayerHeap(memory, end, info.heapSize);
            if (heap == NULL) {
                return false;
            }
            player->detail_AppendPlayerHeap(heap);
        }
        player->detail_SetPlayableSoundLimit(info.playableSoundCount);
    }
    return true;
}

bool SoundArchivePlayer::CreateGroupAddressTable(const SoundArchive* archive, void** memory, void* end) {
    u32 size = sizeof(u32) + sizeof(DataAddress) * archive->GetGroupCount();
    void* next = ut::RoundUp(ut::AddOffset(*memory, size), 4);
    if (ut::GetDistance(end, next) > 0) {
        return false;
    }
    groups_ = static_cast<AddressTable*>(*memory);
    *memory = next;
    groups_->count = archive->GetGroupCount();
    for (int i = 0; i < groups_->count; i++) {
        groups_->items[i].data = NULL;
        groups_->items[i].waveData = NULL;
    }
    return true;
}

bool SoundArchivePlayer::CreateFileAddressTable(const SoundArchive* archive, void** memory, void* end) {
    u32 size = sizeof(u32) + sizeof(DataAddress) * archive->detail_GetFileCount();
    void* next = ut::RoundUp(ut::AddOffset(*memory, size), 4);
    if (ut::GetDistance(end, next) > 0) {
        return false;
    }
    files_ = static_cast<AddressTable*>(*memory);
    *memory = next;
    files_->count = archive->detail_GetFileCount();
    for (int i = 0; i < files_->count; i++) {
        files_->items[i].data = NULL;
        files_->items[i].waveData = NULL;
    }
    return true;
}

bool SoundArchivePlayer::SetupSeqSound(const SoundArchive*, int count, void** memory, void* end) {
    u32 size = sizeof(detail::SeqSound) * count;
    void* next = ut::RoundUp(ut::AddOffset(*memory, size), 4);
    if (ut::GetDistance(end, next) > 0) {
        return false;
    }
    u32 createdCount = seqSounds_.Create(*memory, size);
    *memory = next;
    return true;
}

bool SoundArchivePlayer::SetupWaveSound(const SoundArchive*, int count, void** memory, void* end) {
    u32 size = sizeof(detail::WaveSound) * count;
    void* next = ut::RoundUp(ut::AddOffset(*memory, size), 4);
    if (ut::GetDistance(end, next) > 0) {
        return false;
    }
    u32 createdCount = waveSounds_.Create(*memory, size);
    *memory = next;
    return true;
}

bool SoundArchivePlayer::SetupStrmSound(const SoundArchive*, int count, void** memory, void* end) {
    u32 size = sizeof(detail::StrmSound) * count;
    void* next = ut::RoundUp(ut::AddOffset(*memory, size), 4);
    if (ut::GetDistance(end, next) > 0) {
        return false;
    }
    u32 createdCount = strmSounds_.Create(*memory, size);
    *memory = next;
    return true;
}

bool SoundArchivePlayer::SetupSeqTrack(const SoundArchive*, int count, void** memory, void* end) {
    u32 size = sizeof(detail::MmlSeqTrack) * count;
    void* next = ut::RoundUp(ut::AddOffset(*memory, size), 4);
    if (ut::GetDistance(end, next) > 0) {
        return false;
    }
    u32 createdCount = mmlTrackAllocator_.Create(*memory, size);
    *memory = next;
    return true;
}

bool SoundArchivePlayer::SetupStrmBuffer(const SoundArchive* archive, void* memory, u32 size) {
    if (size < GetRequiredStrmBufferSize(archive)) {
        return false;
    }
    int channelCount = 0;
    SoundArchive::SoundArchivePlayerInfo info;
    if (archive->ReadSoundArchivePlayerInfo(&info)) {
        channelCount = info.strmChannelCount;
    }
    strmBufferPool_.Setup(memory, size, channelCount);
    return true;
}

void SoundArchivePlayer::Update() {
    for (u32 i = 0; i < playerCount_; i++) {
        GetSoundPlayer(i).Update();
    }
    seqSounds_.SortPriorityList();
    strmSounds_.SortPriorityList();
    waveSounds_.SortPriorityList();
}

const SoundArchive& SoundArchivePlayer::GetSoundArchive() const {
    return *archive_;
}

SoundPlayer& SoundArchivePlayer::GetSoundPlayer(u32 id) {
    return players_[id];
}

const void* SoundArchivePlayer::detail_GetFileAddress(u32 id) const {
    if (fileManager_ != NULL) {
        if (const void* address = fileManager_->GetFileAddress(id)) {
            return address;
        }
    }
    if (const void* address = archive_->detail_GetFileAddress(id)) {
        return address;
    }
    if (const void* address = GetFileAddress(id)) {
        return address;
    }

    SoundArchive::FileInfo file;
    if (!archive_->detail_ReadFileInfo(id, &file)) {
        return NULL;
    }
    for (unsigned int i = 0; i < file.positionCount; i++) {
        SoundArchive::FilePos position;
        if (!archive_->detail_ReadFilePos(id, i, &position)) {
            continue;
        }
        const void* group = GetGroupAddress(position.groupId);
        if (group == NULL) {
            continue;
        }
        SoundArchive::GroupItemInfo item;
        if (!archive_->detail_ReadGroupItemInfo(position.groupId, position.index, &item)) {
            continue;
        }
        return static_cast<const u8*>(group) + item.offset;
    }
    return NULL;
}

const void* SoundArchivePlayer::detail_GetFileWaveDataAddress(u32 id) const {
    if (fileManager_ != NULL) {
        if (const void* address = fileManager_->GetFileWaveDataAddress(id)) {
            return address;
        }
    }
    if (const void* address = archive_->detail_GetWaveDataFileAddress(id)) {
        return address;
    }
    if (const void* address = GetFileWaveDataAddress(id)) {
        return address;
    }

    SoundArchive::FileInfo file;
    if (!archive_->detail_ReadFileInfo(id, &file)) {
        return NULL;
    }
    for (unsigned int i = 0; i < file.positionCount; i++) {
        SoundArchive::FilePos position;
        if (!archive_->detail_ReadFilePos(id, i, &position)) {
            continue;
        }
        const void* group = GetGroupWaveDataAddress(position.groupId);
        if (group == NULL) {
            continue;
        }
        SoundArchive::GroupItemInfo item;
        if (!archive_->detail_ReadGroupItemInfo(position.groupId, position.index, &item)) {
            continue;
        }
        return static_cast<const u8*>(group) + item.waveDataOffset;
    }
    return NULL;
}

const void* SoundArchivePlayer::GetGroupAddress(u32 id) const {
    if (groups_ == NULL) {
        return NULL;
    }
    if (id >= groups_->count) {
        return NULL;
    }
    return groups_->items[id].data;
}

void SoundArchivePlayer::SetGroupAddress(u32 id, const void* address) {
    if (groups_ == NULL) {
        return;
    }
    groups_->items[id].data = address;
}

const void* SoundArchivePlayer::GetGroupWaveDataAddress(u32 id) const {
    if (groups_ == NULL) {
        return NULL;
    }
    if (id >= groups_->count) {
        return NULL;
    }
    return groups_->items[id].waveData;
}

void SoundArchivePlayer::SetGroupWaveDataAddress(u32 id, const void* address) {
    if (groups_ == NULL) {
        return;
    }
    groups_->items[id].waveData = address;
}

const void* SoundArchivePlayer::GetFileAddress(u32 id) const {
    if (files_ == NULL) {
        return NULL;
    }
    if (id >= files_->count) {
        return NULL;
    }
    return files_->items[id].data;
}

const void* SoundArchivePlayer::GetFileWaveDataAddress(u32 id) const {
    if (files_ == NULL) {
        return NULL;
    }
    if (id >= files_->count) {
        return NULL;
    }
    return files_->items[id].waveData;
}

SoundStartable::StartResult SoundArchivePlayer::detail_SetupSound(SoundHandle* handle, u32 id, bool hold,
                                                                  const StartInfo* info) {
    return detail_SetupSoundImpl(handle, id, NULL, NULL, hold, info);
}

template <typename TSound>
TSound* SoundArchivePlayer::AllocSound(detail::SoundInstanceManager<TSound>* manager, u32 id, int priority,
                                       int ambientPriority, detail::BasicSound::AmbientInfo* ambientInfo) {
    TSound* sound = manager->Alloc(priority, ambientPriority);
    if (sound == NULL) {
        return NULL;
    }
    sound->SetId(id);
    if (ambientInfo != NULL) {
        sound->SetAmbientInfo(*ambientInfo);
    }
    return sound;
}

SoundStartable::StartResult SoundArchivePlayer::detail_SetupSoundImpl(SoundHandle* handle, u32 id,
                                                                      detail::BasicSound::AmbientInfo* ambientInfo,
                                                                      SoundActor* actor, bool hold,
                                                                      const StartInfo* info) {
    if (!IsAvailable()) {
        return START_ERR_NOT_AVAILABLE;
    }
    if (handle->IsAttachedSound()) {
        handle->DetachSound();
    }
    SoundArchive::SoundInfo soundInfo;
    if (!archive_->ReadSoundInfo(id, &soundInfo)) {
        return START_ERR_INVALID_SOUNDID;
    }

    StartInfo::StartOffsetType startType = StartInfo::START_OFFSET_TYPE_MILLISEC;
    int startOffset = 0;
    int playerPriority = soundInfo.playerPriority;
    u32 playerId = soundInfo.playerId;
    int actorPlayerId = soundInfo.actorPlayerId;
    const void* externalData = NULL;
    const char* externalLabel = NULL;
    if (info != NULL) {
        if (info->enableFlag & StartInfo::ENABLE_START_OFFSET) {
            startType = info->startOffsetType;
            startOffset = info->startOffset;
        }
        if (info->enableFlag & StartInfo::ENABLE_PLAYER_PRIORITY) {
            playerPriority = info->playerPriority;
        }
        if (info->enableFlag & StartInfo::ENABLE_PLAYER_ID) {
            playerId = info->playerId;
        }
        if (info->enableFlag & StartInfo::ENABLE_ACTOR_PLAYER_ID) {
            actorPlayerId = info->actorPlayerId;
        }
        if (info->enableFlag & StartInfo::ENABLE_SEQ_SOUND_INFO) {
            externalData = info->seqSoundInfo.data;
            externalLabel = info->seqSoundInfo.startLabel;
        }
    }

    int priority = playerPriority;
    if (hold) {
        priority--;
    }
    int ambientPriority = 0;
    if (ambientInfo != NULL) {
        ambientPriority = detail::BasicSound::GetAmbientPriority(*ambientInfo, id);
    }
    int allocPriority = priority + ambientPriority;
    allocPriority = ut::Clamp(allocPriority, static_cast<int>(detail::BasicSound::PRIORITY_MIN),
                              static_cast<int>(detail::BasicSound::PRIORITY_MAX));

    detail::ExternalSoundPlayer* actorPlayer = NULL;
    if (actor != NULL) {
        actorPlayer = actor->detail_GetActorPlayer(actorPlayerId);
        if (actorPlayer == NULL) {
            return START_ERR_INVALID_PARAMETER;
        }
    }

    detail::SoundThread::AutoLock lock;
    SoundPlayer& player = GetSoundPlayer(playerId);
    if (!player.detail_CanPlaySound(allocPriority)) {
        return START_ERR_LOW_PRIORITY;
    }
    if (actorPlayer != NULL) {
        if (!actorPlayer->detail_CanPlaySound(allocPriority)) {
            return START_ERR_LOW_PRIORITY;
        }
    }

    detail::BasicSound* sound = NULL;
    detail::SeqSound* seqSound = NULL;
    detail::StrmSound* strmSound = NULL;
    detail::WaveSound* waveSound = NULL;
    switch (archive_->GetSoundType(id)) {
    case SoundArchive::SOUND_TYPE_SEQ:
        seqSound = AllocSound(&seqSounds_, id, priority, ambientPriority, ambientInfo);
        if (seqSound == NULL) {
            return START_ERR_NOT_ENOUGH_INSTANCE;
        }
        sound = seqSound;
        break;
    case SoundArchive::SOUND_TYPE_STRM:
        strmSound = AllocSound(&strmSounds_, id, priority, ambientPriority, ambientInfo);
        if (strmSound == NULL) {
            return START_ERR_NOT_ENOUGH_INSTANCE;
        }
        sound = strmSound;
        break;
    case SoundArchive::SOUND_TYPE_WAVE:
        waveSound = AllocSound(&waveSounds_, id, priority, ambientPriority, ambientInfo);
        if (waveSound == NULL) {
            return START_ERR_NOT_ENOUGH_INSTANCE;
        }
        sound = waveSound;
        break;
    default:
        return START_ERR_INVALID_SOUNDID;
    }
    if (!player.detail_AppendSound(sound)) {
        sound->Shutdown();
        return START_ERR_UNKNOWN;
    }

    switch (archive_->GetSoundType(id)) {
    case SoundArchive::SOUND_TYPE_SEQ: {
        player.detail_AllocPlayerHeap(seqSound);
        SoundArchive::SeqSoundInfo typeInfo;
        if (!archive_->ReadSeqSoundInfo(id, &typeInfo)) {
            seqSound->Shutdown();
            return START_ERR_INVALID_SOUNDID;
        }
        StartResult result = PrepareSeqImpl(seqSound, &soundInfo, &typeInfo, startType, startOffset, externalData,
                                            externalLabel);
        if (result == START_SUCCESS) {
            break;
        }
        seqSound->Shutdown();
        return result;
    }
    case SoundArchive::SOUND_TYPE_STRM: {
        SoundArchive::StrmSoundInfo typeInfo;
        if (!archive_->detail_ReadStrmSoundInfo(id, &typeInfo)) {
            strmSound->Shutdown();
            return START_ERR_INVALID_SOUNDID;
        }
        StartResult result = PrepareStrmImpl(strmSound, &soundInfo, &typeInfo, startType, startOffset);
        if (result == START_SUCCESS) {
            break;
        }
        strmSound->Shutdown();
        return result;
    }
    case SoundArchive::SOUND_TYPE_WAVE: {
        SoundArchive::WaveSoundInfo typeInfo;
        if (!archive_->detail_ReadWaveSoundInfo(id, &typeInfo)) {
            waveSound->Shutdown();
            return START_ERR_INVALID_SOUNDID;
        }
        StartResult result = PrepareWaveSoundImpl(waveSound, &soundInfo, &typeInfo, startType, startOffset);
        if (result == START_SUCCESS) {
            break;
        }
        waveSound->Shutdown();
        return result;
    }
    default:
        sound->Shutdown();
        return START_ERR_INVALID_SOUNDID;
    }

    if (actorPlayer != NULL) {
        if (!actorPlayer->AppendSound(sound)) {
            sound->Shutdown();
            return START_ERR_UNKNOWN;
        }
    }
    if (actor != NULL) {
        sound->AttachSoundActor(actor);
    }
    if (hold) {
        sound->SetPlayerPriority(playerPriority);
    }
    handle->detail_AttachSound(sound);
    return START_SUCCESS;
}

SoundStartable::StartResult SoundArchivePlayer::PrepareSeqImpl(detail::SeqSound* sound,
    const SoundArchive::SoundInfo* commonInfo, const SoundArchive::SeqSoundInfo* info,
    StartInfo::StartOffsetType startType, int startOffset, const void* externalData, const char* externalLabel) {
    const detail::SeqFile::Header* file = NULL;
    ut::FileStream* stream = NULL;
    u32 offset = 0;
    u32 trackMask = info->trackMask;
    if (externalData != NULL) {
        file = static_cast<const detail::SeqFile::Header*>(externalData);
        offset = 0;
        detail::SeqFileReader reader(file);
        if (externalLabel != NULL) {
            bool isOk = reader.ReadOffsetByLabel(externalLabel, &offset);
            if (!isOk) {
                return START_ERR_INVALID_SEQ_START_LOCATION_LABEL;
            }
        }
        offset = detail::MmlParser::ParseAllocTrack(reader.GetBaseAddress(), offset, &trackMask);
    }
    if (file == NULL) {
        file = static_cast<const detail::SeqFile::Header*>(detail_GetFileAddress(commonInfo->fileId));
        offset = info->dataOffset;
        if (externalLabel != NULL) {
            detail::SeqFileReader reader(file);
            bool isOk = reader.ReadOffsetByLabel(externalLabel, &offset);
            if (!isOk) {
                return START_ERR_INVALID_SEQ_START_LOCATION_LABEL;
            }
        }
    }

    // Not in memory: it goes to the heap of the player
    if (file == NULL) {
        detail::PlayerHeap* heap = sound->GetPlayerHeap();
        if (heap == NULL) {
            return START_ERR_NOT_DATA_LOADED;
        }
        void* buffer = sound->GetFileStreamBuffer();
        s32 bufferSize = sound->GetFileStreamBufferSize();
        stream = archive_->detail_OpenFileStream(commonInfo->fileId, buffer, bufferSize);
        if (stream == NULL) {
            return START_ERR_CANNOT_OPEN_FILE;
        }
        if (heap->GetFreeSize() < stream->GetSize()) {
            stream->Close();
            return START_ERR_NOT_ENOUGH_PLAYER_HEAP;
        }
    }

    detail::SeqPlayer::SetupResult setupResult = sound->Setup(trackAllocator_, trackMask, &seqCallback_);
    while (setupResult != detail::SeqPlayer::SETUP_SUCCESS) {
        if (setupResult == detail::SeqPlayer::SETUP_ERR_CANNOT_ALLOCATE_TRACK) {
            if (seqSounds_.GetActiveCount() == 1) {
                if (stream != NULL) {
                    stream->Close();
                }
                return START_ERR_NOT_ENOUGH_INSTANCE;
            }
            detail::SeqSound* lowest = seqSounds_.GetLowestPrioritySound();
            if (sound == lowest) {
                if (stream != NULL) {
                    stream->Close();
                }
                return START_ERR_NOT_ENOUGH_INSTANCE;
            }
            lowest->Stop(0);
            setupResult = sound->Setup(trackAllocator_, trackMask, &seqCallback_);
        } else {
            return START_ERR_UNKNOWN;
        }
    }

    UpdateCommonSoundParam(sound, commonInfo);
    sound->SetChannelPriority(info->channelPriority);
    sound->SetReleasePriorityFix(info->isReleasePriorityFixed);
    sound->SetSeqUserprocCallback(userCallback_, userCallbackArg_);

    detail::SeqPlayer::OffsetType type;
    switch (startType) {
    case StartInfo::START_OFFSET_TYPE_MILLISEC:
        type = detail::SeqPlayer::OFFSET_TYPE_MILLISEC;
        break;
    case StartInfo::START_OFFSET_TYPE_TICK:
        type = detail::SeqPlayer::OFFSET_TYPE_TICK;
        break;
    case StartInfo::START_OFFSET_TYPE_SAMPLE:
        type = detail::SeqPlayer::OFFSET_TYPE_TICK;
        startOffset = 0;
        break;
    default:
        type = detail::SeqPlayer::OFFSET_TYPE_TICK;
        startOffset = 0;
        break;
    }
    if (file != NULL) {
        detail::SeqFileReader reader(file);
        sound->Prepare(reader.GetBaseAddress(), offset, type, startOffset);
    } else {
        sound->Prepare(stream, offset, type, startOffset);
    }
    return START_SUCCESS;
}

SoundStartable::StartResult SoundArchivePlayer::PrepareStrmImpl(detail::StrmSound* sound,
    const SoundArchive::SoundInfo* commonInfo, const SoundArchive::StrmSoundInfo* info,
    StartInfo::StartOffsetType startType, int startOffset) {
    detail::StrmPlayer::SetupResult setupResult =
        sound->Setup(&strmBufferPool_, info->channelCount, info->trackMask);
    while (setupResult != detail::StrmPlayer::SETUP_SUCCESS) {
        if (setupResult == detail::StrmPlayer::SETUP_ERR_CANNOT_ALLOCATE_BUFFER) {
            if (strmSounds_.GetActiveCount() == 1) {
                return START_ERR_NOT_ENOUGH_INSTANCE;
            }
            detail::StrmSound* lowest = strmSounds_.GetLowestPrioritySound();
            if (sound == lowest) {
                return START_ERR_NOT_ENOUGH_INSTANCE;
            }
            lowest->Stop(0);
            setupResult = sound->Setup(&strmBufferPool_, info->channelCount, info->trackMask);
        } else {
            return START_ERR_UNKNOWN;
        }
    }

    detail::StrmPlayer::StartOffsetType type;
    switch (startType) {
    case StartInfo::START_OFFSET_TYPE_MILLISEC:
        type = detail::StrmPlayer::START_OFFSET_TYPE_MILLISEC;
        break;
    case StartInfo::START_OFFSET_TYPE_TICK:
        type = detail::StrmPlayer::START_OFFSET_TYPE_SAMPLE;
        startOffset = 0;
        break;
    case StartInfo::START_OFFSET_TYPE_SAMPLE:
        type = detail::StrmPlayer::START_OFFSET_TYPE_SAMPLE;
        break;
    default:
        type = detail::StrmPlayer::START_OFFSET_TYPE_SAMPLE;
        startOffset = 0;
        break;
    }
    void* buffer = sound->GetFileStreamBuffer();
    s32 bufferSize = sound->GetFileStreamBufferSize();
    ut::FileStream* stream = archive_->detail_OpenFileStream(commonInfo->fileId, buffer, bufferSize);
    if (stream == NULL) {
        return START_ERR_CANNOT_OPEN_FILE;
    }
    bool isOk = sound->Prepare(type, startOffset, stream);
    if (!isOk) {
        return START_ERR_UNKNOWN;
    }
    UpdateCommonSoundParam(sound, commonInfo);
    return START_SUCCESS;
}

SoundStartable::StartResult SoundArchivePlayer::PrepareWaveSoundImpl(detail::WaveSound* sound,
    const SoundArchive::SoundInfo* commonInfo, const SoundArchive::WaveSoundInfo* info,
    StartInfo::StartOffsetType startType, int startOffset) {
    const void* file = detail_GetFileAddress(commonInfo->fileId);
    if (file == NULL) {
        return START_ERR_NOT_DATA_LOADED;
    }

    detail::WsdPlayer::StartOffsetType type;
    switch (startType) {
    case StartInfo::START_OFFSET_TYPE_MILLISEC:
        type = detail::WsdPlayer::START_OFFSET_TYPE_MILLISEC;
        break;
    case StartInfo::START_OFFSET_TYPE_TICK:
        type = detail::WsdPlayer::START_OFFSET_TYPE_SAMPLE;
        startOffset = 0;
        break;
    case StartInfo::START_OFFSET_TYPE_SAMPLE:
        type = detail::WsdPlayer::START_OFFSET_TYPE_SAMPLE;
        break;
    default:
        type = detail::WsdPlayer::START_OFFSET_TYPE_SAMPLE;
        startOffset = 0;
        break;
    }
    bool isOk = sound->Prepare(file, info->index, type, startOffset, &wsdCallback_, commonInfo->fileId);
    if (!isOk) {
        return START_ERR_UNKNOWN;
    }
    UpdateCommonSoundParam(sound, commonInfo);
    sound->SetChannelPriority(info->channelPriority);
    sound->SetReleasePriorityFix(info->isReleasePriorityFixed);
    return START_SUCCESS;
}

void SoundArchivePlayer::UpdateCommonSoundParam(detail::BasicSound* sound, const SoundArchive::SoundInfo* commonInfo) {
    sound->SetInitialVolume(commonInfo->volume / 127.0f);
    sound->SetRemoteFilter(commonInfo->remoteFilter);
    sound->SetPanMode(commonInfo->panMode);
    sound->SetPanCurve(commonInfo->panCurve);
}

void SoundArchivePlayer::InvalidateData(const void* start, const void* end) {
    if (files_ != NULL) {
        for (int i = 0; i < files_->count; i++) {
            const void* address = files_->items[i].data;
            if (start <= address && address <= end) {
                files_->items[i].data = NULL;
            }
        }
    }
    if (groups_ != NULL) {
        for (int i = 0; i < groups_->count; i++) {
            const void* address = groups_->items[i].data;
            if (start <= address && address <= end) {
                groups_->items[i].data = NULL;
            }
        }
    }
}

void SoundArchivePlayer::InvalidateWaveData(const void* start, const void* end) {
    if (files_ != NULL) {
        for (int i = 0; i < files_->count; i++) {
            const void* address = files_->items[i].waveData;
            if (start <= address && address <= end) {
                files_->items[i].waveData = NULL;
            }
        }
    }
    if (groups_ != NULL) {
        for (int i = 0; i < groups_->count; i++) {
            const void* address = groups_->items[i].waveData;
            if (start <= address && address <= end) {
                groups_->items[i].waveData = NULL;
            }
        }
    }
}

detail::Channel* SoundArchivePlayer::SeqNoteOnCallback::NoteOn(detail::SeqPlayer* seqPlayer, int,
                                                               const detail::NoteOnInfo& info) {
    if (!player_.IsAvailable()) {
        return NULL;
    }
    const SoundArchive& archive = player_.GetSoundArchive();
    u32 id = seqPlayer->GetId();
    SoundArchive::SeqSoundInfo soundInfo;
    if (!archive.ReadSeqSoundInfo(id, &soundInfo)) {
        return NULL;
    }
    SoundArchive::BankInfo bankInfo;
    if (!archive.ReadBankInfo(soundInfo.bankId, &bankInfo)) {
        return NULL;
    }
    const void* file = player_.detail_GetFileAddress(bankInfo.fileId);
    if (file == NULL) {
        return NULL;
    }
    detail::Bank bank(file);
    const void* waveData = player_.detail_GetFileWaveDataAddress(bankInfo.fileId);
    if (waveData == NULL) {
        return NULL;
    }
    bank.SetWaveDataAddress(waveData);
    detail::Channel* channel = bank.NoteOn(info);
    return channel;
}

bool SoundArchivePlayer::WsdCallback::GetWaveSoundData(detail::WaveSoundInfo* info, detail::WaveSoundNoteInfo* noteInfo,
                                                       detail::WaveInfo* wave, const void* file, int index,
                                                       int noteIndex, u32 arg) const {
    u32 fileId = arg;
    if (!player_.IsAvailable()) {
        return false;
    }
    const SoundArchive& archive = player_.GetSoundArchive();
    const void* waveData = player_.detail_GetFileWaveDataAddress(fileId);
    if (waveData == NULL) {
        return false;
    }
    detail::WsdFileReader reader(file);
    if (!reader.ReadWaveSoundInfo(info, index)) {
        return false;
    }
    if (!reader.ReadWaveSoundNoteInfo(noteInfo, index, noteIndex)) {
        return false;
    }
    if (!reader.ReadWaveInfo(noteInfo->waveIndex, wave, waveData)) {
        return false;
    }
    return true;
}

} // namespace snd
} // namespace nw4r
