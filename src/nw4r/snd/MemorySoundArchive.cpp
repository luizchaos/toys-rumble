#include <string.h>

#include "nw4r/snd_archive.h"

namespace nw4r {
namespace snd {

#pragma push
#pragma dont_inline on
// The linker discards it, but not the function of the stream that it uses
u32 GetStreamOffsetAlign(const ut::IOStream* stream) {
    return stream->ut::IOStream::GetOffsetAlign();
}
#pragma pop

MemorySoundArchive::MemorySoundArchive() : file_(NULL) {}

MemorySoundArchive::~MemorySoundArchive() {}

bool MemorySoundArchive::Setup(const void* file) {
    fileReader_.Init(file);
    SoundArchive::Setup(&fileReader_);
    const void* info = ut::AddOffset(file, fileReader_.GetInfoChunkOffset());
    fileReader_.SetInfoChunk(info, fileReader_.GetInfoChunkSize());
    const void* strings = ut::AddOffset(file, fileReader_.GetLabelStringChunkOffset());
    fileReader_.SetStringChunk(strings, fileReader_.GetLabelStringChunkSize());
    file_ = file;
    return true;
}

void MemorySoundArchive::Shutdown() {
    file_ = NULL;
    SoundArchive::Shutdown();
}

const void* MemorySoundArchive::detail_GetFileAddress(u32 id) const {
    SoundArchive::FilePos position;
    if (!detail_ReadFilePos(id, 0, &position)) {
        return NULL;
    }
    SoundArchive::GroupInfo group;
    if (!detail_ReadGroupInfo(position.groupId, &group)) {
        return NULL;
    }
    SoundArchive::GroupItemInfo item;
    if (!detail_ReadGroupItemInfo(position.groupId, position.index, &item)) {
        return NULL;
    }
    if (group.externalPath != NULL) {
        return NULL;
    }
    return ut::AddOffset(file_, group.offset + item.offset);
}

const void* MemorySoundArchive::detail_GetWaveDataFileAddress(u32 id) const {
    SoundArchive::FilePos position;
    if (!detail_ReadFilePos(id, 0, &position)) {
        return NULL;
    }
    SoundArchive::GroupInfo group;
    if (!detail_ReadGroupInfo(position.groupId, &group)) {
        return NULL;
    }
    SoundArchive::GroupItemInfo item;
    if (!detail_ReadGroupItemInfo(position.groupId, position.index, &item)) {
        return NULL;
    }
    if (group.externalPath != NULL) {
        return NULL;
    }
    return ut::AddOffset(file_, group.waveDataOffset + item.waveDataOffset);
}

ut::FileStream* MemorySoundArchive::OpenStream(void* buffer, int size, u32 offset, u32 length) const {
    if (file_ == NULL) {
        return NULL;
    }
    if (size < sizeof(MemoryFileStream)) {
        return NULL;
    }
    return new (buffer) MemoryFileStream(ut::AddOffset(file_, offset), length);
}

ut::FileStream* MemorySoundArchive::OpenExtStream(void*, int, const char*, u32, u32) const {
    return NULL;
}

int MemorySoundArchive::detail_GetRequiredStreamBufferSize() const {
    return sizeof(MemoryFileStream);
}

void MemorySoundArchive::MemoryFileStream::Close() {
    data_ = NULL;
    size_ = 0;
    position_ = 0;
}

s32 MemorySoundArchive::MemoryFileStream::Read(void* buffer, u32 size) {
    u32 readSize = ut::Min(size, size_ - position_);
    memcpy(buffer, ut::AddOffset(data_, position_), readSize);
    return readSize;
}

void MemorySoundArchive::MemoryFileStream::Seek(s32 offset, u32 origin) {
    switch (origin) {
    case SEEK_ORIGIN_BEG:
        position_ = offset;
        break;
    case SEEK_ORIGIN_CUR:
        position_ += offset;
        break;
    case SEEK_ORIGIN_END:
        position_ = size_ - offset;
        break;
    default:
        return;
    }
}

} // namespace snd
} // namespace nw4r
