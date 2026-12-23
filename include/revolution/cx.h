#ifndef REVOLUTION_CX_H
#define REVOLUTION_CX_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

// The first byte of compressed data has the type in the upper half and a parameter in the lower half. The next three
// bytes are the uncompressed size, little-endian. When they are 0, the size is in the four bytes that follow.
#define CX_TYPE_MASK 0xF0
#define CX_TYPE_LZ 0x10
#define CX_TYPE_HUFFMAN 0x20
#define CX_TYPE_RUN_LENGTH 0x30
#define CX_TYPE_LH 0x40
#define CX_TYPE_LRC 0x50
#define CX_TYPE_DIFF 0x80

#define CX_ERR_SUCCESS 0
#define CX_ERR_UNSUPPORTED -1
#define CX_ERR_SRC_SHORTAGE -2
#define CX_ERR_SRC_REMAINDER -3
#define CX_ERR_DEST_OVERRUN -4
#define CX_ERR_ILLEGAL_TABLE -5

u32 CXGetUncompressedSize(const void* src);

// These trust the data
void CXUncompressLZ(const void* src, void* dest);
void CXUncompressHuffman(const void* src, void* dest);

// These check it, and return one of the errors above
s32 CXSecureUncompressRL(const void* src, u32 srcSize, void* dest);
s32 CXSecureUncompressLZ(const void* src, u32 srcSize, void* dest);
s32 CXSecureUncompressHuffman(const void* src, u32 srcSize, void* dest);
s32 CXSecureUnfilterDiff(const void* src, u32 srcSize, void* dest);
s32 CXSecureUncompressLH(const void* src, u32 srcSize, u8* dest, void* work);
s32 CXSecureUncompressLRC(const void* src, u32 srcSize, u8* dest, void* work);

// Uncompresses data that arrives in pieces
typedef struct CXUncompContextHuffman {
    u8* dest;
    s32 destLeft;
    s32 destLimit; // Stops after this many bytes when it is not 0
    u8* node;
    u32 srcWord;
    u32 destWord;
    s16 treeLeft; // Bytes of the tree still to read, or negative before its size is known
    u8 srcBits;
    u8 destBits;
    u8 symbolBits;
    u8 headerLeft;
    u8 reserved[2];
    u8 tree[0x200];
} CXUncompContextHuffman;

void CXInitUncompContextHuffman(CXUncompContextHuffman* context, void* dest);

// Returns how many bytes are still missing, or an error
s32 CXReadUncompHuffman(CXUncompContextHuffman* context, const void* data, u32 size);

#ifdef __cplusplus
}
#endif

#endif
