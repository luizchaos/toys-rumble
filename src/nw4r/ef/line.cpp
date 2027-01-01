#include "nw4r/ef.h"

namespace nw4r {
namespace ef {

// Parameters: length, rotation
void EmitterFormLine::Emission(Emitter* emitter, ParticleManager* manager, int count, u32 flags,
                               float* parameters, u16 life, float lifeRandom, const math::MTX34* space) {
    if (count < 1) {
        return;
    }

    for (int i = 0; i < count; i++) {
        float distance;
        if (!(flags & EmitterDesc::EMIT_REGULAR)) {
            distance = emitter->random.RandFloat();
        } else if (count > 1) {
            distance = static_cast<float>(i) / static_cast<float>(count - 1);
        } else {
            distance = 0.0f;
        }
        if (flags & EmitterDesc::EMIT_CENTERED) {
            distance -= 0.5f;
        }
        distance *= parameters[0];

        float sinX, cosX;
        PSSinCosRad(&sinX, &cosX, parameters[1]);
        float sinY, cosY;
        PSSinCosRad(&sinY, &cosY, parameters[2]);
        float sinZ, cosZ;
        PSSinCosRad(&sinZ, &cosZ, parameters[3]);

        math::VEC3 position;
        position.x = (cosX * cosZ * sinY + sinX * sinZ) * distance;
        position.y = (-cosZ * sinX + cosX * sinY * sinZ) * distance;
        position.z = (cosX * cosY) * distance;

        math::VEC3 normal;
        normal.x = 0.0f;
        normal.y = 1.0f;
        normal.z = 0.0f;

        math::VEC3 fromYAxis(position.x, 0.0f, position.z);

        math::VEC3 velocity;
        CalcVelocity(&velocity, emitter, position, normal, position, fromYAxis);
        manager->CreateParticle(CalcLife(life, lifeRandom, emitter), position, velocity, space,
                                1.0f + emitter->parameter.momentumRandom * (1.0f / 100.0f) * emitter->random.RandFloat(),
                                &emitter->inherit, emitter->referenceParticle, emitter->remainingCalcs);
    }
}

} // namespace ef
} // namespace nw4r
