#include "nw4hbm/ut.h"

namespace nw4hbm {
namespace ut {

namespace {

inline bool IsSjisLeadByte(u8 byte) {
    return ((0x81 <= byte && byte < 0xA0) || 0xE0 <= byte) ? true : false;
}

} // namespace

u16 CharStrmReader::ReadNextCharUTF8() {
    u16 character;
    if (!(GetChar<u8>(0) & 0x80)) {
        character = GetChar<u8>(0);
        Skip<u8>(1);
    } else if ((GetChar<u8>(0) & 0xE0) == 0xC0) {
        character = ((GetChar<u8>(0) & 0x1F) << 6) | (GetChar<u8>(1) & 0x3F);
        Skip<u8>(2);
    } else {
        character = ((GetChar<u8>(0) & 0x1F) << 12) | ((GetChar<u8>(1) & 0x3F) << 6) | (GetChar<u8>(2) & 0x3F);
        Skip<u8>(3);
    }
    return character;
}

u16 CharStrmReader::ReadNextCharUTF16() {
    const u16 character = GetChar<u16>(0);
    Skip<u16>(1);
    return character;
}

u16 CharStrmReader::ReadNextCharCP1252() {
    const u16 character = GetChar<u8>(0);
    Skip<u8>(1);
    return character;
}

u16 CharStrmReader::ReadNextCharSJIS() {
    u16 character;
    if (IsSjisLeadByte(GetChar<u8>(0))) {
        character = (GetChar<u8>(0) << 8) | GetChar<u8>(1);
        Skip<u8>(2);
    } else {
        character = GetChar<u8>(0);
        Skip<u8>(1);
    }
    return character;
}

} // namespace ut
} // namespace nw4hbm
