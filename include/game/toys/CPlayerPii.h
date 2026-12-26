#ifndef GAME_TOYS_CPLAYERPII_H
#define GAME_TOYS_CPLAYERPII_H

#include "game/toys/CPii.h"

class CPlayer;

// Incomplete. The toy that a player moves.
class CPlayerPii : public CPii {
public:
    enum { TYPE = TYPE_PLAYER_TOY };

    virtual ~CPlayerPii();

    CPlayer* GetPlayer() { return player_; }

private:
    CPlayer* player_;
};

#endif
