#include "nw4r/ef.h"

namespace nw4r {
namespace ef {

// Parameters: X size, size of the hole (percentage), first angle, last angle, Z size
void EmitterFormDisc::Emission(Emitter* emitter, ParticleManager* manager, int count, u32 flags,
                               float* parameters, u16 life, float lifeRandom, const math::MTX34* space) {
    if (count < 1) {
        return;
    }

    float sizeX, sizeZ;
    sizeX = FAbs(parameters[0]) > EF_EPSILON ? parameters[0] : EF_EPSILON;
    if (flags & EmitterDesc::EMIT_SAME_SIZE) {
        sizeZ = sizeX;
    } else {
        sizeZ = FAbs(parameters[4]) > EF_EPSILON ? parameters[4] : EF_EPSILON;
    }

    float angle = 0.0f;
    float angleStep = 0.0f;
    float startAngle;
    if (flags & EmitterDesc::EMIT_FIXED_START) {
        startAngle = parameters[2];
    } else {
        startAngle = emitter->random.RandFloat() * EF_PI * 2;
    }

    if (flags & EmitterDesc::EMIT_REGULAR) {
        float range = math::FMod(parameters[3] - parameters[2], EF_PI * 2);
        if (range < EF_TURN_MIN || range > EF_TURN_MAX || emitter->parameter.emitDivision == 1) {
            angleStep = (parameters[3] - parameters[2]) / emitter->parameter.emitDivision;
        } else {
            angleStep = (parameters[3] - parameters[2]) / (emitter->parameter.emitDivision - 1);
        }
    }

    for (int i = 0; i < count; i++) {
        math::VEC3 position;
        math::VEC3 velocity;

        float distance = emitter->random.RandFloat();
        float inner = parameters[1] / 100.0f;
        if (flags & EmitterDesc::EMIT_UNIFORM) {
            distance = math::FSqrt(distance + inner * inner * (1.0f - distance));
        } else {
            distance = distance + inner * (1.0f - distance);
        }
        if (!(flags & EmitterDesc::EMIT_REGULAR)) {
            angle = (parameters[3] - parameters[2]) * emitter->random.RandFloat();
        }

        float sin, cos;
        PSSinCosRad(&sin, &cos, startAngle + angle);
        math::VEC3 fromYAxis(sin, 0.0f, -cos);
        position.x = fromYAxis.x * distance * sizeX;
        position.y = 0.0f;
        position.z = fromYAxis.z * distance * sizeZ;
        math::VEC3 fromOrigin = fromYAxis;

        math::VEC3 normal;
        if (emitter->parameter.normalDiffusion == 0.0f) {
            normal.x = 0.0f;
            normal.y = 1.0f;
            normal.z = 0.0f;
        } else {
            float tilt = distance * emitter->parameter.normalDiffusion;
            _PSSinCosRad(&normal.x, tilt);
            normal.z = -cos * normal.x;
            normal.x = normal.x * sin;
        }

        CalcVelocity(&velocity, emitter, position, normal, fromOrigin, fromYAxis);
        manager->CreateParticle(CalcLife(life, lifeRandom, emitter), position, velocity, space,
                                1.0f + emitter->parameter.momentumRandom * (1.0f / 100.0f) * emitter->random.RandFloat(),
                                &emitter->inherit, emitter->referenceParticle, emitter->remainingCalcs);

        if (flags & EmitterDesc::EMIT_REGULAR) {
            angle += angleStep;
        }
    }
}

} // namespace ef
} // namespace nw4r
