#ifndef GAME_UI_ITUTORIALMSG_H
#define GAME_UI_ITUTORIALMSG_H

#include <memory>
#include <wchar.h>

#include "game/core/ICalcDraw.h"

// The message that explains the game while it continues
class ITutorialMsg : public ICalcDraw {
public:
    virtual ~ITutorialMsg() {}
    virtual void Clear() = 0;
    virtual void Show(const wchar_t* text) = 0;
    virtual void Close() = 0;

    static std::tr1::shared_ptr<ITutorialMsg> Create(bool background);
};

#endif
