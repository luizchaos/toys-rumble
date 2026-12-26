#ifndef GAME_UI_IBATTLEROYALDISPLAY_H
#define GAME_UI_IBATTLEROYALDISPLAY_H

#include "game/core/ICalcDraw.h"
#include <memory>

// Shows the time that is left and the number of enemies of a battle royal
class IBattleRoyalDisplay : public ICalcDraw {
public:
    virtual ~IBattleRoyalDisplay() {}

    virtual void Show() = 0;
    virtual void Hide() = 0;
    virtual void OnTimeAdded() = 0; // Draws attention to the time
    virtual void SetEnemyCount(int count) = 0;
    virtual void RemoveEnemy() = 0;
    virtual int GetEnemyCount() = 0;

    static std::tr1::shared_ptr<IBattleRoyalDisplay> Create(bool background);
};

#endif
