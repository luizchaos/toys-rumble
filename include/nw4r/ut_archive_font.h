#ifndef NW4R_UT_ARCHIVE_FONT_H
#define NW4R_UT_ARCHIVE_FONT_H

#include "nw4r/ut.h"
#include "nw4r/ut_binary_file.h"
#include "revolution/cx.h"
#include <string.h>

// How a compressed font becomes a font in the memory

namespace nw4r {
namespace ut {

// Which sheets, widths and maps each group of glyphs needs
struct FontGlyphGroups {
    u32 sheetSize;
    u16 glyphsPerSheet;
    u16 setCount;
    u16 sheetCount;
    u16 widthCount;
    u16 mapCount;
    u16 nameOffsets[];
};

struct FontGlyphGroupsBlock {
    BinaryBlockHeader header;
    FontGlyphGroups body;
};

namespace detail {

class FontGlyphGroupsAcs {
public:
    explicit FontGlyphGroupsAcs(const void* file) {
        file_ = static_cast<const u8*>(file);
        block_ = reinterpret_cast<const FontGlyphGroupsBlock*>(file_ + sizeof(BinaryFileHeader));
        sheetFlagSize_ = (GetSheetCount() + 31) / 32 * sizeof(u32);
        widthFlagSize_ = (GetWidthCount() + 31) / 32 * sizeof(u32);
        mapFlagSize_ = (GetMapCount() + 31) / 32 * sizeof(u32);

        const u32 sheetSizes = RoundUp(sizeof(BinaryFileHeader) + sizeof(BinaryBlockHeader) + sizeof(FontGlyphGroups) -
                                           sizeof(u16) + GetSetCount() * sizeof(u16),
                                       4);
        const u32 widthSizes = RoundUp(sheetSizes + GetSheetCount() * sizeof(u32), 4);
        const u32 mapSizes = RoundUp(widthSizes + GetWidthCount() * sizeof(u32), 4);
        const u32 sheetFlags = RoundUp(mapSizes + GetMapCount() * sizeof(u32), 4);
        const u32 widthFlags = RoundUp(sheetFlags + sheetFlagSize_ * GetSetCount(), 4);
        const u32 mapFlags = RoundUp(widthFlags + widthFlagSize_ * GetSetCount(), 4);
        sheetSizes_ = reinterpret_cast<const u32*>(sheetSizes + reinterpret_cast<u32>(file_));
        widthSizes_ = reinterpret_cast<const u32*>(widthSizes + reinterpret_cast<u32>(file_));
        mapSizes_ = reinterpret_cast<const u32*>(mapSizes + reinterpret_cast<u32>(file_));
        sheetFlags_ = reinterpret_cast<const u32*>(sheetFlags + reinterpret_cast<u32>(file_));
        widthFlags_ = reinterpret_cast<const u32*>(widthFlags + reinterpret_cast<u32>(file_));
        mapFlags_ = reinterpret_cast<const u32*>(mapFlags + reinterpret_cast<u32>(file_));
    }

    FontGlyphGroupsAcs(const void* file, int& sheetCount) {
        file_ = static_cast<const u8*>(file);
        block_ = reinterpret_cast<const FontGlyphGroupsBlock*>(file_ + sizeof(BinaryFileHeader));
        sheetCount = GetSheetCount();
        sheetFlagSize_ = (sheetCount + 31) / 32 * sizeof(u32);
        widthFlagSize_ = (GetWidthCount() + 31) / 32 * sizeof(u32);
        mapFlagSize_ = (GetMapCount() + 31) / 32 * sizeof(u32);

        const u32 sheetSizes = RoundUp(sizeof(BinaryFileHeader) + sizeof(BinaryBlockHeader) + sizeof(FontGlyphGroups) -
                                           sizeof(u16) + GetSetCount() * sizeof(u16),
                                       4);
        const u32 widthSizes = RoundUp(sheetSizes + sheetCount * sizeof(u32), 4);
        const u32 mapSizes = RoundUp(widthSizes + GetWidthCount() * sizeof(u32), 4);
        const u32 sheetFlags = RoundUp(mapSizes + GetMapCount() * sizeof(u32), 4);
        const u32 widthFlags = RoundUp(sheetFlags + sheetFlagSize_ * GetSetCount(), 4);
        const u32 mapFlags = RoundUp(widthFlags + widthFlagSize_ * GetSetCount(), 4);
        sheetSizes_ = reinterpret_cast<const u32*>(sheetSizes + reinterpret_cast<u32>(file_));
        widthSizes_ = reinterpret_cast<const u32*>(widthSizes + reinterpret_cast<u32>(file_));
        mapSizes_ = reinterpret_cast<const u32*>(mapSizes + reinterpret_cast<u32>(file_));
        sheetFlags_ = reinterpret_cast<const u32*>(sheetFlags + reinterpret_cast<u32>(file_));
        widthFlags_ = reinterpret_cast<const u32*>(widthFlags + reinterpret_cast<u32>(file_));
        mapFlags_ = reinterpret_cast<const u32*>(mapFlags + reinterpret_cast<u32>(file_));
    }

    u32 GetSheetSize() const { return block_->body.sheetSize; }
    u16 GetGlyphsPerSheet() const { return block_->body.glyphsPerSheet; }
    u16 GetSetCount() const { return block_->body.setCount; }
    u16 GetSheetCount() const { return block_->body.sheetCount; }
    u16 GetWidthCount() const { return block_->body.widthCount; }
    u16 GetMapCount() const { return block_->body.mapCount; }
    const char* GetSetName(int set) const {
        return static_cast<const char*>(AddOffset(file_, block_->body.nameOffsets[set]));
    }
    u32 GetWidthSize(int index) const { return widthSizes_[index]; }
    u32 GetMapSize(int index) const { return mapSizes_[index]; }

    // 32 flags at once
    u32 GetSheetFlags(int set, int word) const { return sheetFlags_[set * sheetFlagSize_ / sizeof(u32) + word]; }
    u32 GetWidthFlags(int set, int word) const { return widthFlags_[set * widthFlagSize_ / sizeof(u32) + word]; }
    u32 GetMapFlags(int set, int word) const { return mapFlags_[set * mapFlagSize_ / sizeof(u32) + word]; }

    bool UsesSheet(int set, int sheet) const { return IsBitOn(sheetFlags_, set * sheetFlagSize_ * 8 + sheet); }

private:
    static bool IsBitOn(const u32* bits, u32 index) { return (bits[index / 32] << (index % 32)) & 0x80000000; }

    const u8* file_;
    const FontGlyphGroupsBlock* block_;
    const u32* sheetSizes_;
    const u32* widthSizes_;
    const u32* mapSizes_;
    const u32* sheetFlags_;
    const u32* widthFlags_;
    const u32* mapFlags_;
    u32 sheetFlagSize_;
    u32 widthFlagSize_;
    u32 mapFlagSize_;
};

// The data that arrives in pieces. What was left of the previous piece stays in a cache.
class ArchiveFontBase::CachedStreamReader {
public:
    void Init();
    void Attach(const void* data, u32 size);
    bool RequestData(ConstructContext* context, u32 size);

    u32 GetRemain() const { return (streamEnd_ - stream_) + (cacheEnd_ - cache_); }
    u32 GetOffset() const { return (stream_ - streamStart_) + (cache_ - cacheStart_); }

    void CopyTo(void* dest, u32 size) {
        u32 cachedSize = cacheEnd_ - cache_;
        u8* bytes = static_cast<u8*>(dest);
        if (cachedSize >= size) {
            memcpy(bytes, cache_, size);
            cache_ += size;
        } else {
            u32 streamSize = size - cachedSize;
            memcpy(bytes, cache_, cachedSize);
            memcpy(bytes + cachedSize, stream_, streamSize);
            cache_ = cacheEnd_;
            stream_ += streamSize;
        }
    }

    void MoveTo(void* dest, u32 size) {
        u32 cachedSize = cacheEnd_ - cache_;
        u8* bytes = static_cast<u8*>(dest);
        if (cachedSize >= size) {
            memmove(bytes, cache_, size);
            cache_ += size;
        } else {
            u32 streamSize = size - cachedSize;
            memmove(bytes, cache_, cachedSize);
            memmove(bytes + cachedSize, stream_, streamSize);
            cache_ = cacheEnd_;
            stream_ += streamSize;
        }
    }

    void Skip(u32 size) {
        u32 cachedSize = cacheEnd_ - cache_;
        if (cachedSize > size) {
            cache_ += size;
        } else {
            u32 streamSize = size - cachedSize;
            cache_ = cacheEnd_;
            stream_ += streamSize;
        }
    }

    const u8* streamStart_;
    const u8* stream_;
    const u8* streamEnd_;
    const u8* cacheStart_;
    const u8* cache_;
    const u8* cacheEnd_;
    u32 requestedSize_;
};

struct ArchiveFontBase::ConstructContext {
    u32 GetRemain() const { return bufferEnd - dest; }
    void Advance(u32 size) { dest += size; }
    void CopyFrom(CachedStreamReader* reader, u32 size) {
        reader->CopyTo(dest, size);
        Advance(size);
    }
    void Align(u32 alignment) { dest = static_cast<u8*>(RoundUp(dest, alignment)); }

    void SetupTask(u32 task, u32 size, u32 next) {
        taskSize = size;
        op = task;
        nextOp = next;
    }
    u32 ReduceTaskSize(u32 size) {
        if (size > taskSize) {
            size = taskSize;
        }
        taskSize -= size;
        return taskSize;
    }

    FontInformation* information;
    FontWidth* lastWidth;
    FontCodeMap* lastMap;
    u32 op;
    BinaryBlockHeader block;
    u32 streamOffset;
    CachedStreamReader stream;
    CXUncompContextHuffman* decoder;
    const char* groups;
    u16* glyphIndexAdjust;
    u8* buffer;
    u8* bufferEnd;
    u8* dest;
    u32 nextOp;
    u32 taskSize;
    u32 blockCount;
    u32 blockIndex;
    u16 sheetIndex;
    u16 sheetCount;
    u16 glyphsPerSheet;
};

inline ArchiveFontBase::ConstructResult ArchiveFontBase::RequestData(ConstructContext* context,
                                                                     CachedStreamReader* stream, u32 size) {
    context->streamOffset += stream->GetOffset();
    return stream->RequestData(context, size) ? CONSTRUCT_MORE_DATA : CONSTRUCT_ERROR;
}

} // namespace detail
} // namespace ut
} // namespace nw4r

#endif
