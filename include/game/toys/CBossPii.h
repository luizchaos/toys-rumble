#ifndef GAME_TOYS_CBOSSPII_H
#define GAME_TOYS_CBOSSPII_H

#include "game/toys/CEnemyPii.h"

// The strongest enemy of a stage
class CBossPii : public CEnemyPii {
public:
    enum { TYPE = TYPE_BOSS_TOY };

    CBossPii(std::tr1::shared_ptr<CPiiPersonalData> data, u32 type);
    virtual ~CBossPii();
    virtual void Load(bool background);
};

#endif
