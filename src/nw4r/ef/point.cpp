#include "nw4r/ef.h"

namespace nw4r {
namespace ef {

void EmitterFormPoint::Emission(Emitter* emitter, ParticleManager* manager, int count, u32 flags,
                                float* parameters, u16 life, float lifeRandom, const math::MTX34* space) {
    if (count < 1) {
        return;
    }

    for (int i = 0; i < count; i++) {
        math::VEC3 position(0.0f, 0.0f, 0.0f);

        // Any direction
        math::VEC3 normal;
        float random = emitter->random.RandFloat() * 2.0f - 1.0f;
        if (random >= 0.0f) {
            normal.x = (0.66f + 0.34f * random) * random;
        } else {
            normal.x = (0.66f - 0.34f * random) * random;
        }
        float radius = math::FSqrt(1.0f - normal.x * normal.x);
        random = emitter->random.RandFloat() * EF_PI * 2;
        PSSinCosRad(&normal.z, &normal.y, random);
        normal.y *= radius;
        normal.z *= radius;

        math::VEC3 fromYAxis(normal.x, 0.0f, normal.z);
        Normalize(&fromYAxis, &fromYAxis);

        math::VEC3 velocity;
        CalcVelocity(&velocity, emitter, position, normal, normal, fromYAxis);
        manager->CreateParticle(CalcLife(life, lifeRandom, emitter), position, velocity, space,
                                1.0f + emitter->parameter.momentumRandom * (1.0f / 100.0f) * emitter->random.RandFloat(),
                                &emitter->inherit, emitter->referenceParticle, emitter->remainingCalcs);
    }
}

} // namespace ef
} // namespace nw4r
