#ifndef GAME_TOYS_CENEMYPII_H
#define GAME_TOYS_CENEMYPII_H

#include "game/toys/CPii.h"

// A toy that fights against the players
class CEnemyPii : public CPii {
public:
    enum { TYPE = TYPE_ENEMY_TOY };

    CEnemyPii(std::tr1::shared_ptr<CPiiPersonalData> data, u32 type);
    virtual ~CEnemyPii();
    virtual void Load(bool background);

    bool LoadScript(int mode, const std::tr1::shared_ptr<CPpuEnv>& environment);
    bool LoadScript(const std::tr1::shared_ptr<CPpuEnv>& environment) { return LoadScript(0, environment); }
};

#endif
