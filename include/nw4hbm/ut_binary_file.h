#ifndef NW4HBM_UT_BINARY_FILE_H
#define NW4HBM_UT_BINARY_FILE_H

#include "types.h"

// The resource files of the library have a header and then blocks, each one with its own header

namespace nw4hbm {
namespace ut {

struct BinaryBlockHeader {
    u32 kind;
    u32 size; // With the header
};

struct BinaryFileHeader {
    u32 signature;
    u16 byteOrder;
    u16 version;
    u32 fileSize;
    u16 headerSize;
    u16 blockCount;
};

bool IsValidBinaryFile(const BinaryFileHeader* file, u32 signature, u16 version, u16 minBlockCount);

// The first block when `block` is the header of the file
inline BinaryBlockHeader* GetNextBlock(void* block, u32 size) {
    return reinterpret_cast<BinaryBlockHeader*>(static_cast<char*>(block) + size);
}

} // namespace ut
} // namespace nw4hbm

#endif
