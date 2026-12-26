#ifndef GAME_UI_IENEMYINFO_H
#define GAME_UI_IENEMYINFO_H

#include <memory>

#include "game/core/ICalcDraw.h"

class CPiiPersonalData;

// The name and the health of an enemy
class IEnemyInfo : public ICalcDraw {
public:
    virtual ~IEnemyInfo() {}
    virtual void Show(const std::tr1::shared_ptr<CPiiPersonalData>& enemy, bool isFlashing, int frames) = 0;
    virtual void Hide() = 0;
};

#endif
