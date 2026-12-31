#ifndef GAME_GRAPHICS_EFFECTINFO_H
#define GAME_GRAPHICS_EFFECTINFO_H

#include "types.h"

const int EFFECT_COUNT = 696;

// How to show one of the effects of the game
struct EffectInfo {
    int id;
    const char* name;
    const char* nodeName;       // The part of the model that has the effect
    const char* targetNodeName; // The part of the other model that the effect goes to
    int shape;                  // CEffect::Shape
    bool usesCapture;           // It distorts what is behind it
};

// An effect, and what changes in it
struct EffectParam {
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

extern const EffectInfo gEffectInfos[EFFECT_COUNT];

#endif
