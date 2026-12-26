#ifndef GAME_WORLD_IGAMEENDING_H
#define GAME_WORLD_IGAMEENDING_H

#include <memory>

#include "game/world/IGameMap.h"

// The map of the end of the game
class IGameEnding : public IGameMap {
public:
    virtual ~IGameEnding() {}
    virtual void ShowCongratulations() = 0;
    virtual void HideCongratulations() = 0;
    virtual void SetStaffText(const wchar_t* text) = 0;
    virtual void ShowStaff() = 0;
    virtual void HideStaff() = 0;
    virtual bool IsStaffOver() = 0;
    virtual void ShowNextButton() = 0;
    virtual void HideNextButton() = 0;
    virtual bool IsNextButtonShown() = 0;

    static std::tr1::shared_ptr<IGameEnding> Create(const MapDesc& mapDesc, bool background);
};

#endif
