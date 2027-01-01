#include "nw4r/ef.h"

namespace nw4r {
namespace ef {

// Parameters: X size, size of the hole (percentage), first angle, last angle, Y size, Z size
void EmitterFormSphere::Emission(Emitter* emitter, ParticleManager* manager, int count, u32 flags,
                                 float* parameters, u16 life, float lifeRandom, const math::MTX34* space) {
    if (count < 1) {
        return;
    }

    float inner = parameters[1] / 100.0f;

    float sizeX, sizeY, sizeZ;
    sizeX = FAbs(parameters[0]) > EF_EPSILON ? parameters[0] : EF_EPSILON;
    if (flags & EmitterDesc::EMIT_SAME_SIZE) {
        sizeY = sizeX;
        sizeZ = sizeX;
    } else {
        sizeY = FAbs(parameters[4]) > EF_EPSILON ? parameters[4] : EF_EPSILON;
        sizeZ = FAbs(parameters[5]) > EF_EPSILON ? parameters[5] : EF_EPSILON;
    }

    float startAngle = parameters[2];
    if (!(flags & EmitterDesc::EMIT_FIXED_START)) {
        startAngle += emitter->random.RandFloat() * EF_PI * 2;
    }

    if (flags & EmitterDesc::EMIT_REGULAR) {
        // Rings from one pole to the other. The ones near the equator have more particles.
        int ringCount = count * 2 + 1;
        int ring = 0;
        int ringSize = 1;
        int ringIndex = 0;
        float range = parameters[3] - parameters[2];

        bool isFullTurn = false;
        float turn = math::FMod(parameters[3] - parameters[2], EF_PI * 2);
        if (turn < EF_TURN_MIN || turn > EF_TURN_MAX) {
            isFullTurn = true;
        }

        for (int i = 0; i < count * (count * 4) + 2; i++) {
            float latitude = static_cast<float>(ring) / static_cast<float>(ringCount - 1) * EF_PI + (EF_PI / 2);

            float angle;
            if (ringSize == 1) {
                angle = startAngle;
            } else if (isFullTurn) {
                angle = startAngle + static_cast<float>(ringIndex) / static_cast<float>(ringSize) * range;
            } else {
                angle = startAngle + static_cast<float>(ringIndex) / static_cast<float>(ringSize - 1) * range;
            }

            ringIndex++;
            if (ringIndex == ringSize) {
                ringIndex = 0;
                ring++;
                if (ring * 2 < ringCount) {
                    ringSize = ringSize != 1 ? ringSize + 4 : ringSize + 3;
                } else {
                    ringSize = ringSize != 4 ? ringSize - 4 : 1;
                }
            }

            float radius = emitter->random.RandFloat();
            if (flags & EmitterDesc::EMIT_UNIFORM) {
                radius = 1.0f - radius * radius * radius;
            }
            radius = radius * (1.0f - inner) + inner;

            math::VEC3 position;
            math::VEC3 velocity;
            math::VEC3 normal;
            math::VEC3 fromYAxis;
            fromYAxis.y = 0.0f;
            PSSinCosRad(&fromYAxis.x, &fromYAxis.z, angle);
            fromYAxis.x *= -1.0f;
            _PSSinCosRad(&position.y, latitude);
            position.x = sizeX * radius * position.z * fromYAxis.x;
            position.y = -sizeY * radius * position.y;
            position.z = sizeZ * radius * fromYAxis.z * position.z;
            Normalize(&normal, &position);

            if (cosf(latitude) < 0.0f) {
                fromYAxis.x = -fromYAxis.x;
                fromYAxis.z = -fromYAxis.z;
            }

            CalcVelocity(&velocity, emitter, position, normal, normal, fromYAxis);
            manager->CreateParticle(CalcLife(life, lifeRandom, emitter), position, velocity, space,
                                    1.0f + emitter->parameter.momentumRandom * (1.0f / 100.0f) * emitter->random.RandFloat(),
                                    &emitter->inherit, emitter->referenceParticle, emitter->remainingCalcs);
        }
    } else {
        float angle = 0.0f;
        float angleStep = 0.0f;

        for (int i = 0; i < count; i++) {
            math::VEC3 position;
            math::VEC3 velocity;

            float distance = emitter->random.RandFloat();
            float inner = parameters[1] / 100.0f;
            if (flags & EmitterDesc::EMIT_UNIFORM) {
                distance = 1.0f - distance * distance * distance;
                distance = distance + (inner * (1.0f - distance));
            } else {
                distance += inner * (1.0f - distance);
            }

            angle = (parameters[3] - parameters[2]) * emitter->random.RandFloat() + startAngle;
            float latitude = emitter->random.RandFloat() * EF_PI + (EF_PI / 2);

            float latitudeSin, latitudeCos;
            PSSinCosRad(&latitudeSin, &latitudeCos, latitude);
            float sin, cos;
            PSSinCosRad(&sin, &cos, angle);

            position.x = sizeX * distance * -latitudeCos * sin;
            position.y = sizeY * distance * -latitudeSin;
            position.z = sizeZ * distance * latitudeCos * cos;

            math::VEC3 normal;
            Normalize(&normal, &position);
            math::VEC3 fromYAxis = position;
            fromYAxis.y = 0.0f;
            Normalize(&fromYAxis, &fromYAxis);

            CalcVelocity(&velocity, emitter, position, normal, normal, fromYAxis);
            manager->CreateParticle(CalcLife(life, lifeRandom, emitter), position, velocity, space,
                                    1.0f + emitter->parameter.momentumRandom * (1.0f / 100.0f) * emitter->random.RandFloat(),
                                    &emitter->inherit, emitter->referenceParticle, emitter->remainingCalcs);
        }
    }
}

} // namespace ef
} // namespace nw4r
