#include <string.h>

#include "nw4r/snd_archive.h"

namespace nw4r {
namespace snd {
namespace detail {

// Before the version 1.1 the table had the types of the sounds
const u32 SOUND_INFO_OFFSET_V1_0 = 0x1C;

SoundArchiveFileReader::SoundArchiveFileReader()
    : info_(NULL), stringBase_(NULL), strings_(NULL), soundTree_(NULL), playerTree_(NULL), groupTree_(NULL),
      bankTree_(NULL) {}

void SoundArchiveFileReader::Init(const void* file) {
    if (IsValidFileHeader(file)) {
        header_ = *static_cast<const SoundArchiveFile::Header*>(file);
    }
}

bool SoundArchiveFileReader::IsValidFileHeader(const void* file) {
    const ut::BinaryFileHeader* header = static_cast<const ut::BinaryFileHeader*>(file);
    if (header->signature != SoundArchiveFile::SIGNATURE) {
        return false;
    }
    if (header->version < 0x0100) {
        return false;
    }
    if (header->version > SoundArchiveFile::VERSION) {
        return false;
    }
    return true;
}

void SoundArchiveFileReader::SetStringChunk(const void* chunk, u32) {
    const SoundArchiveFile::SymbolBlock* block = static_cast<const SoundArchiveFile::SymbolBlock*>(chunk);
    const SoundArchiveFile::StringOffsets* offsets = &block->offsets;
    stringBase_ = offsets;
    strings_ = static_cast<const SoundArchiveFile::StringTable*>(GetPtrConst(stringBase_, offsets->table));
    soundTree_ = static_cast<const SoundArchiveFile::StringTree*>(GetPtrConst(stringBase_, offsets->soundTree));
    playerTree_ = static_cast<const SoundArchiveFile::StringTree*>(GetPtrConst(stringBase_, offsets->playerTree));
    groupTree_ = static_cast<const SoundArchiveFile::StringTree*>(GetPtrConst(stringBase_, offsets->groupTree));
    bankTree_ = static_cast<const SoundArchiveFile::StringTree*>(GetPtrConst(stringBase_, offsets->bankTree));
}

void SoundArchiveFileReader::SetInfoChunk(const void* chunk, u32) {
    const SoundArchiveFile::InfoBlock* block = static_cast<const SoundArchiveFile::InfoBlock*>(chunk);
    info_ = &block->info;
}

SoundArchive::SoundType SoundArchiveFileReader::GetSoundType(u32 id) const {
    SoundArchiveFile::SoundType type;
    const SoundArchiveFile::SoundTable* table = Util::GetDataRefAddress0(info_->sounds, info_);
    if (table == NULL) {
        return SoundArchive::SOUND_TYPE_INVALID;
    }
    if (id >= table->count) {
        return SoundArchive::SOUND_TYPE_INVALID;
    }

    if (GetVersion() >= 0x0101) {
        const SoundArchiveFile::SoundCommonInfo* sound = Util::GetDataRefAddress0(table->items[id], info_);
        if (sound == NULL) {
            return SoundArchive::SOUND_TYPE_INVALID;
        }
        type = static_cast<SoundArchiveFile::SoundType>(sound->soundType);
    } else {
        type = static_cast<SoundArchiveFile::SoundType>(table->items[id].dataType);
    }

    switch (type) {
    case SoundArchiveFile::SOUND_TYPE_SEQ:
        return SoundArchive::SOUND_TYPE_SEQ;
    case SoundArchiveFile::SOUND_TYPE_STRM:
        return SoundArchive::SOUND_TYPE_STRM;
    case SoundArchiveFile::SOUND_TYPE_WAVE:
        return SoundArchive::SOUND_TYPE_WAVE;
    default:
        return SoundArchive::SOUND_TYPE_INVALID;
    }
}

bool SoundArchiveFileReader::ReadSoundInfo(u32 id, SoundArchive::SoundInfo* info) const {
    const SoundArchiveFile::SoundCommonInfo* source = impl_GetSoundInfo(id);
    if (source == NULL) {
        return false;
    }
    info->fileId = source->fileId;
    info->playerId = source->playerId;
    info->actorPlayerId = source->actorPlayerId;
    info->playerPriority = source->playerPriority;
    info->volume = source->volume;
    info->remoteFilter = source->remoteFilter;
    if (GetVersion() >= 0x0102) {
        info->panMode = static_cast<PanMode>(source->panMode);
        info->panCurve = static_cast<PanCurve>(source->panCurve);
    } else {
        info->panMode = PAN_MODE_BALANCE;
        info->panCurve = PAN_CURVE_SQRT;
    }
    return true;
}

bool SoundArchiveFileReader::ReadSound3DParam(u32 id, SoundArchive::Sound3DParam* param) const {
    const SoundArchiveFile::SoundCommonInfo* sound = impl_GetSoundInfo(id);
    if (sound == NULL) {
        return false;
    }
    const SoundArchiveFile::Sound3DParam* source = Util::GetDataRefAddress0(sound->param3d, info_);
    if (source == NULL) {
        return false;
    }
    param->flags = source->flags;
    param->decayCurve = source->decayCurve;
    param->decayRatio = source->decayRatio;
    param->dopplerFactor = source->dopplerFactor;
    return true;
}

bool SoundArchiveFileReader::ReadSeqSoundInfo(u32 id, SoundArchive::SeqSoundInfo* info) const {
    const SoundArchiveFile::SeqSoundInfo* source = impl_GetSeqSoundInfo(id);
    if (source == NULL) {
        return false;
    }
    info->dataOffset = source->dataOffset;
    info->bankId = source->bankId;
    info->channelPriority = source->channelPriority;
    info->trackMask = source->trackMask;
    if (GetVersion() >= 0x0103) {
        info->isReleasePriorityFixed = source->isReleasePriorityFixed;
    } else {
        info->isReleasePriorityFixed = false;
    }
    return true;
}

bool SoundArchiveFileReader::ReadStrmSoundInfo(u32 id, SoundArchive::StrmSoundInfo* info) const {
    const SoundArchiveFile::StrmSoundInfo* source = impl_GetStrmSoundInfo(id);
    if (source == NULL) {
        return false;
    }
    info->startPosition = source->startPosition;
    info->trackMask = source->trackMask;
    if (GetVersion() >= 0x0104) {
        info->channelCount = source->channelCount;
    } else {
        info->channelCount = 0;
        for (u16 mask = source->channelCount; mask != 0; mask >>= 1) {
            if (mask & 1) {
                info->channelCount++;
            } else if (mask != 0) {
                return false;
            }
        }
    }
    return true;
}

bool SoundArchiveFileReader::ReadWaveSoundInfo(u32 id, SoundArchive::WaveSoundInfo* info) const {
    const SoundArchiveFile::WaveSoundInfo* source = impl_GetWaveSoundInfo(id);
    if (source == NULL) {
        return false;
    }
    info->index = source->index;
    info->channelPriority = source->channelPriority;
    if (GetVersion() >= 0x0103) {
        info->isReleasePriorityFixed = source->isReleasePriorityFixed;
    } else {
        info->isReleasePriorityFixed = false;
    }
    return true;
}

bool SoundArchiveFileReader::ReadBankInfo(u32 id, SoundArchive::BankInfo* info) const {
    const SoundArchiveFile::BankInfo* source = impl_GetBankInfo(id);
    if (source == NULL) {
        return false;
    }
    info->fileId = source->fileId;
    return true;
}

bool SoundArchiveFileReader::ReadPlayerInfo(u32 id, SoundArchive::PlayerInfo* info) const {
    const SoundArchiveFile::PlayerInfo* source = impl_GetPlayerInfo(id);
    if (source == NULL) {
        return false;
    }
    info->playableSoundCount = source->playableSoundCount;
    info->heapSize = source->heapSize;
    return true;
}

bool SoundArchiveFileReader::ReadGroupInfo(u32 id, SoundArchive::GroupInfo* info) const {
    const SoundArchiveFile::GroupInfo* source = impl_GetGroupInfo(id);
    if (source == NULL) {
        return false;
    }
    const SoundArchiveFile::GroupItemTable* items = Util::GetDataRefAddress0(source->items, info_);
    if (items == NULL) {
        return false;
    }
    info->externalPath = Util::GetDataRefAddress0(source->externalPath, info_);
    info->offset = source->offset;
    info->size = source->size;
    info->waveDataOffset = source->waveDataOffset;
    info->waveDataSize = source->waveDataSize;
    info->itemCount = items->count;
    return true;
}

bool SoundArchiveFileReader::ReadGroupItemInfo(u32 id, u32 index, SoundArchive::GroupItemInfo* info) const {
    const SoundArchiveFile::GroupInfo* group = impl_GetGroupInfo(id);
    if (group == NULL) {
        return false;
    }
    const SoundArchiveFile::GroupItemTable* items = Util::GetDataRefAddress0(group->items, info_);
    if (items == NULL) {
        return false;
    }
    if (index >= items->count) {
        return false;
    }
    const SoundArchiveFile::GroupItemInfo* source = Util::GetDataRefAddress0(items->items[index], info_);
    if (source == NULL) {
        return false;
    }
    info->fileId = source->fileId;
    info->offset = source->offset;
    info->size = source->size;
    info->waveDataOffset = source->waveDataOffset;
    info->waveDataSize = source->waveDataSize;
    return true;
}

bool SoundArchiveFileReader::ReadSoundArchivePlayerInfo(SoundArchive::SoundArchivePlayerInfo* info) const {
    const SoundArchiveFile::SoundArchivePlayerInfo* source = Util::GetDataRefAddress0(info_->archivePlayer, info_);
    if (info == NULL) {
        return false;
    }
    info->seqSoundCount = source->seqSoundCount;
    info->seqTrackCount = source->seqTrackCount;
    info->strmSoundCount = source->strmSoundCount;
    info->strmTrackCount = source->strmTrackCount;
    info->strmChannelCount = source->strmChannelCount;
    info->waveSoundCount = source->waveSoundCount;
    info->waveTrackCount = source->waveTrackCount;
    return true;
}

u32 SoundArchiveFileReader::GetPlayerCount() const {
    const SoundArchiveFile::PlayerTable* table = Util::GetDataRefAddress0(info_->players, info_);
    if (table == NULL) {
        return 0;
    }
    return table->count;
}

// The last group is the one of the files out of the archive
u32 SoundArchiveFileReader::GetGroupCount() const {
    const SoundArchiveFile::GroupTable* table = Util::GetDataRefAddress0(info_->groups, info_);
    if (table == NULL) {
        return 0;
    }
    return table->count - 1;
}

u32 SoundArchiveFileReader::GetSoundUserParam(u32 id) const {
    const SoundArchiveFile::SoundCommonInfo* sound = impl_GetSoundInfo(id);
    if (sound == NULL) {
        return 0;
    }
    return sound->userParams[0];
}

u32 SoundArchiveFileReader::GetFileCount() const {
    const SoundArchiveFile::FileTable* table = Util::GetDataRefAddress0(info_->files, info_);
    if (table == NULL) {
        return 0;
    }
    return table->count;
}

bool SoundArchiveFileReader::ReadFileInfo(u32 id, SoundArchive::FileInfo* info) const {
    const SoundArchiveFile::FileTable* table = Util::GetDataRefAddress0(info_->files, info_);
    if (table == NULL) {
        return false;
    }
    if (id >= table->count) {
        return false;
    }
    const SoundArchiveFile::FileInfo* source = Util::GetDataRefAddress0(table->items[id], info_);
    if (source == NULL) {
        return false;
    }
    const SoundArchiveFile::FilePosTable* positions = Util::GetDataRefAddress0(source->positions, info_);
    if (positions == NULL) {
        return false;
    }
    info->fileSize = source->fileSize;
    info->waveDataFileSize = source->waveDataFileSize;
    info->externalPath = Util::GetDataRefAddress0(source->externalPath, info_);
    info->positionCount = positions->count;
    return true;
}

bool SoundArchiveFileReader::ReadFilePos(u32 id, u32 index, SoundArchive::FilePos* position) const {
    const SoundArchiveFile::FileTable* table = Util::GetDataRefAddress0(info_->files, info_);
    if (table == NULL) {
        return false;
    }
    if (id >= table->count) {
        return false;
    }
    const SoundArchiveFile::FileInfo* source = Util::GetDataRefAddress0(table->items[id], info_);
    if (source == NULL) {
        return false;
    }
    const SoundArchiveFile::FilePosTable* positions = Util::GetDataRefAddress0(source->positions, info_);
    if (positions == NULL) {
        return false;
    }
    if (index >= positions->count) {
        return false;
    }
    const SoundArchive::FilePos* sourcePosition = Util::GetDataRefAddress0(positions->items[index], info_);
    if (sourcePosition == NULL) {
        return false;
    }
    *position = *sourcePosition;
    return true;
}

const char* SoundArchiveFileReader::GetString(u32 id) const {
    if (id == SoundArchive::INVALID_ID) {
        return NULL;
    }
    if (strings_ == NULL) {
        return NULL;
    }
    return static_cast<const char*>(GetPtrConst(stringBase_, strings_->offsets.items[id]));
}

u32 SoundArchiveFileReader::ConvertLabelStringToId(const SoundArchiveFile::StringTree* tree, const char* label) const {
    if (tree == NULL) {
        return SoundArchive::INVALID_ID;
    }
    if (tree->root >= tree->nodes.count) {
        return SoundArchive::INVALID_ID;
    }
    const SoundArchiveFile::StringTreeNode* node = &tree->nodes.items[tree->root];
    u32 length = strlen(label);
    while (!(node->flags & SoundArchiveFile::StringTreeNode::FLAG_LEAF)) {
        int position = node->bit >> 3;
        int bit = node->bit & 7;
        u32 index;
        if (position < static_cast<int>(length) && (1 << (7 - bit)) & label[position]) {
            index = node->right;
        } else {
            index = node->left;
        }
        node = &tree->nodes.items[index];
    }
    if (strcmp(label, GetString(node->stringId)) == 0) {
        return node->id;
    }
    return SoundArchive::INVALID_ID;
}

const SoundArchiveFile::SoundCommonInfo* SoundArchiveFileReader::impl_GetSoundInfo(u32 id) const {
    const SoundArchiveFile::SoundTable* table = Util::GetDataRefAddress0(info_->sounds, info_);
    if (table == NULL) {
        return NULL;
    }
    if (id >= table->count) {
        return NULL;
    }
    if (GetVersion() >= 0x0101) {
        return Util::GetDataRefAddress0(table->items[id], info_);
    }
    return static_cast<const SoundArchiveFile::SoundCommonInfo*>(ut::AddOffset(info_, table->items[id].value));
}

bool SoundArchiveFileReader::impl_GetSoundInfoOffset(u32 id, SoundArchiveFile::SoundInfoRef* ref) const {
    const SoundArchiveFile::SoundTable* table = Util::GetDataRefAddress0(info_->sounds, info_);
    if (table == NULL) {
        return false;
    }
    if (id >= table->count) {
        return false;
    }
    if (GetVersion() >= 0x0101) {
        const SoundArchiveFile::SoundCommonInfo* sound = Util::GetDataRefAddress0(table->items[id], info_);
        if (sound == NULL) {
            return false;
        }
        *ref = sound->info;
        return true;
    }

    SoundArchiveFile::SoundInfoRef oldRef;
    oldRef.refType = table->items[id].refType;
    oldRef.dataType = table->items[id].dataType;
    oldRef.value = table->items[id].value + SOUND_INFO_OFFSET_V1_0;
    *ref = oldRef;
    return true;
}

const SoundArchiveFile::SeqSoundInfo* SoundArchiveFileReader::impl_GetSeqSoundInfo(u32 id) const {
    if (GetSoundType(id) != SoundArchive::SOUND_TYPE_SEQ) {
        return NULL;
    }
    SoundArchiveFile::SoundInfoRef ref;
    if (!impl_GetSoundInfoOffset(id, &ref)) {
        return NULL;
    }
    return Util::GetDataRefAddress1(ref, info_);
}

const SoundArchiveFile::StrmSoundInfo* SoundArchiveFileReader::impl_GetStrmSoundInfo(u32 id) const {
    if (GetSoundType(id) != SoundArchive::SOUND_TYPE_STRM) {
        return NULL;
    }
    SoundArchiveFile::SoundInfoRef ref;
    if (!impl_GetSoundInfoOffset(id, &ref)) {
        return NULL;
    }
    return Util::GetDataRefAddress2(ref, info_);
}

const SoundArchiveFile::WaveSoundInfo* SoundArchiveFileReader::impl_GetWaveSoundInfo(u32 id) const {
    if (GetSoundType(id) != SoundArchive::SOUND_TYPE_WAVE) {
        return NULL;
    }
    SoundArchiveFile::SoundInfoRef ref;
    if (!impl_GetSoundInfoOffset(id, &ref)) {
        return NULL;
    }
    return Util::GetDataRefAddress3(ref, info_);
}

const SoundArchiveFile::BankInfo* SoundArchiveFileReader::impl_GetBankInfo(u32 id) const {
    const SoundArchiveFile::BankTable* table = Util::GetDataRefAddress0(info_->banks, info_);
    if (table == NULL) {
        return NULL;
    }
    if (id >= table->count) {
        return NULL;
    }
    return Util::GetDataRefAddress0(table->items[id], info_);
}

const SoundArchiveFile::PlayerInfo* SoundArchiveFileReader::impl_GetPlayerInfo(u32 id) const {
    const SoundArchiveFile::PlayerTable* table = Util::GetDataRefAddress0(info_->players, info_);
    if (table == NULL) {
        return NULL;
    }
    if (id >= table->count) {
        return NULL;
    }
    return Util::GetDataRefAddress0(table->items[id], info_);
}

const SoundArchiveFile::GroupInfo* SoundArchiveFileReader::impl_GetGroupInfo(u32 id) const {
    const SoundArchiveFile::GroupTable* table = Util::GetDataRefAddress0(info_->groups, info_);
    if (table == NULL) {
        return NULL;
    }
    if (id >= table->count) {
        return NULL;
    }
    return Util::GetDataRefAddress0(table->items[id], info_);
}

} // namespace detail
} // namespace snd
} // namespace nw4r
