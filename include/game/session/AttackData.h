#ifndef GAME_SESSION_ATTACKDATA_H
#define GAME_SESSION_ATTACKDATA_H

#include "game/script/CValueTable.h"

// The attacks of the game, one in each row
typedef CValueTable AttackData;

struct AttackColumn {
    enum Type {
        COLUMN_EFFECT = 1,
        COLUMN_TYPE = 2,
        COLUMN_FRAMES = 3,
        COLUMN_KIND = 4,
        COLUMN_RANGE = 5,
        COLUMN_LENGTH = 6,
        COLUMN_SIZE = 7, // Or an angle in degrees
        COLUMN_SPEED = 8,
        COLUMN_STARS = 9,
        COLUMN_DESCRIPTION = 10, // The index of a text
    };
};

#endif
