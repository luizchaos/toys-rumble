#include "nw4hbm/ut.h"

#include "nw4hbm/ut_binary_file.h"

namespace nw4hbm {
namespace ut {

namespace {

enum Signature {
    SIGNATURE_FONT = 'RFNT',
    SIGNATURE_FONT_READY = 'RFNU', // The offsets are pointers already
    SIGNATURE_INFORMATION = 'FINF',
    SIGNATURE_GLYPH = 'TGLP',
    SIGNATURE_WIDTH = 'CWDH',
    SIGNATURE_MAP = 'CMAP',
    SIGNATURE_GLYPH_GROUPS = 'GLGR',
};

template <typename T> inline void ResolveOffset(T*& pointer, void* base) {
    pointer = reinterpret_cast<T*>(static_cast<char*>(base) + reinterpret_cast<s32>(pointer));
}

} // namespace

ResFont::ResFont() {}

ResFont::~ResFont() {}

bool ResFont::SetResource(void* resource) {
    BinaryFileHeader* file = static_cast<BinaryFileHeader*>(resource);
    FontInformation* information = NULL;
    if (!IsManaging(NULL)) {
        return false;
    }

    if (file->signature == SIGNATURE_FONT_READY) {
        BinaryBlockHeader* block = GetNextBlock(file, file->headerSize);
        for (int i = 0; i < file->blockCount; i++) {
            if (block->kind == SIGNATURE_INFORMATION) {
                information = reinterpret_cast<FontInformation*>(block + 1);
                break;
            }
            block = GetNextBlock(block, block->size);
        }
    } else {
        if (file->version == 0x0104) {
            if (!IsValidBinaryFile(file, SIGNATURE_FONT, 0x0104, 2)) {
                return false;
            }
        } else if (!IsValidBinaryFile(file, SIGNATURE_FONT, 0x0102, 2)) {
            return false;
        }
        information = Rebuild(file);
    }
    if (information == NULL) {
        return false;
    }
    SetResourceBuffer(file, information);
    InitReaderFunc(GetEncoding());
    return true;
}

void ResFont::RemoveResource() {
    RemoveResourceBuffer();
}

FontInformation* ResFont::Rebuild(BinaryFileHeader* file) {
    BinaryBlockHeader* block = GetNextBlock(file, file->headerSize);
    FontInformation* information = NULL;
    for (int i = 0; i < file->blockCount; i++) {
        switch (block->kind) {
        case SIGNATURE_INFORMATION:
            information = reinterpret_cast<FontInformation*>(block + 1);
            ResolveOffset<FontTextureGlyph>(information->glyph, file);
            if (information->widths != NULL) {
                ResolveOffset<FontWidth>(information->widths, file);
            }
            if (information->map != NULL) {
                ResolveOffset<FontCodeMap>(information->map, file);
            }
            break;
        case SIGNATURE_GLYPH:
            ResolveOffset<u8>(reinterpret_cast<FontTextureGlyph*>(block + 1)->sheets, file);
            break;
        case SIGNATURE_WIDTH: {
            FontWidth* width = reinterpret_cast<FontWidth*>(block + 1);
            if (width->next != NULL) {
                ResolveOffset<FontWidth>(width->next, file);
            }
            break;
        }
        case SIGNATURE_MAP: {
            FontCodeMap* map = reinterpret_cast<FontCodeMap*>(block + 1);
            if (map->next != NULL) {
                ResolveOffset<FontCodeMap>(map->next, file);
            }
            break;
        }
        case SIGNATURE_GLYPH_GROUPS:
            break;
        default:
            return NULL;
        }
        block = GetNextBlock(block, block->size);
    }
    file->signature = SIGNATURE_FONT_READY;
    return information;
}

} // namespace ut
} // namespace nw4hbm
