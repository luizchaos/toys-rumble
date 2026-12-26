#ifndef GAME_UI_INUMERICINPUT_H
#define GAME_UI_INUMERICINPUT_H

#include <memory>
#include <string>

#include "game/core/ICalcDraw.h"

// Where the player writes a password
class INumericInput : public ICalcDraw {
public:
    virtual ~INumericInput() {}
    virtual void Open(int player) = 0;
    virtual bool IsClosed() const = 0;
    virtual std::wstring GetText() const = 0;
    virtual bool IsConfirmed() const = 0;

    static std::tr1::shared_ptr<INumericInput> Create(bool background);
};

#endif
