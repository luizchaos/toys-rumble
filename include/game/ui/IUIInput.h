#ifndef GAME_UI_IUIINPUT_H
#define GAME_UI_IUIINPUT_H

#include "types.h"

// The buttons of the game. Each type of controller has its own buttons for them.
enum Button {
    BUTTON_UP = 1 << 0,
    BUTTON_RIGHT = 1 << 1,
    BUTTON_DOWN = 1 << 2,
    BUTTON_LEFT = 1 << 3,
    BUTTON_1 = 1 << 4,
    BUTTON_2 = 1 << 5,
    BUTTON_A = 1 << 7,
    BUTTON_PLUS = 1 << 8,
    BUTTON_HOME = 1 << 10,
    BUTTON_MINUS = 1 << 11,

    BUTTON_DIRECTIONS = BUTTON_UP | BUTTON_RIGHT | BUTTON_DOWN | BUTTON_LEFT,
};

// What a menu needs to know about a controller
class IUIInput {
public:
    virtual bool IsConnected() const = 0;
    virtual float GetStickLength() const = 0; // From 0 to 1
    virtual float GetStickAngle() const = 0;  // In degrees, counterclockwise from the right
    virtual u32 GetHeld() const = 0;
    virtual u32 GetPressed() const = 0;
    virtual u32 GetReleased() const = 0;
    virtual u32 GetRepeated() const = 0;
};

#endif
