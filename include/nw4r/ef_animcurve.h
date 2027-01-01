#ifndef NW4R_EF_ANIMCURVE_H
#define NW4R_EF_ANIMCURVE_H

#include "nw4r/ef_effect.h"

// The curves that change the values of the emitters and of the particles

namespace nw4r {
namespace ef {

float AnimCurveCalcTime(u8* curve, u32 tick, u32 life);
u16 AnimCurveCalcFrameStep(u8* curve, u32 tick, u32 life);

void AnimCurveExecuteU8(u8* curve, u8* target, u32 tick, u16 seed, u32 life);
void AnimCurveExecuteF32(u8* curve, float* target, u32 tick, u16 seed, u32 life);
void AnimCurveExecuteRotate(u8* curve, float* target, u32 tick, u16 seed, u32 life);
void AnimCurveExecuteTexture(u8* curve, Particle* particle, u32 tick, u16 seed, u32 life);
void AnimCurveExecuteChild(u8* curve, Particle* particle, u32 tick, u16 seed, u32 life);
void AnimCurveExecuteBakedU8(u8* curve, u8* target, u32 tick, u32 life);
void AnimCurveExecuteBakedF32(u8* curve, float* target, u32 tick, u32 life);

} // namespace ef
} // namespace nw4r

#endif
