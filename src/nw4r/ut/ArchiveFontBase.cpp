#include "nw4r/ut_archive_font.h"

namespace nw4r {
namespace ut {
namespace detail {

namespace {

enum Signature {
    SIGNATURE_ARCHIVE_FONT = 'RFNA',
    SIGNATURE_GLYPH_GROUPS = 'GLGR',
    SIGNATURE_INFORMATION = 'FINF',
    SIGNATURE_MAP = 'CMAP',
    SIGNATURE_WIDTH = 'CWDH',
    SIGNATURE_GLYPH = 'TGLP',
};

} // namespace

ArchiveFontBase::ArchiveFontBase() : glyphIndexAdjust_(NULL) {}

ArchiveFontBase::~ArchiveFontBase() {}

CharWidths ArchiveFontBase::GetCharWidths(u16 character) const {
    u16 index = GetGlyphIndex(character);
    if (AdjustIndex(index) == GLYPH_INDEX_NONE) {
        index = information_->alternateIndex;
    }
    return GetCharWidthsFromIndex(index);
}

bool ArchiveFontBase::HasGlyph(u16 character) const {
    u16 index = FindGlyphIndex(character);
    if (index != GLYPH_INDEX_NONE) {
        return AdjustIndex(index) != GLYPH_INDEX_NONE;
    }
    return false;
}

void ArchiveFontBase::SetResourceBuffer(void* buffer, FontInformation* information, u16* glyphIndexAdjust) {
    ResFontBase::SetResourceBuffer(buffer, information);
    glyphIndexAdjust_ = glyphIndexAdjust;
}

void* ArchiveFontBase::RemoveResourceBuffer() {
    glyphIndexAdjust_ = NULL;
    return ResFontBase::RemoveResourceBuffer();
}

u16 ArchiveFontBase::AdjustIndex(u16 index) const {
    const FontTextureGlyph* texture = information_->glyph;
    int glyphsPerSheet = texture->cellsPerRow * texture->cellsPerColumn;
    u16 offset = glyphIndexAdjust_[index / glyphsPerSheet];
    if (offset == SHEET_NOT_LOADED) {
        return GLYPH_INDEX_NONE;
    }
    return index - offset;
}

bool ArchiveFontBase::IncludeName(const char* list, const char* name) {
    u32 nameLength = strlen(name);
    const char* found = list - 1;
    while (true) {
        found = strstr(found + 1, name);
        if (found == NULL) {
            return false;
        }

        // The name must start and end with the item, without counting the spaces
        if (found != list) {
            const char* before = found - 1;
            while (before > list && *before == ' ') {
                before--;
            }
            if (*before != ',') {
                continue;
            }
        }
        const char* comma = strchr(found, ',');
        u32 length = comma != NULL ? comma - found : strlen(found);
        const char* after = found + nameLength;
        const char* end = found + length;
        while (after < end && *after == ' ') {
            after++;
        }
        if (after == end) {
            return true;
        }
    }
}

bool ArchiveFontBase::IsValidResource(const void* data, u32 size) {
    const BinaryFileHeader* file = static_cast<const BinaryFileHeader*>(data);
    if (!IsValidBinaryFile(file, SIGNATURE_ARCHIVE_FONT, 0x0104, 2)) {
        return false;
    }
    const FontGlyphGroupsBlock* groups = reinterpret_cast<const FontGlyphGroupsBlock*>(file + 1);
    if (groups->header.kind != SIGNATURE_GLYPH_GROUPS) {
        return false;
    }
    return groups->header.size + sizeof(BinaryFileHeader) <= size;
}

ArchiveFontBase::ConstructResult ArchiveFontBase::ConstructOpDispatch(ConstructContext* context, CachedStreamReader* stream) {
    if (context->blockIndex >= context->blockCount) {
        return CONSTRUCT_FINISH;
    }
    if (stream->GetRemain() < sizeof(BinaryBlockHeader)) {
        return RequestData(context, stream, sizeof(BinaryBlockHeader));
    }
    stream->CopyTo(&context->block, sizeof(BinaryBlockHeader));
    switch (context->block.kind) {
    case SIGNATURE_GLYPH_GROUPS:
        context->op = CONSTRUCT_OP_ANALYZE_GLYPH_GROUPS;
        break;
    case SIGNATURE_INFORMATION:
        context->op = CONSTRUCT_OP_ANALYZE_INFORMATION;
        break;
    case SIGNATURE_MAP:
        context->op = CONSTRUCT_OP_ANALYZE_MAP;
        break;
    case SIGNATURE_WIDTH:
        context->op = CONSTRUCT_OP_ANALYZE_WIDTH;
        break;
    case SIGNATURE_GLYPH:
        context->op = CONSTRUCT_OP_ANALYZE_GLYPH;
        break;
    default:
        context->op = CONSTRUCT_OP_FATAL_ERROR;
        return CONSTRUCT_ERROR;
    }
    context->blockIndex++;
    context->Align(4);
    return CONSTRUCT_CONTINUE;
}

ArchiveFontBase::ConstructResult ArchiveFontBase::ConstructOpAnalyzeFileHeader(ConstructContext* context, CachedStreamReader* stream) {
    if (stream->GetRemain() < sizeof(BinaryFileHeader)) {
        return RequestData(context, stream, sizeof(BinaryFileHeader));
    }
    if (context->GetRemain() < sizeof(BinaryFileHeader)) {
        return CONSTRUCT_ERROR;
    }
    stream->CopyTo(context->dest, sizeof(BinaryFileHeader));
    context->op = CONSTRUCT_OP_DISPATCH;
    return CONSTRUCT_CONTINUE;
}

// Chooses the sheets to load. The headers are at the start of the buffer only during this step.
ArchiveFontBase::ConstructResult ArchiveFontBase::ConstructOpAnalyzeGlyphGroups(ConstructContext* context, CachedStreamReader* stream) {
    u8* file = context->dest;
    const u32 bodySize = context->block.size - sizeof(BinaryBlockHeader);
    if (reinterpret_cast<BinaryFileHeader*>(file)->signature != SIGNATURE_ARCHIVE_FONT) {
        return CONSTRUCT_ERROR;
    }
    if (stream->GetRemain() < bodySize) {
        return RequestData(context, stream, bodySize);
    }
    if (context->GetRemain() < bodySize) {
        return CONSTRUCT_ERROR;
    }

    BinaryBlockHeader* block = reinterpret_cast<BinaryBlockHeader*>(file + sizeof(BinaryFileHeader));
    const u32 dataSize = context->block.size + sizeof(BinaryFileHeader);
    int sheetCount;
    u8* blockEnd = reinterpret_cast<u8*>(block) + context->block.size;
    memcpy(block, &context->block, sizeof(BinaryBlockHeader));
    stream->CopyTo(block + 1, bodySize);
    if (!IsValidResource(file, dataSize)) {
        return CONSTRUCT_ERROR;
    }

    FontGlyphGroupsAcs groups(file, sheetCount);
    const u16 glyphsPerSheet = groups.GetGlyphsPerSheet();
    const u32 blockCount = reinterpret_cast<BinaryFileHeader*>(file)->blockCount;
    const u32 tableSize = RoundUp(sheetCount * sizeof(u16), 4);
    const u32 remain = context->GetRemain();
    u16* table = reinterpret_cast<u16*>(RoundDown(reinterpret_cast<u32>(file) + remain - tableSize, 2));
    if (remain < (blockEnd - file) + tableSize) {
        return CONSTRUCT_ERROR;
    }

    for (int i = 0; i < groups.GetSheetCount(); i++) {
        table[i] = 0;
    }
    for (int set = 0; set < groups.GetSetCount(); set++) {
        const char* name = groups.GetSetName(set);
        if (context->groups[0] != '\0' && !IncludeName(context->groups, name)) {
            continue;
        }
        for (int sheet = 0; sheet < groups.GetSheetCount(); sheet++) {
            if (groups.UsesSheet(set, sheet)) {
                table[sheet] = 1;
            }
        }
    }
    {
        u32 missingGlyphs = 0;
        for (int i = 0; i < groups.GetSheetCount(); i++) {
            if (table[i] == 1) {
                table[i] = missingGlyphs;
            } else {
                table[i] = SHEET_NOT_LOADED;
                missingGlyphs += groups.GetGlyphsPerSheet();
            }
        }
    }

    u16* dest = reinterpret_cast<u16*>(context->dest);
    context->Advance(tableSize);
    memmove(dest, table, ((table + static_cast<u16>(sheetCount)) - table) * sizeof(u16));
    context->glyphIndexAdjust = dest;
    context->sheetCount = sheetCount;
    context->glyphsPerSheet = glyphsPerSheet;
    context->blockCount = blockCount;
    context->op = CONSTRUCT_OP_DISPATCH;
    return CONSTRUCT_CONTINUE;
}

ArchiveFontBase::ConstructResult ArchiveFontBase::ConstructOpAnalyzeInformation(ConstructContext* context, CachedStreamReader* stream) {
    u32 size = context->block.size - sizeof(BinaryBlockHeader);
    if (context->GetRemain() < size) {
        return CONSTRUCT_ERROR;
    }
    context->information = reinterpret_cast<FontInformation*>(context->dest);
    context->SetupTask(CONSTRUCT_OP_COPY, size, CONSTRUCT_OP_DISPATCH);
    return CONSTRUCT_CONTINUE;
}

ArchiveFontBase::ConstructResult ArchiveFontBase::ConstructOpAnalyzeMap(ConstructContext* context, CachedStreamReader* stream) {
    FontCodeMap* map = reinterpret_cast<FontCodeMap*>(context->dest);
    if (context->lastMap != NULL) {
        context->lastMap->next = map;
    } else {
        context->information->map = map;
    }
    context->lastMap = map;
    u32 size = context->block.size - sizeof(BinaryBlockHeader);
    if (context->GetRemain() < size) {
        return CONSTRUCT_ERROR;
    }
    context->SetupTask(CONSTRUCT_OP_COPY, size, CONSTRUCT_OP_DISPATCH);
    return CONSTRUCT_CONTINUE;
}

ArchiveFontBase::ConstructResult ArchiveFontBase::ConstructOpAnalyzeWidth(ConstructContext* context, CachedStreamReader* stream) {
    FontWidth* width = reinterpret_cast<FontWidth*>(context->dest);
    if (context->lastWidth != NULL) {
        context->lastWidth->next = width;
    } else {
        context->information->widths = width;
    }
    context->lastWidth = width;
    u32 size = context->block.size - sizeof(BinaryBlockHeader);
    if (context->GetRemain() < size) {
        return CONSTRUCT_ERROR;
    }
    context->SetupTask(CONSTRUCT_OP_COPY, size, CONSTRUCT_OP_DISPATCH);
    return CONSTRUCT_CONTINUE;
}

ArchiveFontBase::ConstructResult ArchiveFontBase::ConstructOpAnalyzeGlyph(ConstructContext* context, CachedStreamReader* stream) {
    if (stream->GetRemain() < sizeof(FontTextureGlyph)) {
        return RequestData(context, stream, sizeof(FontTextureGlyph));
    }
    if (context->GetRemain() < sizeof(FontTextureGlyph)) {
        return CONSTRUCT_ERROR;
    }
    context->information->glyph = reinterpret_cast<FontTextureGlyph*>(context->dest);
    context->CopyFrom(stream, sizeof(FontTextureGlyph));
    bool isCompressed = (context->information->glyph->sheetFormat & SHEET_FORMAT_COMPRESSED) != 0;
    context->information->glyph->sheetFormat &= SHEET_FORMAT_MASK;

    u16 sheetCount = 0;
    for (int i = 0; i < context->sheetCount; i++) {
        if (context->glyphIndexAdjust[i] != SHEET_NOT_LOADED) {
            sheetCount++;
        }
    }
    context->information->glyph->sheetCount = sheetCount;

    u32 sheetOffset = reinterpret_cast<u32>(context->information->glyph->sheets);
    context->Align(32);
    context->information->glyph->sheets = context->dest;
    u32 nextOp = isCompressed ? CONSTRUCT_OP_PREPARE_EXPAND_SHEET : CONSTRUCT_OP_PREPARE_COPY_SHEET;
    context->SetupTask(CONSTRUCT_OP_SKIP, sheetOffset - (context->streamOffset + stream->GetOffset()), nextOp);
    return CONSTRUCT_CONTINUE;
}

ArchiveFontBase::ConstructResult ArchiveFontBase::ConstructOpPrepareCopySheet(ConstructContext* context, CachedStreamReader* stream) {
    if (context->sheetIndex >= context->sheetCount) {
        context->op = CONSTRUCT_OP_DISPATCH;
        return CONSTRUCT_CONTINUE;
    }
    u32 sheetSize = context->information->glyph->sheetSize;
    if (context->glyphIndexAdjust[context->sheetIndex] != SHEET_NOT_LOADED) {
        if (context->GetRemain() < sheetSize) {
            return CONSTRUCT_ERROR;
        }
        context->SetupTask(CONSTRUCT_OP_COPY, sheetSize, CONSTRUCT_OP_PREPARE_COPY_SHEET);
    } else {
        context->SetupTask(CONSTRUCT_OP_SKIP, sheetSize, CONSTRUCT_OP_PREPARE_COPY_SHEET);
    }
    context->sheetIndex++;
    return CONSTRUCT_CONTINUE;
}

ArchiveFontBase::ConstructResult ArchiveFontBase::ConstructOpPrepareExpandSheet(ConstructContext* context, CachedStreamReader* stream) {
    if (context->sheetIndex >= context->sheetCount) {
        context->op = CONSTRUCT_OP_DISPATCH;
        return CONSTRUCT_CONTINUE;
    }
    if (stream->GetRemain() < sizeof(u32) * 2) {
        return RequestData(context, stream, sizeof(u32) * 2);
    }
    u32 sizeBuffer;
    u32 header;
    stream->CopyTo(&sizeBuffer, sizeof(u32));
    memcpy(&header, stream->stream_, sizeof(u32));
    u32 compressedSize = sizeBuffer;
    u32 size = CXGetUncompressedSize(&header);
    if (context->glyphIndexAdjust[context->sheetIndex] != SHEET_NOT_LOADED) {
        if (context->GetRemain() < compressedSize + sizeof(CXUncompContextHuffman)) {
            return CONSTRUCT_ERROR;
        }
        CXInitUncompContextHuffman(context->decoder, context->dest);
        context->SetupTask(CONSTRUCT_OP_EXPAND, compressedSize, CONSTRUCT_OP_PREPARE_EXPAND_SHEET);
        context->Advance(size);
    } else {
        context->SetupTask(CONSTRUCT_OP_SKIP, compressedSize, CONSTRUCT_OP_PREPARE_EXPAND_SHEET);
    }
    context->sheetIndex++;
    return CONSTRUCT_CONTINUE;
}

ArchiveFontBase::ConstructResult ArchiveFontBase::ConstructOpCopy(ConstructContext* context, CachedStreamReader* stream) {
    u32 size = stream->streamEnd_ - stream->stream_;
    if (size > context->taskSize) {
        size = context->taskSize;
    }
    memcpy(context->dest, stream->stream_, size);
    stream->stream_ += size;
    context->Advance(size);
    if (context->ReduceTaskSize(size) == 0) {
        context->op = context->nextOp;
    } else {
        return RequestData(context, stream, context->taskSize);
    }
    return CONSTRUCT_CONTINUE;
}

ArchiveFontBase::ConstructResult ArchiveFontBase::ConstructOpSkip(ConstructContext* context, CachedStreamReader* stream) {
    u32 size = Min(context->taskSize, stream->GetRemain());
    stream->Skip(size);
    if (context->ReduceTaskSize(size) == 0) {
        context->op = context->nextOp;
    } else {
        return RequestData(context, stream, context->taskSize);
    }
    return CONSTRUCT_CONTINUE;
}

ArchiveFontBase::ConstructResult ArchiveFontBase::ConstructOpExpand(ConstructContext* context, CachedStreamReader* stream) {
    u32 size = Min(context->taskSize, stream->GetRemain());
    const u8* data = stream->stream_;
    stream->stream_ += size;
    CXReadUncompHuffman(context->decoder, data, size);
    if (context->ReduceTaskSize(size) == 0) {
        context->op = context->nextOp;
    } else {
        return RequestData(context, stream, context->taskSize);
    }
    return CONSTRUCT_CONTINUE;
}

ArchiveFontBase::ConstructResult ArchiveFontBase::ConstructOpFatalError(ConstructContext* context, CachedStreamReader*) {
    context->op = CONSTRUCT_OP_FATAL_ERROR;
    return CONSTRUCT_ERROR;
}

void ArchiveFontBase::CachedStreamReader::Init() {
    streamStart_ = NULL;
    stream_ = NULL;
    streamEnd_ = NULL;
    cacheStart_ = NULL;
    cache_ = NULL;
    cacheEnd_ = NULL;
    requestedSize_ = 0;
}

void ArchiveFontBase::CachedStreamReader::Attach(const void* data, u32 size) {
    streamStart_ = static_cast<const u8*>(data);
    stream_ = static_cast<const u8*>(data);
    streamEnd_ = static_cast<const u8*>(data) + size;
}

// Keeps what is left in the free part of the buffer until the next piece arrives
bool ArchiveFontBase::CachedStreamReader::RequestData(ConstructContext* context, u32 size) {
    u32 remain = GetRemain();
    if (remain == 0) {
        cacheStart_ = NULL;
        cache_ = NULL;
        cacheEnd_ = NULL;
        requestedSize_ = 0;
    } else {
        if (context->GetRemain() < size * 2) {
            return false;
        }
        u8* cache = context->dest + size;
        MoveTo(cache, remain);
        cacheStart_ = cache;
        cache_ = cache;
        cacheEnd_ = cache + remain;
        requestedSize_ = size;
    }
    return true;
}

} // namespace detail
} // namespace ut
} // namespace nw4r
