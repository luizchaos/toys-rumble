#include "nw4r/ef.h"

namespace nw4r {
namespace ef {

// Parameters: X size, size of the hole (percentage), first angle, last angle, height, Z size
void EmitterFormTorus::Emission(Emitter* emitter, ParticleManager* manager, int count, u32 flags,
                                float* parameters, u16 life, float lifeRandom, const math::MTX34* space) {
    if (count < 1) {
        return;
    }

    float sizeX, sizeY, sizeZ;
    sizeX = FAbs(parameters[0]) > EF_EPSILON ? parameters[0] : EF_EPSILON;
    sizeY = FAbs(parameters[4]) > EF_EPSILON ? parameters[4] : EF_EPSILON;
    if (flags & EmitterDesc::EMIT_SAME_SIZE) {
        sizeZ = sizeX;
    } else {
        sizeZ = FAbs(parameters[5]) > EF_EPSILON ? parameters[5] : EF_EPSILON;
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

    int total;
    if (flags & EmitterDesc::EMIT_REGULAR) {
        total = count * count;
    } else {
        total = count;
    }

    float ringAngle = 0.0f;
    for (int i = 0; i < total; i++) {
        math::VEC3 position;
        math::VEC3 velocity;

        float ring = (100.0f - parameters[1]) / (100.0f + parameters[1]);
        if (!(flags & EmitterDesc::EMIT_REGULAR)) {
            angle = (parameters[3] - parameters[2]) * emitter->random.RandFloat();
            ringAngle = emitter->random.RandFloat() * EF_PI * 2;
        }

        float sin, cos;
        PSSinCosRad(&sin, &cos, startAngle + angle);
        float ringSin, ringCos;
        PSSinCosRad(&ringSin, &ringCos, ringAngle);

        position.x = (ring * ringCos * sin + sin) * sizeX / (1.0f + ring);
        position.y = sizeY * ringSin;
        position.z = (-ring * ringCos * cos - cos) * sizeZ / (1.0f + ring);

        math::VEC3 fromOrigin = position;
        Normalize(&fromOrigin, &fromOrigin);
        math::VEC3 fromYAxis(position.x, 0.0f, position.z);
        Normalize(&fromYAxis, &fromYAxis);

        math::VEC3 normal;
        if (ring == 0.0f) {
            normal.x = sizeX * ringCos * sin;
            normal.y = sizeY * ringSin;
            normal.z = -sizeZ * ringCos * cos;
        } else {
            normal.x = (ring * ringCos * sin) * sizeX / (1.0f + ring);
            normal.y = sizeY * ringSin;
            normal.z = (-ring * ringCos * cos) * sizeZ / (1.0f + ring);
        }
        Normalize(&normal, &normal);

        CalcVelocity(&velocity, emitter, position, normal, fromOrigin, fromYAxis);
        manager->CreateParticle(CalcLife(life, lifeRandom, emitter), position, velocity, space,
                                1.0f + emitter->parameter.momentumRandom * (1.0f / 100.0f) * emitter->random.RandFloat(),
                                &emitter->inherit, emitter->referenceParticle, emitter->remainingCalcs);

        if (flags & EmitterDesc::EMIT_REGULAR) {
            if ((i + 1) % count == 0) {
                angle += angleStep;
                ringAngle = 0.0f;
            } else {
                ringAngle += EF_PI * 2 / count;
            }
        }
    }
}

} // namespace ef
} // namespace nw4r
