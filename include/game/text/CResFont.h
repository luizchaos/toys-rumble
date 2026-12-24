#ifndef GAME_TEXT_CRESFONT_H
#define GAME_TEXT_CRESFONT_H

#include "game/io/CFileData.h"
#include "nw4r/ut.h"
#include <memory>

// A font file of the game
class CResFont : public nw4r::ut::ResFont {
public:
    CResFont();
    virtual ~CResFont();

    bool Load(const char* path, bool background);

private:
    std::tr1::shared_ptr<CFileData> file_;
};

#endif
