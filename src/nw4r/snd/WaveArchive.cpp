#include "nw4r/snd_files.h"

namespace nw4r {
namespace snd {
namespace detail {

WaveArchiveReader::WaveArchiveReader(const void* file) : table_(NULL), data_(NULL) {
    if (!VerifyFileHeader(file)) {
        return;
    }
    const WaveArchive::FileHeader* header = static_cast<const WaveArchive::FileHeader*>(file);
    const WaveArchive::TableBlock* table =
        static_cast<const WaveArchive::TableBlock*>(ut::AddOffset(header, header->tableOffset));
    const WaveArchive::DataBlock* data =
        static_cast<const WaveArchive::DataBlock*>(ut::AddOffset(header, header->dataOffset));
    table_ = table;
    data_ = data;
}

const WaveFile::FileHeader* WaveArchiveReader::GetWaveFile(int index) const {
    if (table_ == NULL) {
        return NULL;
    }
    if (data_ == NULL) {
        return NULL;
    }
    if (index < 0) {
        return NULL;
    }
    if (index >= table_->files.count) {
        return NULL;
    }
    Util::DataRef<WaveFile::FileHeader> ref = table_->files.items[index].file;
    const WaveFile::FileHeader* file = Util::GetDataRefAddress0(ref, data_);
    return file;
}

bool WaveArchiveReader::VerifyFileHeader(const void* file) {
    const ut::BinaryFileHeader* header = static_cast<const ut::BinaryFileHeader*>(file);
    if (header->signature != WaveArchive::SIGNATURE) {
        return false;
    }
    if (header->version < WaveArchive::VERSION) {
        return false;
    }
    if (header->version > WaveArchive::VERSION) {
        return false;
    }
    return true;
}

} // namespace detail
} // namespace snd
} // namespace nw4r
