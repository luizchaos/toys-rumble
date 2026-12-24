#ifndef GAME_TEXT_CARCHIVEFONTWITHBUF_H
#define GAME_TEXT_CARCHIVEFONTWITHBUF_H

#include "nw4r/ut.h"
#include <memory>

// A compressed font file of the game, with the buffer for its glyphs
class CArchiveFontWithBuf : public nw4r::ut::ArchiveFont {
public:
    CArchiveFontWithBuf();
    virtual ~CArchiveFontWithBuf();

    bool Load(const char* path, bool background);

private:
    std::tr1::shared_ptr<u8> buffer_;
};

#endif
