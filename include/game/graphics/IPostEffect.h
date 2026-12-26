#ifndef GAME_GRAPHICS_IPOSTEFFECT_H
#define GAME_GRAPHICS_IPOSTEFFECT_H

#include <memory>

#include "game/core/ICalcDraw.h"

// Changes the whole picture
class IPostEffect : public ICalcDraw {
public:
    enum Effect {
        EFFECT_CONTRAST_BEGIN,
        EFFECT_CONTRAST_LOOP,
        EFFECT_CONTRAST_END,
        EFFECT_GATE_OPENS,
        EFFECT_GATE_CLOSES,
        EFFECT_SHAKE_HORIZONTAL,
        EFFECT_SHAKE_VERTICAL,
        EFFECT_ZOOM,
        EFFECT_NONE,
    };

    virtual ~IPostEffect() {}
    virtual void Show(int effect) = 0;
    virtual void Hide() = 0;

    static std::tr1::shared_ptr<IPostEffect> Create(bool unk, bool background);
};

#endif
