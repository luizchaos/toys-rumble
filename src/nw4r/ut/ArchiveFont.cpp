#include "nw4r/ut_archive_font.h"

namespace nw4r {
namespace ut {

namespace {

inline bool IsEmpty(const char* text) {
    return *text == '\0';
}

} // namespace

ArchiveFont::ArchiveFont() {}

ArchiveFont::~ArchiveFont() {}

u32 ArchiveFont::GetRequireBufferSize(const void* file, const char* groups) {
    if (!IsValidResource(file, HEADER_SIZE)) {
        return 0;
    }
    detail::FontGlyphGroupsAcs access(file);
    int sheetCount = 0;
    u32 widthSize = 0;
    u32 mapSize = 0;

    for (int word = 0; word * 32 < access.GetSheetCount(); word++) {
        u32 flags = 0;
        for (int set = 0; set < access.GetSetCount(); set++) {
            const char* name = access.GetSetName(set);
            if (IsEmpty(groups) || IncludeName(groups, name)) {
                flags |= access.GetSheetFlags(set, word);
            }
        }
        sheetCount += math::CntBit1(flags);
    }

    for (int word = 0; word * 32 < access.GetWidthCount(); word++) {
        u32 flags = 0;
        for (int set = 0; set < access.GetSetCount(); set++) {
            const char* name = access.GetSetName(set);
            if (IsEmpty(groups) || IncludeName(groups, name)) {
                flags |= access.GetWidthFlags(set, word);
            }
        }
        for (int bit = 0; bit < 32; bit++) {
            if ((flags << bit) & 0x80000000) {
                widthSize += access.GetWidthSize(word * 32 + bit) - sizeof(BinaryBlockHeader);
            }
        }
    }

    for (int word = 0; word * 32 < access.GetMapCount(); word++) {
        u32 flags = 0;
        for (int set = 0; set < access.GetSetCount(); set++) {
            const char* name = access.GetSetName(set);
            if (IsEmpty(groups) || IncludeName(groups, name)) {
                flags |= access.GetMapFlags(set, word);
            }
        }
        for (int bit = 0; bit < 32; bit++) {
            if ((flags << bit) & 0x80000000) {
                mapSize += access.GetMapSize(word * 32 + bit) - sizeof(BinaryBlockHeader);
            }
        }
    }

    u32 tableSize = RoundUp(access.GetSheetCount() * sizeof(u16), 4);
    u32 sheetSize = RoundUp(sheetCount * access.GetSheetSize(), 4);
    u32 blockSize = Max<u32>(widthSize + mapSize, sizeof(CXUncompContextHuffman));
    return RoundUp(tableSize + sizeof(FontInformation) + sizeof(FontTextureGlyph), 32) + sheetSize + blockSize;
}

inline void ArchiveFont::InitStreamingConstruct(ConstructContext* context, void* buffer, u32 size,
                                                const char* groups) {
    context->stream.Init();
    context->groups = groups;
    context->glyphIndexAdjust = NULL;
    context->buffer = static_cast<u8*>(buffer);
    context->bufferEnd = static_cast<u8*>(buffer) + size;
    context->dest = static_cast<u8*>(buffer);
    context->decoder =
        static_cast<CXUncompContextHuffman*>(RoundDown(context->bufferEnd - sizeof(CXUncompContextHuffman), 4));
    context->nextOp = CONSTRUCT_OP_COUNT + 1;
    context->taskSize = 0;
    context->blockCount = 1;
    context->blockIndex = 0;
    context->sheetIndex = 0;
    context->sheetCount = 0;
    context->glyphsPerSheet = 0;
    context->streamOffset = 0;
    context->information = NULL;
    context->lastWidth = NULL;
    context->lastMap = NULL;
    context->op = CONSTRUCT_OP_ANALYZE_FILE_HEADER;
}

ArchiveFont::ConstructResult ArchiveFont::StreamingConstruct(ConstructContext* context, const void* data, u32 size) {
    if (information_ != NULL) {
        return context->blockIndex < context->blockCount ? CONSTRUCT_ERROR : CONSTRUCT_FINISH;
    }

    ConstructResult result = CONSTRUCT_CONTINUE;
    CachedStreamReader& stream = context->stream;
    CachedStreamReader* reader = &stream;
    stream.Attach(data, size);
    while (result == CONSTRUCT_CONTINUE) {
        switch (context->op) {
        case CONSTRUCT_OP_DISPATCH:
            result = ConstructOpDispatch(context, reader);
            break;
        case CONSTRUCT_OP_ANALYZE_FILE_HEADER:
            result = ConstructOpAnalyzeFileHeader(context, reader);
            break;
        case CONSTRUCT_OP_ANALYZE_GLYPH_GROUPS:
            result = ConstructOpAnalyzeGlyphGroups(context, reader);
            break;
        case CONSTRUCT_OP_ANALYZE_INFORMATION:
            result = ConstructOpAnalyzeInformation(context, reader);
            break;
        case CONSTRUCT_OP_ANALYZE_MAP:
            result = ConstructOpAnalyzeMap(context, reader);
            break;
        case CONSTRUCT_OP_ANALYZE_WIDTH:
            result = ConstructOpAnalyzeWidth(context, reader);
            break;
        case CONSTRUCT_OP_ANALYZE_GLYPH:
            result = ConstructOpAnalyzeGlyph(context, reader);
            break;
        case CONSTRUCT_OP_PREPARE_COPY_SHEET:
            result = ConstructOpPrepareCopySheet(context, reader);
            break;
        case CONSTRUCT_OP_PREPARE_EXPAND_SHEET:
            result = ConstructOpPrepareExpandSheet(context, reader);
            break;
        case CONSTRUCT_OP_COPY:
            result = ConstructOpCopy(context, reader);
            break;
        case CONSTRUCT_OP_SKIP:
            result = ConstructOpSkip(context, reader);
            break;
        case CONSTRUCT_OP_EXPAND:
            result = ConstructOpExpand(context, reader);
            break;
        case CONSTRUCT_OP_FATAL_ERROR:
            result = ConstructOpFatalError(context, reader);
            break;
        default:
            context->op = CONSTRUCT_OP_FATAL_ERROR;
            result = CONSTRUCT_ERROR;
            break;
        }
    }

    if (result == CONSTRUCT_FINISH && information_ == NULL) {
        DCFlushRange(context->buffer, context->bufferEnd - context->buffer);
        SetResourceBuffer(context->buffer, context->information, context->glyphIndexAdjust);
        if (AdjustIndex(information_->alternateIndex) == GLYPH_INDEX_NONE) {
            information_->alternateIndex = 0;
        }
        InitReaderFunc(GetEncoding());
    }
    return result;
}

bool ArchiveFont::Construct(void* buffer, u32 size, const void* file, const char* groups) {
    u32 fileSize = static_cast<const BinaryFileHeader*>(file)->fileSize;
    ConstructContext context;
    InitStreamingConstruct(&context, buffer, size, groups);
    return StreamingConstruct(&context, file, fileSize) == CONSTRUCT_FINISH;
}

void* ArchiveFont::Destroy() {
    return RemoveResourceBuffer();
}

void ArchiveFont::GetGlyph(Glyph* glyph, u16 character) const {
    GetGlyphFromIndex(glyph, GetGlyphIndex(character));
}

void ArchiveFont::GetGlyphFromIndex(Glyph* glyph, u16 index) const {
    const FontTextureGlyph* texture = information_->glyph;
    u16 loadedIndex = AdjustIndex(index);
    if (loadedIndex == GLYPH_INDEX_NONE) {
        index = information_->alternateIndex;
        loadedIndex = AdjustIndex(index);
    }
    u32 cellsPerSheet = texture->cellsPerRow * texture->cellsPerColumn;
    u32 cell = loadedIndex % cellsPerSheet;
    u32 sheet = loadedIndex / cellsPerSheet;
    u32 column = cell % texture->cellsPerRow;
    u32 row = cell / texture->cellsPerRow;
    u32 x = column * (texture->cellWidth + 1);
    u32 y = row * (texture->cellHeight + 1);

    glyph->texture = texture->sheets + sheet * texture->sheetSize;
    glyph->widths = GetCharWidthsFromIndex(index);
    glyph->height = texture->cellHeight;
    glyph->textureFormat = static_cast<GXTexFmt>(texture->sheetFormat);
    glyph->textureWidth = texture->sheetWidth;
    glyph->textureHeight = texture->sheetHeight;
    glyph->cellX = x + 1;
    glyph->cellY = y + 1;
}

} // namespace ut
} // namespace nw4r
