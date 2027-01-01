#include "nw4r/ef.h"
#include "nw4r/ef_field.h"

#include <float.h>

// For the comparisons of positions in a shape, which goes from -1 to 1
#define ALMOST_ONE (1.0f + FLT_EPSILON)
#define ALMOST_ONE_SQUARED (1.0f + 2.0f * FLT_EPSILON)

// The times go from 0 (the previous position) to 1 (the current one)
#define NO_HIT 2.0f

namespace nw4r {
namespace ef {

enum PositionType {
    POSITION_ON_SURFACE = 1,
    POSITION_INSIDE,
    POSITION_OUTSIDE,
    POSITION_BESIDE, // In the plane of the shape, but not in the shape
};

enum PlaneOption {
    PLANE_XZ,
    PLANE_XY,
    PLANE_YZ,
};

enum SphereOption {
    SPHERE_TOP = 1 << 0,
    SPHERE_BOTTOM = 1 << 1,
};

int GetTypePositionSphere(const math::VEC3& localPosition, u8 option) {
    math::VEC3 position = localPosition;
    if (position.y < -1.0f || position.y > 1.0f) {
        return POSITION_OUTSIDE;
    }
    if ((option & SPHERE_TOP) && position.y < 0.0f) {
        return POSITION_OUTSIDE;
    }
    if ((option & SPHERE_BOTTOM) && position.y > 0.0f) {
        return POSITION_OUTSIDE;
    }
    if (position.x < -1.0f || position.x > 1.0f) {
        return POSITION_OUTSIDE;
    }
    if (position.z < -1.0f || position.z > 1.0f) {
        return POSITION_OUTSIDE;
    }

    float lengthSq = math::VEC3LenSq(&position);
    if (lengthSq > 1.0f) {
        return POSITION_OUTSIDE;
    }
    if (1.0f == lengthSq) {
        return POSITION_ON_SURFACE;
    }
    if (option != 0 && 0.0f == position.y) {
        return POSITION_ON_SURFACE;
    }
    return POSITION_INSIDE;
}

int GetTypePositionCube(const math::VEC3& localPosition, u8 option) {
    math::VEC3 position = localPosition;
    bool isOnSurface = false;
    if (position.x < -1.0f || position.x > 1.0f) {
        return POSITION_OUTSIDE;
    }
    if (1.0f == position.x || -1.0f == position.x) {
        isOnSurface = true;
    }
    if (position.y < -1.0f || position.y > 1.0f) {
        return POSITION_OUTSIDE;
    }
    if (1.0f == position.y || -1.0f == position.y) {
        isOnSurface = true;
    }
    if (position.z < -1.0f || position.z > 1.0f) {
        return POSITION_OUTSIDE;
    }
    if (isOnSurface || 1.0f == position.z || -1.0f == position.z) {
        return POSITION_ON_SURFACE;
    }
    return POSITION_INSIDE;
}

int GetTypePositionCylinder(const math::VEC3& localPosition, u8 option) {
    math::VEC3 position = localPosition;
    if (position.y < -1.0f || position.y > 1.0f) {
        return POSITION_OUTSIDE;
    }
    if (position.x < -1.0f || position.x > 1.0f) {
        return POSITION_OUTSIDE;
    }
    if (position.z < -1.0f || position.z > 1.0f) {
        return POSITION_OUTSIDE;
    }

    float radiusSq = position.x * position.x + position.z * position.z;
    if (radiusSq > 1.0f) {
        return POSITION_OUTSIDE;
    }
    if (1.0f == radiusSq) {
        return POSITION_ON_SURFACE;
    }
    if (-1.0f == position.y || 1.0f == position.y) {
        return POSITION_ON_SURFACE;
    }
    return POSITION_INSIDE;
}

int GetTypePositionCircle(const math::VEC3& localPosition, u8 axis) {
    math::VEC3 position;
    switch (axis) {
    case PLANE_XZ:
        position = localPosition;
        break;
    case PLANE_XY:
        position.x = localPosition.x;
        position.y = localPosition.z;
        position.z = -localPosition.y;
        break;
    case PLANE_YZ:
        position.x = -localPosition.y;
        position.y = localPosition.x;
        position.z = localPosition.z;
        break;
    }
    if (position.y > 0.0f) {
        return POSITION_OUTSIDE;
    }
    if (position.y < 0.0f) {
        return POSITION_OUTSIDE;
    }
    if (position.x < -1.0f || position.x > 1.0f) {
        return POSITION_BESIDE;
    }
    if (position.z < -1.0f || position.z > 1.0f) {
        return POSITION_BESIDE;
    }
    if (position.x * position.x + position.z * position.z > 1.0f) {
        return POSITION_BESIDE;
    }
    return POSITION_ON_SURFACE;
}

int GetTypePositionRectangle(const math::VEC3& localPosition, u8 axis) {
    math::VEC3 position;
    switch (axis) {
    case PLANE_XZ:
        position = localPosition;
        break;
    case PLANE_XY:
        position.x = localPosition.x;
        position.y = localPosition.z;
        position.z = -localPosition.y;
        break;
    case PLANE_YZ:
        position.x = -localPosition.y;
        position.y = localPosition.x;
        position.z = localPosition.z;
        break;
    }
    if (position.y > 0.0f) {
        return POSITION_OUTSIDE;
    }
    if (position.y < 0.0f) {
        return POSITION_OUTSIDE;
    }
    if (position.x < -1.0f || position.x > 1.0f) {
        return POSITION_BESIDE;
    }
    if (position.z < -1.0f || position.z > 1.0f) {
        return POSITION_BESIDE;
    }
    return POSITION_ON_SURFACE;
}

int GetTypePositionPlane(const math::VEC3& localPosition, u8 axis) {
    math::VEC3 position;
    switch (axis) {
    case PLANE_XZ:
        position = localPosition;
        break;
    case PLANE_XY:
        position.x = localPosition.x;
        position.y = localPosition.z;
        position.z = -localPosition.y;
        break;
    case PLANE_YZ:
        position.x = -localPosition.y;
        position.y = localPosition.x;
        position.z = localPosition.z;
        break;
    }
    if (position.y > 0.0f) {
        return POSITION_INSIDE;
    }
    if (position.y < 0.0f) {
        return POSITION_OUTSIDE;
    }
    return POSITION_ON_SURFACE;
}

float crossCheckPlane(const math::MTX34& toWorld, const PostFieldInfo* info, const math::VEC3& current,
                      const math::VEC3& previous, math::VEC3* direction, math::VEC3* velocity, math::VEC3* hit,
                      math::VEC3* worldHit) {
    float time = NO_HIT;
    switch (info->option) {
    case PLANE_XZ:
        if (math::FAbs(previous.y) < FLT_EPSILON && math::FAbs(current.y) < FLT_EPSILON) {
            return NO_HIT;
        }
        if (previous.y > 0.0f && current.y < FLT_EPSILON) {
            time = -previous.y / direction->y;
            math::VEC3Lerp(hit, &previous, &current, time);
            if (info->flags & PostFieldInfo::REFLECT) {
                velocity->y *= -1.0f;
                direction->y *= -1.0f;
                hit->y += FLT_EPSILON;
            }
            math::VEC3Transform(worldHit, &toWorld, hit);
            return time;
        }
        if (previous.y < 0.0f && current.y > FLT_EPSILON) {
            time = -previous.y / direction->y;
            math::VEC3Lerp(hit, &previous, &current, time);
            if (info->flags & PostFieldInfo::REFLECT) {
                velocity->y *= -1.0f;
                direction->y *= -1.0f;
                hit->y -= FLT_EPSILON;
            }
            math::VEC3Transform(worldHit, &toWorld, hit);
            return time;
        }
        return NO_HIT;
    case PLANE_XY:
        if (math::FAbs(previous.z) < FLT_EPSILON && math::FAbs(current.z) < FLT_EPSILON) {
            return NO_HIT;
        }
        if (previous.z > 0.0f && current.z < FLT_EPSILON) {
            time = -previous.z / direction->z;
            math::VEC3Lerp(hit, &previous, &current, time);
            if (info->flags & PostFieldInfo::REFLECT) {
                velocity->z *= -1.0f;
                direction->z *= -1.0f;
                hit->z += FLT_EPSILON;
            }
            math::VEC3Transform(worldHit, &toWorld, hit);
            return time;
        }
        if (previous.z < 0.0f && current.z > FLT_EPSILON) {
            time = -previous.z / direction->z;
            math::VEC3Lerp(hit, &previous, &current, time);
            if (info->flags & PostFieldInfo::REFLECT) {
                velocity->z *= -1.0f;
                direction->z *= -1.0f;
                hit->z -= FLT_EPSILON;
            }
            math::VEC3Transform(worldHit, &toWorld, hit);
            return time;
        }
        return NO_HIT;
    case PLANE_YZ:
        if (math::FAbs(previous.x) < FLT_EPSILON && math::FAbs(current.x) < FLT_EPSILON) {
            return NO_HIT;
        }
        if (previous.x > 0.0f && current.x < FLT_EPSILON) {
            time = -previous.x / direction->x;
            math::VEC3Lerp(hit, &previous, &current, time);
            if (info->flags & PostFieldInfo::REFLECT) {
                velocity->x *= -1.0f;
                direction->x *= -1.0f;
                hit->x += FLT_EPSILON;
            }
            math::VEC3Transform(worldHit, &toWorld, hit);
            return time;
        }
        if (previous.x < 0.0f && current.x > FLT_EPSILON) {
            time = -previous.x / direction->x;
            math::VEC3Lerp(hit, &previous, &current, time);
            if (info->flags & PostFieldInfo::REFLECT) {
                velocity->x *= -1.0f;
                direction->x *= -1.0f;
                hit->x -= FLT_EPSILON;
            }
            math::VEC3Transform(worldHit, &toWorld, hit);
            return time;
        }
        return NO_HIT;
    }
    return NO_HIT;
}

float crossCheckRectangle(const math::MTX34& toWorld, const PostFieldInfo* info, const math::VEC3& current,
                          const math::VEC3& previous, math::VEC3* direction, math::VEC3* velocity, math::VEC3* hit,
                          math::VEC3* worldHit) {
    float time = NO_HIT;
    switch (info->option) {
    case PLANE_XZ:
        if (math::FAbs(previous.y) < FLT_EPSILON && math::FAbs(current.y) < FLT_EPSILON) {
            return NO_HIT;
        }
        if (previous.y > 0.0f && current.y < FLT_EPSILON) {
            time = -previous.y / direction->y;
            math::VEC3Lerp(hit, &previous, &current, time);
            if (math::FAbs(hit->x) < ALMOST_ONE && math::FAbs(hit->z) < ALMOST_ONE) {
                if (info->flags & PostFieldInfo::REFLECT) {
                    velocity->y *= -1.0f;
                    direction->y *= -1.0f;
                    hit->y += FLT_EPSILON;
                }
                math::VEC3Transform(worldHit, &toWorld, hit);
                return time;
            }
            return NO_HIT;
        }
        if (previous.y < 0.0f && current.y > FLT_EPSILON) {
            time = -previous.y / direction->y;
            math::VEC3Lerp(hit, &previous, &current, time);
            if (math::FAbs(hit->x) < ALMOST_ONE && math::FAbs(hit->z) < ALMOST_ONE) {
                if (info->flags & PostFieldInfo::REFLECT) {
                    velocity->y *= -1.0f;
                    direction->y *= -1.0f;
                    hit->y -= FLT_EPSILON;
                }
                math::VEC3Transform(worldHit, &toWorld, hit);
                return time;
            }
            return NO_HIT;
        }
        return NO_HIT;
    case PLANE_XY:
        if (math::FAbs(previous.z) < FLT_EPSILON && math::FAbs(current.z) < FLT_EPSILON) {
            return NO_HIT;
        }
        if (previous.z > 0.0f && current.z < FLT_EPSILON) {
            time = -previous.z / direction->z;
            math::VEC3Lerp(hit, &previous, &current, time);
            if (math::FAbs(hit->x) < ALMOST_ONE && math::FAbs(hit->y) < ALMOST_ONE) {
                if (info->flags & PostFieldInfo::REFLECT) {
                    velocity->z *= -1.0f;
                    direction->z *= -1.0f;
                    hit->z += FLT_EPSILON;
                }
                math::VEC3Transform(worldHit, &toWorld, hit);
                return time;
            }
            return NO_HIT;
        }
        if (previous.z < 0.0f && current.z > FLT_EPSILON) {
            time = -previous.z / direction->z;
            math::VEC3Lerp(hit, &previous, &current, time);
            if (math::FAbs(hit->x) < ALMOST_ONE && math::FAbs(hit->y) < ALMOST_ONE) {
                if (info->flags & PostFieldInfo::REFLECT) {
                    velocity->z *= -1.0f;
                    direction->z *= -1.0f;
                    hit->z -= FLT_EPSILON;
                }
                math::VEC3Transform(worldHit, &toWorld, hit);
                return time;
            }
            return NO_HIT;
        }
        return NO_HIT;
    case PLANE_YZ:
        if (math::FAbs(previous.x) < FLT_EPSILON && math::FAbs(current.x) < FLT_EPSILON) {
            return NO_HIT;
        }
        if (previous.x > 0.0f && current.x < FLT_EPSILON) {
            time = -previous.x / direction->x;
            math::VEC3Lerp(hit, &previous, &current, time);
            if (math::FAbs(hit->y) < ALMOST_ONE && math::FAbs(hit->z) < ALMOST_ONE) {
                if (info->flags & PostFieldInfo::REFLECT) {
                    velocity->x *= -1.0f;
                    direction->x *= -1.0f;
                    hit->x += FLT_EPSILON;
                }
                math::VEC3Transform(worldHit, &toWorld, hit);
                return time;
            }
            return NO_HIT;
        }
        if (previous.x < 0.0f && current.x > FLT_EPSILON) {
            time = -previous.x / direction->x;
            math::VEC3Lerp(hit, &previous, &current, time);
            if (math::FAbs(hit->y) < ALMOST_ONE && math::FAbs(hit->z) < ALMOST_ONE) {
                if (info->flags & PostFieldInfo::REFLECT) {
                    velocity->x *= -1.0f;
                    direction->x *= -1.0f;
                    hit->x -= FLT_EPSILON;
                }
                math::VEC3Transform(worldHit, &toWorld, hit);
                return time;
            }
            return NO_HIT;
        }
        return NO_HIT;
    }
    return NO_HIT;
}

float crossCheckCircle(const math::MTX34& toWorld, const PostFieldInfo* info, const math::VEC3& current,
                       const math::VEC3& previous, math::VEC3* direction, math::VEC3* velocity, math::VEC3* hit,
                       math::VEC3* worldHit) {
    float time = NO_HIT;
    switch (info->option) {
    case PLANE_XZ:
        if (math::FAbs(previous.y) < FLT_EPSILON && math::FAbs(current.y) < FLT_EPSILON) {
            return NO_HIT;
        }
        if (previous.y > 0.0f && current.y < FLT_EPSILON) {
            time = -previous.y / direction->y;
            math::VEC3Lerp(hit, &previous, &current, time);
            if (hit->x * hit->x + hit->z * hit->z < ALMOST_ONE_SQUARED) {
                if (info->flags & PostFieldInfo::REFLECT) {
                    velocity->y *= -1.0f;
                    direction->y *= -1.0f;
                    hit->y += FLT_EPSILON;
                }
                math::VEC3Transform(worldHit, &toWorld, hit);
                return time;
            }
            return NO_HIT;
        }
        if (previous.y < 0.0f && current.y > FLT_EPSILON) {
            time = -previous.y / direction->y;
            math::VEC3Lerp(hit, &previous, &current, time);
            if (hit->x * hit->x + hit->z * hit->z < ALMOST_ONE_SQUARED) {
                if (info->flags & PostFieldInfo::REFLECT) {
                    velocity->y *= -1.0f;
                    direction->y *= -1.0f;
                    hit->y -= FLT_EPSILON;
                }
                math::VEC3Transform(worldHit, &toWorld, hit);
                return time;
            }
            return NO_HIT;
        }
        return NO_HIT;
    case PLANE_XY:
        if (math::FAbs(previous.z) < FLT_EPSILON && math::FAbs(current.z) < FLT_EPSILON) {
            return NO_HIT;
        }
        if (previous.z > 0.0f && current.z < FLT_EPSILON) {
            time = -previous.z / direction->z;
            math::VEC3Lerp(hit, &previous, &current, time);
            if (hit->x * hit->x + hit->y * hit->y < ALMOST_ONE_SQUARED) {
                if (info->flags & PostFieldInfo::REFLECT) {
                    velocity->z *= -1.0f;
                    direction->z *= -1.0f;
                    hit->z += FLT_EPSILON;
                }
                math::VEC3Transform(worldHit, &toWorld, hit);
                return time;
            }
            return NO_HIT;
        }
        if (previous.z < 0.0f && current.z > FLT_EPSILON) {
            time = -previous.z / direction->z;
            math::VEC3Lerp(hit, &previous, &current, time);
            if (hit->x * hit->x + hit->y * hit->y < ALMOST_ONE_SQUARED) {
                if (info->flags & PostFieldInfo::REFLECT) {
                    velocity->z *= -1.0f;
                    direction->z *= -1.0f;
                    hit->z -= FLT_EPSILON;
                }
                math::VEC3Transform(worldHit, &toWorld, hit);
                return time;
            }
            return NO_HIT;
        }
        return NO_HIT;
    case PLANE_YZ:
        if (math::FAbs(previous.x) < FLT_EPSILON && math::FAbs(current.x) < FLT_EPSILON) {
            return NO_HIT;
        }
        if (previous.x > 0.0f && current.x < FLT_EPSILON) {
            time = -previous.x / direction->x;
            math::VEC3Lerp(hit, &previous, &current, time);
            if (hit->y * hit->y + hit->z * hit->z < ALMOST_ONE_SQUARED) {
                if (info->flags & PostFieldInfo::REFLECT) {
                    velocity->x *= -1.0f;
                    direction->x *= -1.0f;
                    hit->x += FLT_EPSILON;
                }
                math::VEC3Transform(worldHit, &toWorld, hit);
                return time;
            }
            return NO_HIT;
        }
        if (previous.x < 0.0f && current.x > FLT_EPSILON) {
            time = -previous.x / direction->x;
            math::VEC3Lerp(hit, &previous, &current, time);
            if (hit->y * hit->y + hit->z * hit->z < ALMOST_ONE_SQUARED) {
                if (info->flags & PostFieldInfo::REFLECT) {
                    velocity->x *= -1.0f;
                    direction->x *= -1.0f;
                    hit->x -= FLT_EPSILON;
                }
                math::VEC3Transform(worldHit, &toWorld, hit);
                return time;
            }
            return NO_HIT;
        }
        return NO_HIT;
    }
    return NO_HIT;
}

float crossCheckSphere(const math::MTX34& toWorld, const PostFieldInfo* info, const math::VEC3& current,
                       const math::VEC3& previous, math::VEC3* direction, math::VEC3* velocity, math::VEC3* hit,
                       math::VEC3* worldHit) {
    float previousLengthSq = math::VEC3LenSq(&previous);
    float directionLengthSq = math::VEC3LenSq(direction);
    float nearest = NO_HIT;
    float dot = math::VEC3Dot(&previous, direction);
    float discriminant = 4.0f * dot * dot - 4.0f * directionLengthSq * (previousLengthSq - 1.0f);
    if (discriminant < 0.0f) {
        return nearest;
    }

    float root = math::FSqrt(discriminant);
    float firstTime = (-2.0f * dot - root) / (2.0f * directionLengthSq);
    float secondTime = (-2.0f * dot + root) / (2.0f * directionLengthSq);
    if (firstTime > 0.0f && firstTime < ALMOST_ONE) {
        math::VEC3Lerp(hit, &previous, &current, firstTime);
        if (!(info->option == SPHERE_TOP && hit->y < -FLT_EPSILON) &&
            !(info->option == SPHERE_BOTTOM && hit->y > FLT_EPSILON)) {
            nearest = firstTime;
        }
    }
    if (secondTime > 0.0f && secondTime < ALMOST_ONE && secondTime < nearest) {
        math::VEC3 secondHit;
        math::VEC3Lerp(&secondHit, &previous, &current, secondTime);
        if (!(info->option == SPHERE_TOP && secondHit.y < -FLT_EPSILON) &&
            !(info->option == SPHERE_BOTTOM && secondHit.y > FLT_EPSILON)) {
            *hit = secondHit;
            nearest = secondTime;
        }
    }

    // The flat side of a half
    if ((info->option == SPHERE_TOP || info->option == SPHERE_BOTTOM) &&
        !(math::FAbs(previous.y) < FLT_EPSILON && math::FAbs(current.y) < FLT_EPSILON)) {
        if (previous.y > 0.0f && current.y < FLT_EPSILON) {
            math::VEC3 capHit;
            secondTime = -previous.y / direction->y;
            math::VEC3Lerp(&capHit, &previous, &current, secondTime);
            if (secondTime < nearest && capHit.x * capHit.x + capHit.z * capHit.z < ALMOST_ONE_SQUARED) {
                *hit = capHit;
                if (info->flags & PostFieldInfo::REFLECT) {
                    velocity->y *= -1.0f;
                    direction->y *= -1.0f;
                    hit->y += FLT_EPSILON;
                }
                math::VEC3Transform(worldHit, &toWorld, hit);
                return secondTime;
            }
        } else if (previous.y < 0.0f && current.y > FLT_EPSILON) {
            math::VEC3 capHit;
            secondTime = -previous.y / direction->y;
            math::VEC3Lerp(&capHit, &previous, &current, secondTime);
            if (secondTime < nearest && capHit.x * capHit.x + capHit.z * capHit.z < ALMOST_ONE_SQUARED) {
                *hit = capHit;
                if (info->flags & PostFieldInfo::REFLECT) {
                    velocity->y *= -1.0f;
                    direction->y *= -1.0f;
                    hit->y -= FLT_EPSILON;
                }
                math::VEC3Transform(worldHit, &toWorld, hit);
                return secondTime;
            }
        }
    }

    if (nearest < NO_HIT) {
        if (info->flags & PostFieldInfo::REFLECT) {
            // Its axis Y is the normal of the sphere
            math::MTX34 frame;
            math::VEC3 local;
            math::VEC3 normal;
            float radius = math::FSqrt(1.0f - hit->z * hit->z);
            float sin;
            float cos;
            if (radius > FLT_EPSILON) {
                cos = hit->y / radius;
                sin = -hit->x / radius;
            } else {
                cos = 1.0f;
                sin = 0.0f;
            }
            frame.m[0][0] = cos;
            frame.m[0][1] = hit->x;
            frame.m[0][2] = hit->z * sin;
            frame.m[0][3] = 0.0f;
            frame.m[1][0] = sin;
            frame.m[1][1] = hit->y;
            frame.m[1][2] = -cos * hit->z;
            frame.m[1][3] = 0.0f;
            frame.m[2][0] = 0.0f;
            frame.m[2][1] = hit->z;
            frame.m[2][2] = radius;
            frame.m[2][3] = 0.0f;
            math::MTX34Inv(&frame, &frame);

            math::VEC3Transform(&local, &frame, direction);
            math::VEC3Scale(&normal, hit, local.y);
            *direction -= normal;
            *direction -= normal;
            math::VEC3Transform(&local, &frame, velocity);
            math::VEC3Scale(&normal, hit, local.y);
            *velocity -= normal;
            *velocity -= normal;

            if (previousLengthSq > 1.0f) {
                math::VEC3Scale(hit, hit, 1.00001f);
            } else {
                math::VEC3Scale(hit, hit, 0.99999f);
            }
        }
        math::VEC3Transform(worldHit, &toWorld, hit);
    }
    return nearest;
}

float crossCheckCylinder(const math::MTX34& toWorld, const PostFieldInfo* info, const math::VEC3& current,
                         const math::VEC3& previous, math::VEC3* direction, math::VEC3* velocity, math::VEC3* hit,
                         math::VEC3* worldHit) {
    float nearest = NO_HIT;
    float previousLengthSq = previous.x * previous.x + previous.z * previous.z;
    float directionLengthSq = direction->x * direction->x + direction->z * direction->z;
    float dot = previous.x * direction->x + previous.z * direction->z;
    float discriminant = 4.0f * dot * dot - 4.0f * directionLengthSq * (previousLengthSq - 1.0f);
    if (discriminant < 0.0f) {
        return nearest;
    }

    float root = math::FSqrt(discriminant);
    float firstTime = (-2.0f * dot - root) / (2.0f * directionLengthSq);
    float secondTime = (-2.0f * dot + root) / (2.0f * directionLengthSq);
    if (firstTime > 0.0f && firstTime < ALMOST_ONE) {
        math::VEC3Lerp(hit, &previous, &current, firstTime);
        if (math::FAbs(hit->y) < ALMOST_ONE) {
            nearest = firstTime;
        }
    }
    if (secondTime > 0.0f && secondTime < ALMOST_ONE && secondTime < nearest) {
        math::VEC3 secondHit;
        math::VEC3Lerp(&secondHit, &previous, &current, secondTime);
        if (math::FAbs(secondHit.y) < ALMOST_ONE) {
            *hit = secondHit;
            nearest = secondTime;
        }
    }

    {
        float level = 1.0f;
        if (!(math::FAbs(previous.y - level) < FLT_EPSILON && math::FAbs(current.y - level) < FLT_EPSILON)) {
            if (previous.y > level && current.y < FLT_EPSILON + level) {
                math::VEC3 capHit;
                secondTime = (level - previous.y) / direction->y;
                math::VEC3Lerp(&capHit, &previous, &current, secondTime);
                if (secondTime < nearest && capHit.x * capHit.x + capHit.z * capHit.z < ALMOST_ONE_SQUARED) {
                    *hit = capHit;
                    if (info->flags & PostFieldInfo::REFLECT) {
                        velocity->y *= -1.0f;
                        direction->y *= -1.0f;
                        hit->y += FLT_EPSILON;
                    }
                    math::VEC3Transform(worldHit, &toWorld, hit);
                    return secondTime;
                }
            } else if (previous.y < level && current.y > FLT_EPSILON + level) {
                math::VEC3 capHit;
                secondTime = (level - previous.y) / direction->y;
                math::VEC3Lerp(&capHit, &previous, &current, secondTime);
                if (secondTime < nearest && capHit.x * capHit.x + capHit.z * capHit.z < ALMOST_ONE_SQUARED) {
                    *hit = capHit;
                    if (info->flags & PostFieldInfo::REFLECT) {
                        velocity->y *= -1.0f;
                        direction->y *= -1.0f;
                        hit->y -= FLT_EPSILON;
                    }
                    math::VEC3Transform(worldHit, &toWorld, hit);
                    return secondTime;
                }
            }
        }
    }
    {
        float level = -1.0f;
        if (!(math::FAbs(previous.y - level) < FLT_EPSILON && math::FAbs(current.y - level) < FLT_EPSILON)) {
            if (previous.y > level && current.y < FLT_EPSILON + level) {
                math::VEC3 capHit;
                secondTime = (level - previous.y) / direction->y;
                math::VEC3Lerp(&capHit, &previous, &current, secondTime);
                if (secondTime < nearest && capHit.x * capHit.x + capHit.z * capHit.z < ALMOST_ONE_SQUARED) {
                    *hit = capHit;
                    if (info->flags & PostFieldInfo::REFLECT) {
                        velocity->y *= -1.0f;
                        direction->y *= -1.0f;
                        hit->y += FLT_EPSILON;
                    }
                    math::VEC3Transform(worldHit, &toWorld, hit);
                    return secondTime;
                }
            } else if (previous.y < level && current.y > FLT_EPSILON + level) {
                math::VEC3 capHit;
                secondTime = (level - previous.y) / direction->y;
                math::VEC3Lerp(&capHit, &previous, &current, secondTime);
                if (secondTime < nearest && capHit.x * capHit.x + capHit.z * capHit.z < ALMOST_ONE_SQUARED) {
                    *hit = capHit;
                    if (info->flags & PostFieldInfo::REFLECT) {
                        velocity->y *= -1.0f;
                        direction->y *= -1.0f;
                        hit->y -= FLT_EPSILON;
                    }
                    math::VEC3Transform(worldHit, &toWorld, hit);
                    return secondTime;
                }
            }
        }
    }

    if (nearest < NO_HIT) {
        if (info->flags & PostFieldInfo::REFLECT) {
            math::VEC3 normal;
            math::FSqrt(direction->x * direction->x + direction->z * direction->z);
            float dot = direction->x * hit->x + direction->z * hit->z;
            normal.x = hit->x;
            normal.y = 0.0f;
            normal.z = hit->z;
            math::VEC3Normalize(&normal, &normal);
            math::VEC3Scale(&normal, &normal, dot);
            *direction -= normal;
            *direction -= normal;
            math::FSqrt(velocity->x * velocity->x + velocity->z * velocity->z);
            dot = velocity->x * hit->x + velocity->z * hit->z;
            normal.x = hit->x;
            normal.y = 0.0f;
            normal.z = hit->z;
            math::VEC3Normalize(&normal, &normal);
            math::VEC3Scale(&normal, &normal, dot);
            *velocity -= normal;
            *velocity -= normal;

            if (previousLengthSq > 1.0f) {
                math::VEC3Scale(hit, hit, 1.00001f);
            } else {
                math::VEC3Scale(hit, hit, 0.99999f);
            }
        }
        math::VEC3Transform(worldHit, &toWorld, hit);
    }
    return nearest;
}

float crossCheckCube(const math::MTX34& toWorld, const PostFieldInfo* info, const math::VEC3& current,
                     const math::VEC3& previous, math::VEC3* direction, math::VEC3* velocity, math::VEC3* hit,
                     math::VEC3* worldHit) {
    float nearest = NO_HIT;
    float positiveX = nearest;
    float negativeX = nearest;
    float positiveY = nearest;
    float negativeY = nearest;
    float positiveZ = nearest;
    float negativeZ = nearest;
    math::VEC3 faceHit;
    float time;

    time = (1.0f - previous.x) / direction->x;
    if (time > 0.0f && time <= ALMOST_ONE) {
        math::VEC3Lerp(&faceHit, &previous, &current, time);
        if (math::FAbs(faceHit.y) <= ALMOST_ONE && math::FAbs(faceHit.z) <= ALMOST_ONE) {
            positiveX = time;
            if (time < nearest) {
                nearest = time;
            }
        }
    }

    time = (-1.0f - previous.x) / direction->x;
    if (time > 0.0f && time <= ALMOST_ONE) {
        math::VEC3Lerp(&faceHit, &previous, &current, time);
        if (math::FAbs(faceHit.y) <= ALMOST_ONE && math::FAbs(faceHit.z) <= ALMOST_ONE) {
            negativeX = time;
            if (time < nearest) {
                nearest = time;
            }
        }
    }

    time = (1.0f - previous.y) / direction->y;
    if (time > 0.0f && time <= ALMOST_ONE) {
        math::VEC3Lerp(&faceHit, &previous, &current, time);
        if (math::FAbs(faceHit.x) <= ALMOST_ONE && math::FAbs(faceHit.z) <= ALMOST_ONE) {
            positiveY = time;
            if (time < nearest) {
                nearest = time;
            }
        }
    }

    time = (-1.0f - previous.y) / direction->y;
    if (time > 0.0f && time <= ALMOST_ONE) {
        math::VEC3Lerp(&faceHit, &previous, &current, time);
        if (math::FAbs(faceHit.x) <= ALMOST_ONE && math::FAbs(faceHit.z) <= ALMOST_ONE) {
            negativeY = time;
            if (time < nearest) {
                nearest = time;
            }
        }
    }

    time = (1.0f - previous.z) / direction->z;
    if (time > 0.0f && time <= ALMOST_ONE) {
        math::VEC3Lerp(&faceHit, &previous, &current, time);
        if (math::FAbs(faceHit.x) <= ALMOST_ONE && math::FAbs(faceHit.y) <= ALMOST_ONE) {
            positiveZ = time;
            if (time < nearest) {
                nearest = time;
            }
        }
    }

    time = (-1.0f - previous.z) / direction->z;
    if (time > 0.0f && time <= ALMOST_ONE) {
        math::VEC3Lerp(&faceHit, &previous, &current, time);
        if (math::FAbs(faceHit.x) <= ALMOST_ONE && math::FAbs(faceHit.y) <= ALMOST_ONE) {
            negativeZ = time;
            if (time < nearest) {
                nearest = time;
            }
        }
    }

    if (NO_HIT == nearest) {
        return NO_HIT;
    }
    hit->x = previous.x + nearest * (current.x - previous.x);
    hit->y = previous.y + nearest * (current.y - previous.y);
    hit->z = previous.z + nearest * (current.z - previous.z);
    math::VEC3Transform(worldHit, &toWorld, hit);

    if (info->flags & PostFieldInfo::REFLECT) {
        if (math::FAbs(positiveX - nearest) <= FLT_EPSILON || math::FAbs(negativeX - nearest) <= FLT_EPSILON) {
            velocity->x *= -1.0f;
            direction->x *= -1.0f;
        }
        if (math::FAbs(positiveY - nearest) <= FLT_EPSILON || math::FAbs(negativeY - nearest) <= FLT_EPSILON) {
            velocity->y *= -1.0f;
            direction->y *= -1.0f;
        }
        if (math::FAbs(positiveZ - nearest) <= FLT_EPSILON || math::FAbs(negativeZ - nearest) <= FLT_EPSILON) {
            velocity->z *= -1.0f;
            direction->z *= -1.0f;
        }
        if (math::FAbs(positiveX - nearest) <= FLT_EPSILON) {
            hit->x = 1.0f;
        }
        if (math::FAbs(negativeX - nearest) <= FLT_EPSILON) {
            hit->x = -1.0f;
        }
        if (math::FAbs(positiveY - nearest) <= FLT_EPSILON) {
            hit->y = 1.0f;
        }
        if (math::FAbs(negativeY - nearest) <= FLT_EPSILON) {
            hit->y = -1.0f;
        }
        if (math::FAbs(positiveZ - nearest) <= FLT_EPSILON) {
            hit->z = 1.0f;
        }
        if (math::FAbs(negativeZ - nearest) <= FLT_EPSILON) {
            hit->z = -1.0f;
        }
    }
    return nearest;
}

static inline int GetTypePosition(u8 shape, const math::VEC3& position, u8 option) {
    switch (shape) {
    case PostFieldInfo::SHAPE_PLANE:
        return GetTypePositionPlane(position, option);
    case PostFieldInfo::SHAPE_RECTANGLE:
        return GetTypePositionRectangle(position, option);
    case PostFieldInfo::SHAPE_CIRCLE:
        return GetTypePositionCircle(position, option);
    case PostFieldInfo::SHAPE_CUBE:
        return GetTypePositionCube(position, option);
    case PostFieldInfo::SHAPE_SPHERE:
        return GetTypePositionSphere(position, option);
    case PostFieldInfo::SHAPE_CYLINDER:
        return GetTypePositionCylinder(position, option);
    }
    return POSITION_ON_SURFACE;
}

int crossCheck(const math::MTX34& toWorld, const math::MTX34& toWorldRotation, const PostFieldInfo* info,
               EmitterResource* resource, Particle* particle, const math::VEC3& previous, const math::VEC3& current,
               math::VEC3 velocity, bool* isKilled, math::VEC3* hit, math::VEC3* worldHit, math::VEC3* newPosition,
               math::VEC3* newVelocity) {
    GetTypePosition(info->shape, current, info->option);
    math::VEC3 direction;
    math::VEC3Sub(&direction, &current, &previous);

    float time = NO_HIT;
    switch (info->shape) {
    case PostFieldInfo::SHAPE_PLANE:
        time = crossCheckPlane(toWorld, info, current, previous, &direction, &velocity, hit, worldHit);
        break;
    case PostFieldInfo::SHAPE_RECTANGLE:
        time = crossCheckRectangle(toWorld, info, current, previous, &direction, &velocity, hit, worldHit);
        break;
    case PostFieldInfo::SHAPE_CIRCLE:
        time = crossCheckCircle(toWorld, info, current, previous, &direction, &velocity, hit, worldHit);
        break;
    case PostFieldInfo::SHAPE_CUBE:
        time = crossCheckCube(toWorld, info, current, previous, &direction, &velocity, hit, worldHit);
        break;
    case PostFieldInfo::SHAPE_SPHERE:
        time = crossCheckSphere(toWorld, info, current, previous, &direction, &velocity, hit, worldHit);
        break;
    case PostFieldInfo::SHAPE_CYLINDER:
        time = crossCheckCylinder(toWorld, info, current, previous, &direction, &velocity, hit, worldHit);
        break;
    }
    if (time > 1.5f) {
        return false;
    }

    if ((info->flags & PostFieldInfo::REFLECT) || (info->flags & PostFieldInfo::CHANGE_SPEED)) {
        math::VEC3Transform(newVelocity, &toWorldRotation, &velocity);
        newVelocity->x *= info->collisionScale.x;
        newVelocity->y *= info->collisionScale.y;
        newVelocity->z *= info->collisionScale.z;
        math::VEC3 remaining;
        math::VEC3Scale(&remaining, &direction, 1.0f - time);
        math::VEC3Transform(&remaining, &toWorldRotation, &remaining);
        remaining.x *= info->collisionScale.x;
        remaining.y *= info->collisionScale.y;
        remaining.z *= info->collisionScale.z;
        math::VEC3Add(newPosition, worldHit, &remaining);
    } else {
        math::VEC3Transform(newVelocity, &toWorldRotation, &velocity);
        math::VEC3Transform(newPosition, &toWorld, &current);
    }

    if (info->flags & PostFieldInfo::KILL) {
        *isKilled = true;
        *newPosition = *worldHit;
    }
    if ((info->flags & PostFieldInfo::CREATE_PARTICLE) && resource != NULL) {
        particle->manager->emitter->effect->system->creationQueue.AddParticleCreation(
            &info->inherit, particle, resource, particle->remainingCalcs, worldHit, NULL);
    }
    if ((info->flags & PostFieldInfo::CREATE_EMITTER) && resource != NULL) {
        particle->manager->emitter->effect->system->creationQueue.AddEmitterCreation(
            &info->inherit, particle, resource, particle->remainingCalcs, worldHit, NULL);
    }
    return true;
}

int CalcPostFieldParticle(Particle* particle, const PostFieldTransform* transform, PostFieldInfo* info,
                          EmitterResource* resource, const math::MTX34* emitterMtx, const math::MTX34* globalToLocal,
                          const math::VEC3* previousPosition, math::VEC3 positionChange, math::VEC3* velocity,
                          bool* isKilled) {
    math::MTX34 toWorld;
    math::MTX34 rotation;
    math::MTX34 toWorldRotation;
    math::MTX34 toShape;
    math::MTX34 toShapeRotation;
    u8 state;
    u8 previousState;
    float speedSq;
    int bounce;

    math::MTX34Identity(&toWorld);
    MTX34ScaleNonZero(&toWorld, &transform->scale, &toWorld);
    PSMTX34RotXYZRad(&rotation, transform->rotation.x, transform->rotation.y, transform->rotation.z);
    math::MTX34Mult(&toWorld, &rotation, &toWorld);
    math::MTX34Trans(&toWorld, &transform->translation, &toWorld);
    if (info->flags & PostFieldInfo::FOLLOW_EMITTER) {
        math::VEC3 emitterPosition(emitterMtx->m[0][3], emitterMtx->m[1][3], emitterMtx->m[2][3]);
        math::MTX34Trans(&toWorld, &emitterPosition, &toWorld);
    }
    math::MTX34Mult(&toWorld, globalToLocal, &toWorld);

    toWorldRotation = toWorld;
    toWorldRotation.m[0][3] = 0.0f;
    toWorldRotation.m[1][3] = 0.0f;
    toWorldRotation.m[2][3] = 0.0f;
    math::MTX34Inv(&toShape, &toWorld);
    toShapeRotation = toShape;
    toShapeRotation.m[0][3] = 0.0f;
    toShapeRotation.m[1][3] = 0.0f;
    toShapeRotation.m[2][3] = 0.0f;

    math::VEC3 localPosition;
    math::VEC3 localNext;
    math::VEC3 localVelocity;
    math::VEC3Transform(&localPosition, &toShape, previousPosition);
    state = GetTypePosition(info->shape, localPosition, info->option);
    previousState = particle->parameter.collisionStatus;
    particle->parameter.collisionStatus = state;

    speedSq = math::VEC3LenSq(velocity);
    switch (info->speedMode) {
    case PostFieldInfo::SPEED_LIMIT:
        if (speedSq > info->speedLimit * info->speedLimit) {
            Normalize(velocity, velocity);
            math::VEC3Scale(velocity, velocity, info->speedLimit);
        }
        break;
    case PostFieldInfo::SPEED_KILL:
        if (speedSq > info->speedLimit * info->speedLimit) {
            *isKilled = true;
        }
        break;
    }
    if (*isKilled) {
        return true;
    }
    if (particle->tick < info->startAge) {
        return true;
    }
    if (info->flags == 0) {
        return true;
    }

    switch (static_cast<u32>(info->collisionMode)) {
    case PostFieldInfo::COLLISION_INSIDE:
        if (state != POSITION_INSIDE) {
            return true;
        }
    case PostFieldInfo::COLLISION_OUTSIDE:
        if (info->collisionMode == PostFieldInfo::COLLISION_OUTSIDE && state != POSITION_OUTSIDE) {
            return true;
        }
        if (info->flags & PostFieldInfo::CHANGE_SPEED) {
            positionChange.x *= info->collisionScale.x;
            positionChange.y *= info->collisionScale.y;
            positionChange.z *= info->collisionScale.z;
            velocity->x *= info->collisionScale.x;
            velocity->y *= info->collisionScale.y;
            velocity->z *= info->collisionScale.z;
            switch (info->speedMode) {
            case PostFieldInfo::SPEED_LIMIT:
                if (math::VEC3LenSq(velocity) > info->speedLimit * info->speedLimit) {
                    Normalize(velocity, velocity);
                    math::VEC3Scale(velocity, velocity, info->speedLimit);
                }
                break;
            case PostFieldInfo::SPEED_KILL:
                if (math::VEC3LenSq(velocity) > info->speedLimit * info->speedLimit) {
                    *isKilled = true;
                }
                break;
            }
        }
        if (info->flags & PostFieldInfo::KILL) {
            *isKilled = true;
        }
        if ((info->flags & PostFieldInfo::CREATE_PARTICLE) && resource != NULL) {
            particle->manager->emitter->effect->system->creationQueue.AddParticleCreation(
                &info->inherit, particle, resource, particle->remainingCalcs, NULL, NULL);
        }
        if ((info->flags & PostFieldInfo::CREATE_EMITTER) && resource != NULL) {
            particle->manager->emitter->effect->system->creationQueue.AddEmitterCreation(
                &info->inherit, particle, resource, particle->remainingCalcs, NULL, NULL);
        }
        return true;
    }

    localNext.x = previousPosition->x + particle->parameter.momentum * (positionChange.x + velocity->x);
    localNext.y = previousPosition->y + particle->parameter.momentum * (positionChange.y + velocity->y);
    localNext.z = previousPosition->z + particle->parameter.momentum * (positionChange.z + velocity->z);
    math::VEC3Transform(&localNext, &toShape, &localNext);
    math::VEC3Transform(&localVelocity, &toShapeRotation, velocity);

    for (bounce = 0; bounce < 5; bounce++) {
        math::VEC3 hit(0.0f, 0.0f, 0.0f);
        math::VEC3 worldHit(0.0f, 0.0f, 0.0f);
        math::VEC3 newPosition(0.0f, 0.0f, 0.0f);
        math::VEC3 newVelocity(0.0f, 0.0f, 0.0f);
        int hasHit;
        if (math::VEC3DistSq(&localPosition, &localNext) < FLT_EPSILON * FLT_EPSILON) {
            hasHit = false;
        } else {
            hasHit = crossCheck(toWorld, toWorldRotation, info, resource, particle, localPosition, localNext,
                                localVelocity, isKilled, &hit, &worldHit, &newPosition, &newVelocity);
        }

        if (hasHit) {
            particle->parameter.position = newPosition;
            particle->parameter.velocity = newVelocity;
            particle->parameter.collisionStatus |= 0x80;
            if (*isKilled) {
                return false;
            }
            state = POSITION_ON_SURFACE;
            localPosition = hit;
            math::VEC3Transform(&localNext, &toShape, &newPosition);
            math::VEC3Transform(&localVelocity, &toShapeRotation, &newVelocity);
        } else {
            if (bounce == 0) {
                // Without a hit, it can still be in the other side since the last time
                if (particle->tick > info->startAge &&
                    ((previousState == POSITION_INSIDE &&
                      (state == POSITION_OUTSIDE || state == POSITION_ON_SURFACE)) ||
                     (previousState == POSITION_OUTSIDE &&
                      (state == POSITION_ON_SURFACE || state == POSITION_INSIDE)))) {
                    if (info->flags & PostFieldInfo::KILL) {
                        *isKilled = true;
                    }
                    if ((info->flags & PostFieldInfo::CREATE_PARTICLE) && resource != NULL) {
                        particle->manager->emitter->effect->system->creationQueue.AddParticleCreation(
                            &info->inherit, particle, resource, particle->remainingCalcs, NULL, NULL);
                    }
                    if ((info->flags & PostFieldInfo::CREATE_EMITTER) && resource != NULL) {
                        particle->manager->emitter->effect->system->creationQueue.AddEmitterCreation(
                            &info->inherit, particle, resource, particle->remainingCalcs, NULL, NULL);
                    }
                }
                return true;
            }
            switch (info->speedMode) {
            case PostFieldInfo::SPEED_LIMIT:
                if (math::VEC3LenSq(&particle->parameter.velocity) > info->speedLimit * info->speedLimit) {
                    Normalize(&particle->parameter.velocity, &particle->parameter.velocity);
                    math::VEC3Scale(&particle->parameter.velocity, &particle->parameter.velocity, info->speedLimit);
                }
                break;
            case PostFieldInfo::SPEED_KILL:
                if (math::VEC3LenSq(&particle->parameter.velocity) > info->speedLimit * info->speedLimit) {
                    *isKilled = true;
                }
                break;
            }
            return false;
        }
    }
    *isKilled = true;
    return false;
}

} // namespace ef
} // namespace nw4r
