#ifndef GAME_UI_INOTICEDISPLAY_H
#define GAME_UI_INOTICEDISPLAY_H

#include <memory>

#include "game/core/ICalcDraw.h"

class PiiSpeciesData;

// The big notices, like the one that says who won
class INoticeDisplay : public ICalcDraw {
public:
    virtual ~INoticeDisplay() {}
    virtual bool IsShown() const = 0;
    virtual void Show(int kind) = 0;
    virtual void Close() = 0;
    virtual void AddEnemy(const PiiSpeciesData* speciesData, int count) = 0;
    virtual void SetMoney(int money) = 0;
    virtual void SetTime(float seconds) = 0;
    virtual int GetKind() const = 0;
};

std::tr1::shared_ptr<INoticeDisplay> CreateNoticeDisplay(int background);

#endif
