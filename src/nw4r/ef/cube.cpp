#include "nw4r/ef.h"

namespace nw4r {
namespace ef {

// Parameters: X, Y and Z size, and size of the hole (percentage)

void EmitterFormCube::EmissionSub(math::VEC3& position, math::VEC3& normal, Emitter* emitter,
                                  ParticleManager* manager, u16 life, float lifeRandom, const math::MTX34* space) {
    Normalize(&normal, &normal);

    math::VEC3 fromOrigin = position;
    if (math::VEC3LenSq(&fromOrigin) <= EF_FLOAT_MIN) {
        fromOrigin.x = 2.0f * emitter->random.RandFloat() - 1.0f;
        fromOrigin.y = 2.0f * emitter->random.RandFloat() - 1.0f;
        fromOrigin.z = 2.0f * emitter->random.RandFloat() - 1.0f;
    }
    Normalize(&fromOrigin, &fromOrigin);

    math::VEC3 fromYAxis = position;
    fromYAxis.y = 0.0f;
    if (math::VEC3LenSq(&fromYAxis) <= EF_FLOAT_MIN) {
        fromYAxis.x = 2.0f * emitter->random.RandFloat() - 1.0f;
        fromYAxis.z = 2.0f * emitter->random.RandFloat() - 1.0f;
    }
    Normalize(&fromYAxis, &fromYAxis);

    math::VEC3 velocity;
    CalcVelocity(&velocity, emitter, position, normal, fromOrigin, fromYAxis);
    manager->CreateParticle(CalcLife(life, lifeRandom, emitter), position, velocity, space,
                            1.0f + emitter->parameter.momentumRandom * (1.0f / 100.0f) * emitter->random.RandFloat(),
                            &emitter->inherit, emitter->referenceParticle, emitter->remainingCalcs);
}

// Moves a particle from its side to the inside, until the hole
#define MOVE_INSIDE(coordinate)                                                                                        \
    if (thickness != 0.0f) {                                                                                           \
        float depth;                                                                                                   \
        if (flags & EmitterDesc::EMIT_UNIFORM) {                                                                       \
            depth = emitter->random.RandFloat();                                                                       \
            depth *= depth;                                                                                            \
            depth = 1.0f - depth * thickness * depthLimit;                                                             \
        } else {                                                                                                       \
            depth = 1.0f - (emitter->random.RandFloat() * thickness * depthLimit);                                     \
        }                                                                                                              \
        coordinate *= depth;                                                                                           \
    }

void EmitterFormCube::Emission(Emitter* emitter, ParticleManager* manager, int count, u32 flags,
                               float* parameters, u16 life, float lifeRandom, const math::MTX34* space) {
    if (count < 1) {
        return;
    }

    float sizeX, sizeY, sizeZ;
    sizeX = parameters[0];
    if (flags & EmitterDesc::EMIT_SAME_SIZE) {
        sizeY = sizeX;
        sizeZ = sizeX;
    } else {
        sizeY = parameters[1];
        sizeZ = parameters[2];
    }
    if (sizeX < 1e-5f) {
        sizeX = 1e-5f;
    }
    if (sizeY < 1e-5f) {
        sizeY = 1e-5f;
    }
    if (sizeZ < 1e-5f) {
        sizeZ = 1e-5f;
    }

    float inner;
    if (parameters[3] == 0.0f) {
        inner = 1e-5f;
    } else {
        inner = parameters[3] * (1.0f / 100.0f);
    }
    float thickness = 1.0f - inner;

    float diffusion = emitter->parameter.normalDiffusion;
    if (FAbs(diffusion - EF_PI) < EF_PI * EF_EPSILON) {
        diffusion -= EF_PI * EF_EPSILON;
    }

    if (flags & EmitterDesc::EMIT_REGULAR) {
        float step = 2.0f / (count + 1);

        // The bottom, in a spiral from the center
        int i;
        int x = (count / 2) + 1;
        int y = ((count - 1) / 2) + 1;
        int direction = 0;
        if (count % 2 == 0) {
            direction = 2;
        }
        int length = 1;
        int remaining = length;
        for (i = 0; i < count * count; i++) {
            if (i != 0) {
                switch (direction) {
                case 0:
                    y--;
                    break;
                case 1:
                    x++;
                    break;
                case 2:
                    y++;
                    break;
                case 3:
                    x--;
                    break;
                }

                if (--remaining <= 0) {
                    direction++;
                    if (direction == 4) {
                        direction = 0;
                    }
                    if (direction % 2 == 0) {
                        length++;
                    }
                    remaining = length;
                }
            }

            float unitX = x * step - 1.0f;
            float unitY = y * step - 1.0f;
            float positionX = unitX * sizeX;
            float positionY = unitY * sizeZ;
            float depthLimit = 1.0f - Max(FAbs(unitX), FAbs(unitY));
            float distance = Max(FAbs(unitX), FAbs(unitY));

            math::VEC3 position;
            math::VEC3 normal;
            position.x = positionX;
            position.y = -sizeY;
            position.z = positionY;
            MOVE_INSIDE(position.y);

            if (diffusion == 0.0f || (FAbs(position.x) < 1e-5f && FAbs(position.z) < 1e-5f)) {
                normal.x = 0.0f;
                normal.y = -1.0f;
                normal.z = 0.0f;
            } else {
                float tilt = distance * diffusion;
                float height = math::FInv(tanf(tilt));
                normal.x = position.x;
                normal.y = height * -math::FSqrt(position.x * position.x + position.z * position.z);
                normal.z = position.z;
            }
            EmissionSub(position, normal, emitter, manager, life, lifeRandom, space);
        }

        // The 4 sides, one row at a time
        for (y = 1; y <= count; y++) {
            float unitY = y * step - 1.0f;
            float positionY = unitY * sizeY;

            for (x = 1; x <= count; x++) {
                float unitX = x * step - 1.0f;
                float positionX = unitX * sizeX;
                float depthLimit = 1.0f - Max(FAbs(unitX), FAbs(unitY));
                float distance = Max(FAbs(unitX), FAbs(unitY));

                math::VEC3 position;
                math::VEC3 normal;
                position.x = positionX;
                position.y = positionY;
                position.z = -sizeZ;
                MOVE_INSIDE(position.z);

                if (diffusion == 0.0f || (FAbs(position.x) < 1e-5f && FAbs(position.y) < 1e-5f)) {
                    normal.x = 0.0f;
                    normal.y = 0.0f;
                    normal.z = -1.0f;
                } else {
                    float tilt = distance * diffusion;
                    float height = math::FInv(tanf(tilt));
                    normal.x = position.x;
                    normal.y = position.y;
                    normal.z = height * -math::FSqrt(position.x * position.x + position.y * position.y);
                }
                EmissionSub(position, normal, emitter, manager, life, lifeRandom, space);
            }

            for (x = 1; x <= count; x++) {
                float unitX = x * step - 1.0f;
                float positionX = unitX * sizeZ;
                float depthLimit = 1.0f - Max(FAbs(unitX), FAbs(unitY));
                float distance = Max(FAbs(unitX), FAbs(unitY));

                math::VEC3 position;
                math::VEC3 normal;
                position.x = sizeX;
                position.y = positionY;
                position.z = positionX;
                MOVE_INSIDE(position.x);

                if (diffusion == 0.0f || (FAbs(position.y) < 1e-5f && FAbs(position.z) < 1e-5f)) {
                    normal.x = 1.0f;
                    normal.y = 0.0f;
                    normal.z = 0.0f;
                } else {
                    float tilt = distance * diffusion;
                    float height = math::FInv(tanf(tilt));
                    normal.x = height * math::FSqrt(position.y * position.y + position.z * position.z);
                    normal.y = position.y;
                    normal.z = position.z;
                }
                EmissionSub(position, normal, emitter, manager, life, lifeRandom, space);
            }

            for (x = count; x >= 1; x--) {
                float unitX = x * step - 1.0f;
                float positionX = unitX * sizeX;
                float depthLimit = 1.0f - Max(FAbs(unitX), FAbs(unitY));
                float distance = Max(FAbs(unitX), FAbs(unitY));

                math::VEC3 position;
                math::VEC3 normal;
                position.x = positionX;
                position.y = positionY;
                position.z = sizeZ;
                MOVE_INSIDE(position.z);

                if (diffusion == 0.0f || (FAbs(position.x) < 1e-5f && FAbs(position.y) < 1e-5f)) {
                    normal.x = 0.0f;
                    normal.y = 0.0f;
                    normal.z = 1.0f;
                } else {
                    float tilt = distance * diffusion;
                    float height = math::FInv(tanf(tilt));
                    normal.x = position.x;
                    normal.y = position.y;
                    normal.z = height * math::FSqrt(position.x * position.x + position.y * position.y);
                }
                EmissionSub(position, normal, emitter, manager, life, lifeRandom, space);
            }

            for (x = count; x >= 1; x--) {
                float unitX = x * step - 1.0f;
                float positionX = unitX * sizeZ;
                float depthLimit = 1.0f - Max(FAbs(unitX), FAbs(unitY));
                float distance = Max(FAbs(unitX), FAbs(unitY));

                math::VEC3 position;
                math::VEC3 normal;
                position.x = -sizeX;
                position.y = positionY;
                position.z = positionX;
                MOVE_INSIDE(position.x);

                if (diffusion == 0.0f || (FAbs(position.y) < 1e-5f && FAbs(position.z) < 1e-5f)) {
                    normal.x = -1.0f;
                    normal.y = 0.0f;
                    normal.z = 0.0f;
                } else {
                    float tilt = distance * diffusion;
                    float height = math::FInv(tanf(tilt));
                    normal.x = height * -math::FSqrt(position.y * position.y + position.z * position.z);
                    normal.y = position.y;
                    normal.z = position.z;
                }
                EmissionSub(position, normal, emitter, manager, life, lifeRandom, space);
            }
        }

        // The top, in a spiral to the center
        {
            int i;
            int x = 1;
            int y = 1;
            int direction = 2;
            int length = count - 1;
            int remaining = length;
            for (i = 0; i < count * count; i++) {
                if (i != 0) {
                    switch (direction) {
                    case 0:
                        x--;
                        break;
                    case 1:
                        y++;
                        break;
                    case 2:
                        x++;
                        break;
                    case 3:
                        y--;
                        break;
                    }

                    if (--remaining <= 0) {
                        if (direction == 0) {
                            direction = 3;
                        } else {
                            direction--;
                        }
                        if (direction % 2 == 1 && (direction != 1 || length != count - 1)) {
                            length--;
                        }
                        remaining = length;
                    }
                }

                float unitX = x * step - 1.0f;
                float unitY = y * step - 1.0f;
                float positionX = unitX * sizeX;
                float positionY = unitY * sizeZ;
                float depthLimit = 1.0f - Max(FAbs(unitX), FAbs(unitY));
                float distance = Max(FAbs(unitX), FAbs(unitY));

                math::VEC3 position;
                math::VEC3 normal;
                position.x = positionX;
                position.y = sizeY;
                position.z = positionY;
                MOVE_INSIDE(position.y);

                if (diffusion == 0.0f || (FAbs(position.x) < 1e-5f && FAbs(position.z) < 1e-5f)) {
                    normal.x = 0.0f;
                    normal.y = 1.0f;
                    normal.z = 0.0f;
                } else {
                    float tilt = distance * diffusion;
                    float height = math::FInv(tanf(tilt));
                    normal.x = position.x;
                    normal.y = height * math::FSqrt(position.x * position.x + position.z * position.z);
                    normal.z = position.z;
                }
                EmissionSub(position, normal, emitter, manager, life, lifeRandom, space);
            }
        }
    } else {
        for (int i = 0; i < count; i++) {
            float x, y, z;
            if (inner == 0.0f) {
                x = emitter->random.RandFloat() * 2.0f - 1.0f;
                y = emitter->random.RandFloat() * 2.0f - 1.0f;
                z = emitter->random.RandFloat() * 2.0f - 1.0f;
            } else if (inner == 1.0f) {
                switch (emitter->random.Rand() % 6) {
                case 0:
                    x = emitter->random.RandFloat() * 2.0f - 1.0f;
                    y = emitter->random.RandFloat() * 2.0f - 1.0f;
                    z = 1.0f;
                    break;
                case 1:
                    x = emitter->random.RandFloat() * 2.0f - 1.0f;
                    y = emitter->random.RandFloat() * 2.0f - 1.0f;
                    z = -1.0f;
                    break;
                case 2:
                    x = emitter->random.RandFloat() * 2.0f - 1.0f;
                    y = 1.0f;
                    z = emitter->random.RandFloat() * 2.0f - 1.0f;
                    break;
                case 3:
                    x = emitter->random.RandFloat() * 2.0f - 1.0f;
                    y = -1.0f;
                    z = emitter->random.RandFloat() * 2.0f - 1.0f;
                    break;
                case 4:
                    x = 1.0f;
                    y = emitter->random.RandFloat() * 2.0f - 1.0f;
                    z = emitter->random.RandFloat() * 2.0f - 1.0f;
                    break;
                case 5:
                    x = -1.0f;
                    y = emitter->random.RandFloat() * 2.0f - 1.0f;
                    z = emitter->random.RandFloat() * 2.0f - 1.0f;
                    break;
                }
            } else {
                // Chooses a pair of sides by its volume
                float volumeY = sizeX * sizeY * thickness * sizeZ;
                float volumeZ = sizeX * sizeY * inner * sizeZ * thickness;
                float volumeX = sizeX * thickness * sizeY * inner * sizeZ * inner;
                float choice = emitter->random.RandFloat() * (volumeY + volumeZ + volumeX);
                if (choice < volumeY) {
                    x = emitter->random.RandFloat() * 2.0f - 1.0f;
                    y = (emitter->random.RandFloat() * 2.0f - 1.0f) * thickness;
                    y = y >= 0.0f ? 1.0f - y : -1.0f - y;
                    z = emitter->random.RandFloat() * 2.0f - 1.0f;
                } else if (choice < volumeY + volumeZ) {
                    x = emitter->random.RandFloat() * 2.0f - 1.0f;
                    y = (emitter->random.RandFloat() * 2.0f - 1.0f) * inner;
                    z = (emitter->random.RandFloat() * 2.0f - 1.0f) * thickness;
                    z = z >= 0.0f ? 1.0f - z : -1.0f - z;
                } else {
                    x = (emitter->random.RandFloat() * 2.0f - 1.0f) * thickness;
                    x = x >= 0.0f ? 1.0f - x : -1.0f - x;
                    y = (emitter->random.RandFloat() * 2.0f - 1.0f) * inner;
                    z = (emitter->random.RandFloat() * 2.0f - 1.0f) * inner;
                }
            }

            math::VEC3 position;
            math::VEC3 normal(0.0f, 0.0f, 0.0f);
            if (y >= 0.0f && y >= FAbs(x) && y >= FAbs(z)) {
                normal.y = 1.0f;
            } else if (y < 0.0f && -y >= FAbs(x) && -y >= FAbs(z)) {
                normal.y = -1.0f;
            } else if (x >= 0.0f && x >= FAbs(y) && x >= FAbs(z)) {
                normal.x = 1.0f;
            } else if (x < 0.0f && -x >= FAbs(y) && -x >= FAbs(z)) {
                normal.x = -1.0f;
            } else if (z >= 0.0f) {
                normal.z = 1.0f;
            } else {
                normal.z = -1.0f;
            }

            position.x = x * sizeX;
            position.y = y * sizeY;
            position.z = z * sizeZ;

            if (diffusion != 0.0f) {
                float distance;
                if (normal.x != 0.0f) {
                    distance = Max(FAbs(position.y), FAbs(position.z));
                    float tilt = distance * diffusion;
                    float height = math::FInv(tanf(tilt));
                    normal.x *= height * math::FSqrt(position.y * position.y + position.z * position.z);
                    normal.y = position.y;
                    normal.z = position.z;
                } else if (normal.y != 0.0f) {
                    distance = Max(FAbs(position.x), FAbs(position.z));
                    float tilt = distance * diffusion;
                    float height = math::FInv(tanf(tilt));
                    normal.x = position.x;
                    normal.y *= height * math::FSqrt(position.x * position.x + position.z * position.z);
                    normal.z = position.z;
                } else {
                    distance = Max(FAbs(position.x), FAbs(position.y));
                    float tilt = distance * diffusion;
                    float height = math::FInv(tanf(tilt));
                    normal.x = position.x;
                    normal.y = position.y;
                    normal.z *= height * math::FSqrt(position.x * position.x + position.y * position.y);
                }
            }
            EmissionSub(position, normal, emitter, manager, life, lifeRandom, space);
        }
    }
}

} // namespace ef
} // namespace nw4r
