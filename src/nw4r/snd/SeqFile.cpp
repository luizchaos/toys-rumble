#include <string.h>

#include "nw4r/snd_files.h"

namespace nw4r {
namespace snd {
namespace detail {

bool SeqFileReader::IsValidFileHeader(const void* file) {
    const ut::BinaryFileHeader* header = static_cast<const ut::BinaryFileHeader*>(file);
    if (header->signature != SeqFile::SIGNATURE) {
        return false;
    }
    if (header->version < SeqFile::VERSION) {
        return false;
    }
    if (header->version > SeqFile::VERSION) {
        return false;
    }
    return true;
}

SeqFileReader::SeqFileReader(const void* file) : header_(NULL), data_(NULL) {
    if (!IsValidFileHeader(file)) {
        return;
    }
    header_ = static_cast<const SeqFile::Header*>(file);
    data_ = static_cast<const SeqFile::DataBlock*>(ut::AddOffset(header_, header_->dataOffset));
}

const void* SeqFileReader::GetBaseAddress() const {
    return ut::AddOffset(data_, data_->baseOffset);
}

bool SeqFileReader::ReadOffsetByLabel(const char* label, u32* offset) const {
    const SeqFile::LabelBlock* block = reinterpret_cast<const SeqFile::LabelBlock*>(
        ut::AddOffset(header_, Util::ReadBigEndian(header_->labelOffset)));
    if (block == NULL) {
        return false;
    }
    u32 length = strlen(label);
    for (int i = 0; i < Util::ReadBigEndian(block->labels.count); i++) {
        u32 infoOffset = block->labels.items[i];
        const SeqFile::LabelInfo* info = reinterpret_cast<const SeqFile::LabelInfo*>(
            ut::AddOffset(block, Util::ReadBigEndian(infoOffset) + sizeof(ut::BinaryBlockHeader)));
        if (length == Util::ReadBigEndian(info->nameLength) && strncmp(label, info->name, length) == 0) {
            *offset = Util::ReadBigEndian(info->offset);
            return true;
        }
    }
    return false;
}

} // namespace detail
} // namespace snd
} // namespace nw4r
