#include "nw4r/ef.h"

namespace nw4r {
namespace ef {

// Parameters: X size, size of the hole (percentage), first angle, last angle, height, Z size
void EmitterFormCylinder::EmissionSub(Emitter* emitter, ParticleManager* manager, int count, u32 flags,
                                      float* parameters, u16 life, float lifeRandom, const math::MTX34* space,
                                      float sizeX, float sizeY, float sizeZ, float angle, float angleStep,
                                      float startAngle, float height) {
    for (int i = 0; i < count; i++) {
        math::VEC3 position;
        math::VEC3 velocity;

        float distance = emitter->random.RandFloat();
        float inner = parameters[1] / 100.0f;
        if (flags & EmitterDesc::EMIT_UNIFORM) {
            distance = math::FSqrt(distance + (inner * inner * (1.0f - distance)));
        } else {
            distance += inner * (1.0f - distance);
        }
        if (!(flags & EmitterDesc::EMIT_REGULAR)) {
            angle = (parameters[3] - parameters[2]) * emitter->random.RandFloat();
        }

        float sin, cos;
        PSSinCosRad(&sin, &cos, startAngle + angle);
        math::VEC3 fromYAxis(sin, 0.0f, -cos);
        position.x = fromYAxis.x * distance * sizeX;
        if (flags & EmitterDesc::EMIT_REGULAR) {
            position.y = height;
        } else {
            position.y = (emitter->random.RandFloat() * 2.0f - 1.0f) * sizeY;
        }
        position.z = fromYAxis.z * distance * sizeZ;

        math::VEC3 normal(position.x, 0.0f, position.z);
        Normalize(&normal, &normal);
        math::VEC3 fromOrigin = position;
        Normalize(&fromOrigin, &fromOrigin);

        CalcVelocity(&velocity, emitter, position, normal, fromOrigin, fromYAxis);
        manager->CreateParticle(CalcLife(life, lifeRandom, emitter), position, velocity, space,
                                1.0f + emitter->parameter.momentumRandom * (1.0f / 100.0f) * emitter->random.RandFloat(),
                                &emitter->inherit, emitter->referenceParticle, emitter->remainingCalcs);

        if (flags & EmitterDesc::EMIT_REGULAR) {
            angle += angleStep;
        }
    }
}

void EmitterFormCylinder::Emission(Emitter* emitter, ParticleManager* manager, int count, u32 flags,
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

        for (int i = 0; i < count; i++) {
            float height;
            if (count <= 1) {
                height = 0.0f;
            } else {
                height = (static_cast<float>(i) / static_cast<float>(count - 1) - 0.5f) * sizeY * 2.0f;
            }
            EmissionSub(emitter, manager, count, flags, parameters, life, lifeRandom, space, sizeX, sizeY, sizeZ, angle,
                        angleStep, startAngle, height);
        }
    } else {
        EmissionSub(emitter, manager, count, flags, parameters, life, lifeRandom, space, sizeX, sizeY, sizeZ, angle,
                    angleStep, startAngle, 0.0f);
    }
}

} // namespace ef
} // namespace nw4r
