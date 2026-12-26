#ifndef GAME_SESSION_CPLAYER_H
#define GAME_SESSION_CPLAYER_H

#include "game/toys/CPiiBox.h"

// Incomplete
class CPlayer {
public:
    CPiiBox& GetBox() { return box_; }

private:
    u8 unk0[0x14];
    CPiiBox box_;
};

#endif
