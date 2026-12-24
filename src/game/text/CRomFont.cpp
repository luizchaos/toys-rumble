#include "game/text/CRomFont.h"

#include "game/core/Memory.h"

CRomFont::CRomFont() {
    void* buffer = Memory::AllocFromMEM2(GetRequireBufferSize(), 32);
    buffer_.reset(static_cast<u8*>(buffer), Memory::Free);
    Load(buffer_.get());
    SetEncoding(nw4r::ut::FONT_ENCODING_UTF16);
}

CRomFont::~CRomFont() {
    Unload();
}
