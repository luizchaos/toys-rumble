#include <string.h>

#include "nw4r/snd_archive.h"

namespace nw4r {
namespace snd {

SoundArchive::SoundArchive() : reader_(NULL) {
    externalRoot_[0] = '/';
    externalRoot_[1] = '\0';
}

SoundArchive::~SoundArchive() {}

bool SoundArchive::IsAvailable() const {
    return reader_ != NULL;
}

void SoundArchive::Setup(detail::SoundArchiveFileReader* reader) {
    reader_ = reader;
}

void SoundArchive::Shutdown() {
    reader_ = NULL;
}

u32 SoundArchive::GetPlayerCount() const {
    return reader_->GetPlayerCount();
}

u32 SoundArchive::GetGroupCount() const {
    return reader_->GetGroupCount();
}

u32 SoundArchive::ConvertLabelStringToSoundId(const char* label) const {
    return reader_->ConvertLabelStringToSoundId(label);
}

u32 SoundArchive::GetSoundUserParam(u32 id) const {
    return reader_->GetSoundUserParam(id);
}

SoundArchive::SoundType SoundArchive::GetSoundType(u32 id) const {
    return reader_->GetSoundType(id);
}

bool SoundArchive::ReadSoundInfo(u32 id, SoundInfo* info) const {
    return reader_->ReadSoundInfo(id, info);
}

bool SoundArchive::ReadSeqSoundInfo(u32 id, SeqSoundInfo* info) const {
    return reader_->ReadSeqSoundInfo(id, info);
}

bool SoundArchive::detail_ReadStrmSoundInfo(u32 id, StrmSoundInfo* info) const {
    return reader_->ReadStrmSoundInfo(id, info);
}

bool SoundArchive::detail_ReadWaveSoundInfo(u32 id, WaveSoundInfo* info) const {
    return reader_->ReadWaveSoundInfo(id, info);
}

bool SoundArchive::ReadPlayerInfo(u32 id, PlayerInfo* info) const {
    return reader_->ReadPlayerInfo(id, info);
}

bool SoundArchive::ReadSoundArchivePlayerInfo(SoundArchivePlayerInfo* info) const {
    return reader_->ReadSoundArchivePlayerInfo(info);
}

bool SoundArchive::detail_ReadSound3DParam(u32 id, Sound3DParam* param) const {
    return reader_->ReadSound3DParam(id, param);
}

bool SoundArchive::ReadBankInfo(u32 id, BankInfo* info) const {
    return reader_->ReadBankInfo(id, info);
}

bool SoundArchive::detail_ReadGroupInfo(u32 id, GroupInfo* info) const {
    return reader_->ReadGroupInfo(id, info);
}

bool SoundArchive::detail_ReadGroupItemInfo(u32 id, u32 index, GroupItemInfo* info) const {
    return reader_->ReadGroupItemInfo(id, index, info);
}

u32 SoundArchive::detail_GetFileCount() const {
    return reader_->GetFileCount();
}

bool SoundArchive::detail_ReadFileInfo(u32 id, FileInfo* info) const {
    return reader_->ReadFileInfo(id, info);
}

bool SoundArchive::detail_ReadFilePos(u32 id, u32 index, FilePos* position) const {
    return reader_->ReadFilePos(id, index, position);
}

inline ut::FileStream* SoundArchive::OpenExtStreamImpl(void* buffer, int size, const char* path, u32 offset,
                                                       u32 length) const {
    const char* fullPath;
    char pathBuffer[FILE_PATH_MAX + 1];
    if (path[0] == '/') {
        fullPath = path;
    } else {
        u32 pathLength = strlen(path);
        u32 rootLength = strlen(externalRoot_);
        if (pathLength + rootLength >= FILE_PATH_MAX + 1) {
            return NULL;
        }
        strncpy(pathBuffer, externalRoot_, rootLength + 1);
        strncat(pathBuffer, path, pathLength + 1);
        fullPath = pathBuffer;
    }
    return OpenExtStream(buffer, size, fullPath, offset, length);
}

ut::FileStream* SoundArchive::detail_OpenFileStream(u32 id, void* buffer, int size) const {
    FileInfo file;
    if (!detail_ReadFileInfo(id, &file)) {
        return NULL;
    }
    if (file.externalPath != NULL) {
        return OpenExtStreamImpl(buffer, size, file.externalPath, 0, file.fileSize);
    }

    FilePos position;
    if (!detail_ReadFilePos(id, 0, &position)) {
        return NULL;
    }
    GroupInfo group;
    if (!detail_ReadGroupInfo(position.groupId, &group)) {
        return NULL;
    }
    GroupItemInfo item;
    if (!detail_ReadGroupItemInfo(position.groupId, position.index, &item)) {
        return NULL;
    }

    u32 offset = group.offset + item.offset;
    u32 length = item.size;
    if (group.externalPath != NULL) {
        return OpenExtStreamImpl(buffer, size, group.externalPath, offset, length);
    }
    return OpenStream(buffer, size, offset, length);
}

} // namespace snd
} // namespace nw4r
