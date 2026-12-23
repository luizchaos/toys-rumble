#include "revolution/mtx.h"
#include <math.h>

// The projections take the camera at the origin, looking down the negative z axis, to depths from -1 to 0.

void C_MTXFrustum(Mtx44 m, f32 top, f32 bottom, f32 left, f32 right, f32 nearZ, f32 farZ) {
    f32 scale;

    scale = 1.0f / (right - left);
    m[0][0] = (2.0f * nearZ) * scale;
    m[0][1] = 0.0f;
    m[0][2] = (right + left) * scale;
    m[0][3] = 0.0f;

    scale = 1.0f / (top - bottom);
    m[1][0] = 0.0f;
    m[1][1] = (2.0f * nearZ) * scale;
    m[1][2] = (top + bottom) * scale;
    m[1][3] = 0.0f;

    m[2][0] = 0.0f;
    m[2][1] = 0.0f;
    scale = 1.0f / (farZ - nearZ);
    m[2][2] = -nearZ * scale;
    m[2][3] = -(farZ * nearZ) * scale;

    m[3][0] = 0.0f;
    m[3][1] = 0.0f;
    m[3][2] = -1.0f;
    m[3][3] = 0.0f;
}

void C_MTXPerspective(Mtx44 m, f32 fovY, f32 aspect, f32 nearZ, f32 farZ) {
    f32 angle;
    f32 cotangent;
    f32 scale;

    angle = fovY * 0.5f;
    angle = MTX_DEG_TO_RAD(angle);
    cotangent = tan(angle);
    cotangent = 1.0f / cotangent;

    m[0][0] = cotangent / aspect;
    m[0][1] = 0.0f;
    m[0][2] = 0.0f;
    m[0][3] = 0.0f;

    m[1][0] = 0.0f;
    m[1][1] = cotangent;
    m[1][2] = 0.0f;
    m[1][3] = 0.0f;

    m[2][0] = 0.0f;
    m[2][1] = 0.0f;
    scale = 1.0f / (farZ - nearZ);
    m[2][2] = -nearZ * scale;
    m[2][3] = -(farZ * nearZ) * scale;

    m[3][0] = 0.0f;
    m[3][1] = 0.0f;
    m[3][2] = -1.0f;
    m[3][3] = 0.0f;
}

void C_MTXOrtho(Mtx44 m, f32 top, f32 bottom, f32 left, f32 right, f32 nearZ, f32 farZ) {
    f32 scale;

    scale = 1.0f / (right - left);
    m[0][0] = 2.0f * scale;
    m[0][1] = 0.0f;
    m[0][2] = 0.0f;
    m[0][3] = -(right + left) * scale;

    scale = 1.0f / (top - bottom);
    m[1][0] = 0.0f;
    m[1][1] = 2.0f * scale;
    m[1][2] = 0.0f;
    m[1][3] = -(top + bottom) * scale;

    m[2][0] = 0.0f;
    m[2][1] = 0.0f;
    scale = 1.0f / (farZ - nearZ);
    m[2][2] = -1.0f * scale;
    m[2][3] = -farZ * scale;

    m[3][0] = 0.0f;
    m[3][1] = 0.0f;
    m[3][2] = 0.0f;
    m[3][3] = 1.0f;
}
