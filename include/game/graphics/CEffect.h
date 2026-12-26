#ifndef GAME_GRAPHICS_CEFFECT_H
#define GAME_GRAPHICS_CEFFECT_H

#include <memory>

#include "game/core/ICalcDraw.h"
#include "types.h"

class BWorld;
struct EffectInfo;

// Incomplete. Particles in a world.
class CEffect : public ICalc, public std::tr1::enable_shared_from_this<CEffect> {
public:
    // How the parameters change the effect
    enum Shape {
        SHAPE_NORMAL,
        SHAPE_LINE,
        SHAPE_CIRCLE,
        SHAPE_LONG_FAN,
        SHAPE_SHOT,
        SHAPE_FAN,
        SHAPE_SCALED,
    };

    struct Param {
        const EffectInfo* info;
        bool isCustom; // False for the size in the file
        union {
            struct {
                u16 emitFrames;
                u16 lifeFrames;
                float size; // Or the speed of the particles
                float spread;
            } emitter;
            float scale;
        };
    };

    virtual ~CEffect();
    virtual void Calc();
    virtual void CalcMtx();

    // Without new particles. The old ones also go away when `now` is true.
    void Finish(BOOL now);
    u32 GetID() const { return id_; }

private:
    u32 flags_;
    BWorld* world_;
    u32 id_;
};

#endif
