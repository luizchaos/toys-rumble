#include "nw4hbm/ut_binary_file.h"

namespace nw4hbm {
namespace ut {

bool IsValidBinaryFile(const BinaryFileHeader* file, u32 signature, u16 version, u16 minBlockCount) {
    if (file->signature != signature) {
        return false;
    }
    if (file->byteOrder != 0xFEFF) {
        return false;
    }
    if (file->version != version) {
        return false;
    }
    if (file->fileSize < sizeof(BinaryFileHeader) + minBlockCount * sizeof(BinaryBlockHeader)) {
        return false;
    }
    if (file->blockCount < minBlockCount) {
        return false;
    }
    return true;
}

} // namespace ut
} // namespace nw4hbm
