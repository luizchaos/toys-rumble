#include "nw4r/math.h"

namespace nw4r {
namespace math {

namespace {

template <typename T> inline void Swap(T& a, T& b) {
    T old = a;
    a = b;
    b = old;
}

float sEpsilon = 0.0001f;

} // namespace

void PLANE::Set(const VEC3* p0, const VEC3* p1, const VEC3* p2) {
    VEC3 side0;
    VEC3 side1;
    VEC3 cross;
    VEC3Sub(&side0, p2, p0);
    VEC3Sub(&side1, p1, p0);
    VEC3Normalize(&normal, VEC3Cross(&cross, &side0, &side1));
    distance = -VEC3Dot(&normal, p0);
}

void AABB::Set(const VEC3* points, unsigned int count) {
    min = points[0];
    max = points[0];
    for (unsigned int i = 1; i < count; i++) {
        if (points[i].x < min.x) {
            min.x = points[i].x;
        } else if (points[i].x > max.x) {
            max.x = points[i].x;
        }
        if (points[i].y < min.y) {
            min.y = points[i].y;
        } else if (points[i].y > max.y) {
            max.y = points[i].y;
        }
        if (points[i].z < min.z) {
            min.z = points[i].z;
        } else if (points[i].z > max.z) {
            max.z = points[i].z;
        }
    }
}

// The box that has `box` inside, after `matrix`
void AABB::Set(const AABB* box, const MTX34* matrix) {
    float x0, y0, z0;
    float x1, y1, z1;
    float a0, a1;
    float b0, b1;

    x0 = matrix->m[0][0] * box->min.x + matrix->m[0][3];
    x1 = matrix->m[0][0] * box->max.x + matrix->m[0][3];
    a0 = matrix->m[0][1] * box->min.y;
    a1 = matrix->m[0][1] * box->max.y;
    b0 = matrix->m[0][2] * box->min.z;
    b1 = matrix->m[0][2] * box->max.z;
    if (x0 > x1) {
        Swap(x0, x1);
    }
    if (a0 < a1) {
        x0 += a0;
        x1 += a1;
    } else {
        x0 += a1;
        x1 += a0;
    }
    if (b0 < b1) {
        x0 += b0;
        x1 += b1;
    } else {
        x0 += b1;
        x1 += b0;
    }

    y0 = matrix->m[1][0] * box->min.x + matrix->m[1][3];
    y1 = matrix->m[1][0] * box->max.x + matrix->m[1][3];
    a0 = matrix->m[1][1] * box->min.y;
    a1 = matrix->m[1][1] * box->max.y;
    b0 = matrix->m[1][2] * box->min.z;
    b1 = matrix->m[1][2] * box->max.z;
    if (y0 > y1) {
        Swap(y0, y1);
    }
    if (a0 < a1) {
        y0 += a0;
        y1 += a1;
    } else {
        y0 += a1;
        y1 += a0;
    }
    if (b0 < b1) {
        y0 += b0;
        y1 += b1;
    } else {
        y0 += b1;
        y1 += b0;
    }

    z0 = matrix->m[2][0] * box->min.x + matrix->m[2][3];
    z1 = matrix->m[2][0] * box->max.x + matrix->m[2][3];
    a0 = matrix->m[2][1] * box->min.y;
    a1 = matrix->m[2][1] * box->max.y;
    b0 = matrix->m[2][2] * box->min.z;
    b1 = matrix->m[2][2] * box->max.z;
    if (z0 > z1) {
        Swap(z0, z1);
    }
    if (a0 < a1) {
        z0 += a0;
        z1 += a1;
    } else {
        z0 += a1;
        z1 += a0;
    }
    if (b0 < b1) {
        z0 += b0;
        z1 += b1;
    } else {
        z0 += b1;
        z1 += b0;
    }

    min.x = x0;
    min.y = y0;
    min.z = z0;
    max.x = x1;
    max.y = y1;
    max.z = z1;
}

void SPHERE::Set(const VEC3* points, unsigned int count) {
    AABB box;
    box.Set(points, count);
    VEC3 middle;
    VEC3Add(&middle, &box.min, &box.max);
    VEC3Scale(&middle, &middle, 0.5f);

    float farthest = 0.0f;
    for (unsigned int i = 0; i < count; i++) {
        float distance = VEC3DistSq(&middle, &points[i]);
        if (distance > farthest) {
            farthest = distance;
        }
    }
    center = middle;
    radius = FSqrt(farthest);
}

void FRUSTUM::Set(float fovY, float aspect, float near, float far, const MTX34& camera) {
    float tangent = TanDeg(fovY * 0.5f);
    float y = tangent * near;
    float x = y * aspect;
    Set(y, -y, -x, x, near, far, camera);
}

void FRUSTUM::Set(float top, float bottom, float left, float right, float near, float far, const MTX34& camera) {
    MTX34 inverse;
    MTX34Inv(&inverse, &camera);
    MTX34Copy(&camera_, &camera);

    VEC3 eye(0.0f, 0.0f, 0.0f);
    VEC3 points[POINT_COUNT];
    float scale = far / near;
    points[NEAR_LEFT_TOP].x = left;
    points[NEAR_LEFT_TOP].y = top;
    points[NEAR_LEFT_TOP].z = -near;
    points[NEAR_RIGHT_TOP].x = right;
    points[NEAR_RIGHT_TOP].y = top;
    points[NEAR_RIGHT_TOP].z = -near;
    points[NEAR_RIGHT_BOTTOM].x = right;
    points[NEAR_RIGHT_BOTTOM].y = bottom;
    points[NEAR_RIGHT_BOTTOM].z = -near;
    points[NEAR_LEFT_BOTTOM].x = left;
    points[NEAR_LEFT_BOTTOM].y = bottom;
    points[NEAR_LEFT_BOTTOM].z = -near;
    points[FAR_LEFT_TOP].x = scale * left;
    points[FAR_LEFT_TOP].y = scale * top;
    points[FAR_LEFT_TOP].z = -far;
    points[FAR_RIGHT_TOP].x = scale * right;
    points[FAR_RIGHT_TOP].y = scale * top;
    points[FAR_RIGHT_TOP].z = -far;
    points[FAR_RIGHT_BOTTOM].x = scale * right;
    points[FAR_RIGHT_BOTTOM].y = scale * bottom;
    points[FAR_RIGHT_BOTTOM].z = -far;
    points[FAR_LEFT_BOTTOM].x = scale * left;
    points[FAR_LEFT_BOTTOM].y = scale * bottom;
    points[FAR_LEFT_BOTTOM].z = -far;

    // First as the camera sees them, and then in the world
    nearZ_ = -near;
    farZ_ = -far;
    left_.Set(&eye, &points[NEAR_LEFT_BOTTOM], &points[NEAR_LEFT_TOP]);
    right_.Set(&eye, &points[NEAR_RIGHT_TOP], &points[NEAR_RIGHT_BOTTOM]);
    top_.Set(&eye, &points[NEAR_LEFT_TOP], &points[NEAR_RIGHT_TOP]);
    bottom_.Set(&eye, &points[NEAR_RIGHT_BOTTOM], &points[NEAR_LEFT_BOTTOM]);
    for (int i = 0; i < POINT_COUNT; i++) {
        VEC3Transform(&points[i], &inverse, &points[i]);
    }
    VEC3Transform(&eye, &inverse, &eye);
    box_.Set(points, POINT_COUNT);
    planes_[PLANE_LEFT].Set(&eye, &points[NEAR_LEFT_BOTTOM], &points[NEAR_LEFT_TOP]);
    planes_[PLANE_RIGHT].Set(&eye, &points[NEAR_RIGHT_TOP], &points[NEAR_RIGHT_BOTTOM]);
    planes_[PLANE_NEAR].Set(&points[NEAR_LEFT_TOP], &points[NEAR_RIGHT_TOP], &points[NEAR_RIGHT_BOTTOM]);
    planes_[PLANE_FAR].Set(&points[FAR_LEFT_TOP], &points[FAR_LEFT_BOTTOM], &points[FAR_RIGHT_BOTTOM]);
    planes_[PLANE_TOP].Set(&eye, &points[NEAR_LEFT_TOP], &points[NEAR_RIGHT_TOP]);
    planes_[PLANE_BOTTOM].Set(&eye, &points[NEAR_RIGHT_BOTTOM], &points[NEAR_LEFT_BOTTOM]);
}

IntersectionResult IntersectionLine3Plane(const LINE3* line, const PLANE* plane, float* t, VEC3* point) {
    float slope = VEC3Dot(&line->direction, &plane->normal);
    if (FAbs(slope) < sEpsilon) {
        if (FAbs(VEC3Dot(&plane->normal, &line->point) + plane->distance) < sEpsilon) {
            return INTERSECTION_LINE3_ON_PLANE;
        }
        return INTERSECTION_NONE;
    }
    if (point != NULL || t != NULL) {
        float position = -(VEC3Dot(&plane->normal, &line->point) + plane->distance) / slope;
        if (point != NULL) {
            VEC3 offset;
            VEC3Scale(&offset, &line->direction, position);
            VEC3Add(point, &line->point, &offset);
        }
        if (t != NULL) {
            *t = position;
        }
    }
    return INTERSECTION_1;
}

IntersectionResult IntersectionRay3Plane(const RAY3* ray, const PLANE* plane, float* t, VEC3* point) {
    float position;
    VEC3 linePoint;
    IntersectionResult result = IntersectionLine3Plane(reinterpret_cast<const LINE3*>(ray), plane, &position,
                                                       point != NULL ? &linePoint : NULL);
    if (result == INTERSECTION_1) {
        if (position >= 0.0f) {
            if (t != NULL) {
                *t = position;
            }
            if (point != NULL) {
                *point = linePoint;
            }
        } else {
            result = INTERSECTION_NONE;
        }
    }
    return result;
}

bool IntersectionAABB(const AABB* a, const AABB* b) {
    if (a->min.x > b->max.x || b->min.x > a->max.x || a->min.y > b->max.y || b->min.y > a->max.y ||
        a->min.z > b->max.z || b->min.z > a->max.z) {
        return false;
    }
    return true;
}

// The normals look to the outside. For each plane, only two corners of the box matter.
IntersectionResult FRUSTUM::IntersectAABB_Ex(const AABB* box) const {
    if (!IntersectionAABB(box, &box_)) {
        return INTERSECTION_OUTSIDE;
    }
    IntersectionResult result = INTERSECTION_INSIDE;
    VEC3 nearest;
    VEC3 farthest;
    for (int i = 0; i < PLANE_COUNT; i++) {
        if (planes_[i].normal.x >= 0.0f) {
            nearest.x = box->min.x;
            farthest.x = box->max.x;
        } else {
            nearest.x = box->max.x;
            farthest.x = box->min.x;
        }
        if (planes_[i].normal.y >= 0.0f) {
            nearest.y = box->min.y;
            farthest.y = box->max.y;
        } else {
            nearest.y = box->max.y;
            farthest.y = box->min.y;
        }
        if (planes_[i].normal.z >= 0.0f) {
            nearest.z = box->min.z;
            farthest.z = box->max.z;
        } else {
            nearest.z = box->max.z;
            farthest.z = box->min.z;
        }
        if (planes_[i].Test(nearest) > 0.0f) {
            return INTERSECTION_OUTSIDE;
        }
        if (planes_[i].Test(farthest) > 0.0f) {
            result = INTERSECTION_INTERSECT;
        }
    }
    return result;
}

} // namespace math
} // namespace nw4r
