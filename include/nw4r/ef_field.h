#ifndef NW4R_EF_FIELD_H
#define NW4R_EF_FIELD_H

#include "nw4r/ef_curveinternal.h"
#include "nw4r/ef_effect.h"

// The fields of forces, which change the velocity or the position of the particles

namespace nw4r {
namespace ef {

// The data of a field, after the tables of its curve
struct Field {
    enum Type {
        GRAVITY,
        SPEED,
        MAGNET,
        NEWTON,
        VORTEX,
        SPIN = 6,
        RANDOM,
        TAIL,
    };

    enum Space {
        SPACE_GLOBAL,
        SPACE_EMITTER,
        SPACE_GLOBAL_SCALED = 3,
    };

    enum Output {
        OUTPUT_VELOCITY,
        OUTPUT_POSITION,
    };

    enum RandomFlag {
        RANDOM_KEEP_SPEED = 1 << 0,
        RANDOM_ALL_DIRECTIONS = 1 << 1,
        RANDOM_X = 1 << 2,
        RANDOM_Y = 1 << 3,
        RANDOM_Z = 1 << 4,
    };

    u8 space;
    u8 output;
    u8 unk2;
    u8 flags;
    float power;
    union {
        math::_VEC3 rotation;
        math::_VEC3 position;

        struct {
            float distance;
            math::_VEC3 position;
        } newton;

        struct {
            float outerPower;
            float distance;
            math::_VEC3 rotation;
        } vortex;

        struct {
            float diffusion;
            u16 interval;
            u8 unk6[14];
        } random;
    };
};

// The first part of PostFieldInfo, which has curves
struct PostFieldTransform {
    math::VEC3 scale;
    math::VEC3 rotation;
    math::VEC3 translation;
};

// A shape that stops the particles, or changes them in another way
struct PostFieldInfo {
    enum Flag {
        FOLLOW_EMITTER = 1 << 0,
        REFLECT = 1 << 1,
        CHANGE_SPEED = 1 << 3,
        CREATE_PARTICLE = 1 << 4,
        CREATE_EMITTER = 1 << 5,
        KILL = 1 << 6,
    };

    enum Shape {
        SHAPE_PLANE,
        SHAPE_RECTANGLE,
        SHAPE_CIRCLE,
        SHAPE_CUBE,
        SHAPE_SPHERE,
        SHAPE_CYLINDER,
    };

    enum SpeedMode {
        SPEED_LIMIT = 1,
        SPEED_KILL,
    };

    enum CollisionMode {
        COLLISION_INSIDE = 1,
        COLLISION_OUTSIDE,
    };

    enum WrapFlag {
        WRAP = 1 << 0,
        WRAP_FOLLOW_EMITTER = 1 << 1,
    };

    math::VEC3 scale;
    math::VEC3 rotation;
    math::VEC3 translation;
    float speedLimit;
    u8 speedMode;
    u8 shape;
    u8 option;
    u8 collisionMode;
    u16 flags;
    u16 startAge;
    math::VEC3 collisionScale;
    EmitterInheritSetting inherit;
    u16 effectIndex;
    u8 wrapFlags;
    u8 unk49[3];
    math::VEC3 wrapScale;
    math::VEC3 wrapRotation;
    math::VEC3 wrapTranslation;
};

int CalcPostFieldParticle(Particle* particle, const PostFieldTransform* transform, PostFieldInfo* info,
                          EmitterResource* resource, const math::MTX34* emitterMtx, const math::MTX34* globalToLocal,
                          const math::VEC3* previousPosition, math::VEC3 positionChange, math::VEC3* velocity,
                          bool* isKilled);

inline math::VEC3 CalcFieldPosition(bool isEmitterSpace, const math::MTX34* localToEmitter,
                                    const math::MTX34* localToGlobal, const math::MTX34* emitterToGlobal,
                                    const math::VEC3* position) {
    math::VEC3 result;
    if (isEmitterSpace) {
        math::VEC3Transform(&result, localToEmitter, position);
    } else {
        math::VEC3Transform(&result, localToGlobal, position);
        math::VEC3 origin(0.0f, 0.0f, 0.0f);
        math::VEC3Transform(&origin, emitterToGlobal, &origin);
        math::VEC3Sub(&result, &result, &origin);
    }
    return result;
}

inline void CalcFieldSpeed(math::VEC3* result, const Field* field, const math::VEC3* velocity) {
    math::VEC3Scale(result, velocity, field->power - 1.0f);
}

inline void CalcFieldGravity(math::VEC3* result, const Field* field) {
    Rotation2VecY(math::VEC3(field->rotation), result);
    *result *= field->power;
}

inline void CalcFieldRandom(math::VEC3* result, Field* field, const CurveHeader* header, const Particle* particle,
                            u32 tick, u16 seed, const math::VEC3* velocity, const math::VEC3* direction,
                            const math::MTX34* toEmitter) {
    u32 random = HashCurveSeed(seed, header->randomSeed, static_cast<u16>(tick), 0);

    if (!(header->processFlags & CurveHeader::PROCESS_TIMING)) {
        if (tick == 0 || tick % (field->random.interval + 1) != 0) {
            return;
        }
    } else if (particle->tick != 0 && tick % (field->random.interval + 1) != 0) {
        return;
    }

    if (field->flags & Field::RANDOM_KEEP_SPEED) {
        math::VEC3 speed;
        switch (field->output) {
        case Field::OUTPUT_VELOCITY:
            speed = *velocity;
            break;
        case Field::OUTPUT_POSITION:
            if (particle->tick == 0) {
                speed = *velocity;
            } else {
                speed = *direction / particle->parameter.momentum;
            }
            break;
        }
        math::VEC3Transform(&speed, toEmitter, &speed);
        field->power = math::VEC3Len(&speed);
    }

    if (field->flags & Field::RANDOM_ALL_DIRECTIONS) {
        result->x = static_cast<float>(static_cast<s16>(random >> 16)) / 32768.0f;
        random = NextCurveSeed(random);
        result->y = static_cast<float>(static_cast<s16>(random >> 16)) / 32768.0f;
        random = NextCurveSeed(random);
        result->z = static_cast<float>(static_cast<s16>(random >> 16)) / 32768.0f;
        random = NextCurveSeed(random);
        if ((field->flags & Field::RANDOM_KEEP_SPEED) && !Normalize(result, result)) {
            result->y = 1.0f;
        }
        math::VEC3Scale(result, result, field->power);
    } else {
        math::VEC3 axis;
        if (particle->tick == 0) {
            axis = *velocity;
        } else {
            axis = *direction;
        }
        math::VEC3Transform(&axis, toEmitter, &axis);
        if (!Normalize(&axis, &axis)) {
            axis.y = 1.0f;
        }
        math::MTX34 axisMtx;
        GetDirMtxY(&axisMtx, axis);

        if (0.0f != field->random.diffusion) {
            float tilt = (static_cast<float>(random >> 16) / 65535.0f) * field->random.diffusion;
            random = NextCurveSeed(random);
            float turn = 2.0f * (EF_PI * (static_cast<float>(random >> 16) / 65535.0f));
            random = NextCurveSeed(random);

            _PSSinCosRad(&result->x, tilt);
            result->z = result->x;
            float sin;
            float cos;
            PSSinCosRad(&sin, &cos, turn);
            result->x *= sin;
            result->z *= cos;

            if (field->flags & Field::RANDOM_KEEP_SPEED) {
                math::VEC3Scale(result, result, field->power);
            } else {
                math::VEC3Scale(result, result, (static_cast<float>(random >> 16) / 65535.0f) * field->power);
            }
        } else {
            result->x = 0.0f;
            if (field->flags & Field::RANDOM_KEEP_SPEED) {
                result->y = field->power;
            } else {
                result->y = (static_cast<float>(static_cast<s16>(random >> 16)) / 32768.0f) * field->power;
            }
            result->z = 0.0f;
        }
        math::VEC3Transform(result, &axisMtx, result);
    }

    if (!(field->flags & Field::RANDOM_X)) {
        result->x = 0.0f;
    }
    if (!(field->flags & Field::RANDOM_Y)) {
        result->y = 0.0f;
    }
    if (!(field->flags & Field::RANDOM_Z)) {
        result->z = 0.0f;
    }
}

inline void CalcFieldSpin(math::VEC3* result, const Field* field, const math::VEC3* position) {
    math::VEC3 axis;
    Rotation2VecY(math::VEC3(field->rotation), &axis);
    math::MTX34 rotation;
    math::MTX34RotAxisRad(&rotation, &axis, field->power);
    math::VEC3Transform(result, &rotation, position);
    math::VEC3Sub(result, result, position);
}

inline void CalcFieldMagnet(math::VEC3* result, const Field* field, const math::VEC3* position) {
    math::VEC3Sub(result, reinterpret_cast<const math::VEC3*>(&field->position), position);
    Normalize(result, result);
    math::VEC3Scale(result, result, field->power);
}

// Less power with the distance
inline void CalcFieldNewton(math::VEC3* result, const Field* field, const math::VEC3* position) {
    math::VEC3Sub(result, reinterpret_cast<const math::VEC3*>(&field->newton.position), position);
    float distanceSq = math::VEC3LenSq(result);
    Normalize(result, result);
    math::VEC3Scale(result, result, field->power);

    float fullPowerSq = field->newton.distance * field->newton.distance;
    if (distanceSq > fullPowerSq) {
        math::VEC3Scale(result, result, fullPowerSq / distanceSq);
    }
}

inline void CalcFieldVortex(math::VEC3* result, Field* field, const math::VEC3* position) {
    math::VEC3 axis;
    Rotation2VecY(math::VEC3(field->vortex.rotation), &axis);
    field->vortex.distance *= field->vortex.distance;

    math::VEC3 radial;
    math::VEC3Scale(&radial, &axis, math::VEC3Dot(&axis, position));
    math::VEC3Sub(&radial, position, &radial);
    float distanceSq = math::VEC3LenSq(&radial);
    if (0.0f == distanceSq) {
        return;
    }

    float power;
    if (distanceSq >= field->vortex.distance) {
        power = field->vortex.outerPower;
    } else {
        float ratio = distanceSq / field->vortex.distance;
        power = (1.0f - ratio) * field->power + ratio * field->vortex.outerPower;
    }
    Normalize(&radial, &radial);
    math::VEC3Cross(result, &radial, &axis);
    math::VEC3Scale(result, result, power);
}

} // namespace ef
} // namespace nw4r

#endif
