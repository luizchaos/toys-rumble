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

extern const EffectInfo gEffectInfos[EFFECT_COUNT];

#endif
