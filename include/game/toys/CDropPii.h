#ifndef GAME_TOYS_CDROPPII_H
#define GAME_TOYS_CDROPPII_H

#include "game/toys/CPii.h"

// A toy that an enemy left, for the players to take
class CDropPii : public CPii {
public:
    enum { TYPE = TYPE_DROPPED_TOY };

    CDropPii(std::tr1::shared_ptr<CPiiPersonalData> data, u32 type);
    virtual ~CDropPii();
    virtual void Load(bool background);
};

#endif
