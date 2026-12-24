#ifndef GAME_TEXT_CROMFONT_H
#define GAME_TEXT_CROMFONT_H

#include "game/text/CAnyEncFont.h"
#include "nw4r/ut.h"
#include <memory>

// The font inside the console, for UTF-16 text
class CRomFont : public CAnyEncFont<nw4r::ut::RomFont> {
public:
    CRomFont();
    virtual ~CRomFont();

private:
    std::tr1::shared_ptr<u8> buffer_;
};

#endif
