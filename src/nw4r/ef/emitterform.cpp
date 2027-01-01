#include "nw4r/ef.h"

namespace nw4r {
namespace ef {

void EmitterForm::CalcVelocity(math::VEC3* velocity, Emitter* emitter, const math::VEC3& position,
                               const math::VEC3& normal, const math::VEC3& fromOrigin,
                               const math::VEC3& fromYAxis) const {
    math::VEC3 part;
    float factor;

    if (emitter->parameter.speedFromOrigin != 0.0f) {
        math::VEC3Scale(velocity, &fromOrigin, emitter->parameter.speedFromOrigin);
    } else {
        velocity->x = 0.0f;
        velocity->y = 0.0f;
        velocity->z = 0.0f;
    }

    if (emitter->parameter.speedFromYAxis != 0.0f) {
        math::VEC3Scale(&part, &fromYAxis, emitter->parameter.speedFromYAxis);
        math::VEC3Add(velocity, velocity, &part);
    }

    if (emitter->parameter.speedRandom != 0.0f) {
        float x = emitter->random.RandFloat() * EF_PI * 2;
        float y = emitter->random.RandFloat() * EF_PI * 2;
        float z = emitter->random.RandFloat() * EF_PI * 2;

        float sinX, cosX;
        PSSinCosRad(&sinX, &cosX, x);
        float sinY, cosY;
        PSSinCosRad(&sinY, &cosY, y);
        float sinZ, cosZ;
        PSSinCosRad(&sinZ, &cosZ, z);

        velocity->x += (cosX * sinY * cosZ + sinX * sinZ) * emitter->parameter.speedRandom;
        velocity->y += (cosX * sinY * sinZ - sinX * cosZ) * emitter->parameter.speedRandom;
        velocity->z += emitter->parameter.speedRandom * cosX * cosY;
    }

    if (emitter->parameter.speedNormal != 0.0f) {
        velocity->x += normal.x * emitter->parameter.speedNormal;
        velocity->y += normal.y * emitter->parameter.speedNormal;
        velocity->z += normal.z * emitter->parameter.speedNormal;
    }

    if (emitter->parameter.speedDirection != 0.0f) {
        if (emitter->parameter.directionDiffusion == 0.0f) {
            math::MTX34 rotation;
            PSMTX34RotXYZRad(&rotation, emitter->parameter.direction.x, emitter->parameter.direction.y,
                             emitter->parameter.direction.z);
            math::VEC3 direction(0.0f, 1.0f, 0.0f);
            math::VEC3Transform(&direction, &rotation, &direction);
            velocity->x += emitter->parameter.speedDirection * direction.x;
            velocity->y += emitter->parameter.speedDirection * direction.y;
            velocity->z += emitter->parameter.speedDirection * direction.z;
        } else {
            math::MTX34 rotation;
            PSMTX34RotXYZRad(&rotation, emitter->random.RandFloat() * emitter->parameter.directionDiffusion,
                             emitter->random.RandFloat() * EF_PI * 2, 0.0f);
            math::MTX34 directionRotation;
            PSMTX34RotXYZRad(&directionRotation, emitter->parameter.direction.x, emitter->parameter.direction.y,
                             emitter->parameter.direction.z);
            math::MTX34Mult(&rotation, &directionRotation, &rotation);
            velocity->x += rotation.m[0][1] * emitter->parameter.speedDirection;
            velocity->y += rotation.m[1][1] * emitter->parameter.speedDirection;
            velocity->z += rotation.m[2][1] * emitter->parameter.speedDirection;
        }
    }

    if (emitter->parameter.velocityRandom != 0) {
        factor =
            1.0f - emitter->parameter.velocityRandom * (1.0f / 100.0f) * (emitter->random.RandFloat() * 2.0f - 1.0f);
        velocity->x *= factor;
        velocity->y *= factor;
        velocity->z *= factor;
    }
}

u16 EmitterForm::CalcLife(u16 life, float random, Emitter* emitter) {
    u16 result = life;
    if (random != 0.0f) {
        float less = life * emitter->random.RandFloat() * random;
        if (static_cast<float>(result) - less < 1.0f) {
            result = 1;
        } else if (static_cast<float>(result) - less > 65535.0f) {
            result = 65535;
        } else {
            result -= static_cast<u16>(less);
        }
    }
    return result;
}

} // namespace ef
} // namespace nw4r
