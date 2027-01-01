#include "nw4hbm/ut.h"

namespace nw4hbm {
namespace ut {

void Font::InitReaderFunc(FontEncoding encoding) {
    switch (encoding) {
    case FONT_ENCODING_UTF8:
        read_ = &CharStrmReader::ReadNextCharUTF8;
        break;
    case FONT_ENCODING_UTF16:
        read_ = &CharStrmReader::ReadNextCharUTF16;
        break;
    case FONT_ENCODING_SJIS:
        read_ = &CharStrmReader::ReadNextCharSJIS;
        break;
    case FONT_ENCODING_CP1252:
    default:
        read_ = &CharStrmReader::ReadNextCharCP1252;
        break;
    }
}

} // namespace ut
} // namespace nw4hbm
