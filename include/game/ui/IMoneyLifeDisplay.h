#ifndef GAME_UI_IMONEYLIFEDISPLAY_H
#define GAME_UI_IMONEYLIFEDISPLAY_H

#include "game/core/ICalcDraw.h"
#include <memory>

struct MapDesc;

// Shows the money and the lives of the players
class IMoneyLifeDisplay : public ICalcDraw {
public:
    virtual ~IMoneyLifeDisplay() {}

    virtual void SetForced(bool isForced) = 0; // Also visible in the pause
    virtual void Show() = 0;
    virtual void Hide() = 0;

    static std::tr1::shared_ptr<IMoneyLifeDisplay> Create(MapDesc* mapDesc, bool background);
};

#endif
