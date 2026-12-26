#ifndef GAME_GRAPHICS_IPOSTEFFECT_H
#define GAME_GRAPHICS_IPOSTEFFECT_H

#include <memory>

#include "game/core/ICalcDraw.h"

// Changes the whole picture
class IPostEffect : public ICalcDraw {
public:
    virtual ~IPostEffect() {}
    virtual void Show(int effect) = 0;
    virtual void Hide() = 0;

    static std::tr1::shared_ptr<IPostEffect> Create(bool background, bool isWide);
};

#endif
