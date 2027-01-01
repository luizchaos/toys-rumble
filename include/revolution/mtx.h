#ifndef REVOLUTION_MTX_H
#define REVOLUTION_MTX_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct Quaternion {
    f32 x;
    f32 y;
    f32 z;
    f32 w;
} Quaternion;

typedef struct Vec {
    f32 x;
    f32 y;
    f32 z;
} Vec;

// Rows first. A 3x4 matrix has the translation in its last column and an implied last row of 0, 0, 0, 1.
typedef f32 Mtx[3][4];
typedef f32 Mtx44[4][4];

#define MTX_DEG_TO_RAD(degrees) ((degrees) * 0.01745329252f)

// PS: written with paired singles, the two-float registers of the processor. C: plain C.

void PSMTXIdentity(Mtx m);
void PSMTXQuat(Mtx m, const Quaternion* q);
void C_QUATMtx(Quaternion* q, const Mtx m);
void C_QUATSlerp(const Quaternion* a, const Quaternion* b, Quaternion* out, f32 t);
void PSMTXCopy(const Mtx src, Mtx dst);
void PSMTXConcat(const Mtx a, const Mtx b, Mtx dst);
void PSMTXConcatArray(const Mtx a, const Mtx* src, Mtx* dst, u32 count);
u32 PSMTXInverse(const Mtx src, Mtx dst);
void PSMTXRotRad(Mtx m, char axis, f32 radians);
void PSMTXRotTrig(Mtx m, char axis, f32 sine, f32 cosine);
void PSMTXRotAxisRad(Mtx m, const Vec* axis, f32 radians);
void PSMTXTrans(Mtx m, f32 x, f32 y, f32 z);
void PSMTXTransApply(const Mtx src, Mtx dst, f32 x, f32 y, f32 z);
void PSMTXScale(Mtx m, f32 x, f32 y, f32 z);
void PSMTXScaleApply(const Mtx src, Mtx dst, f32 x, f32 y, f32 z);
void C_MTXLookAt(Mtx m, const Vec* camera, const Vec* up, const Vec* target);
void C_MTXLightFrustum(Mtx m, f32 top, f32 bottom, f32 left, f32 right, f32 nearZ, f32 scaleS, f32 scaleT, f32 transS,
                       f32 transT);
void C_MTXLightPerspective(Mtx m, f32 fovY, f32 aspect, f32 scaleS, f32 scaleT, f32 transS, f32 transT);
void C_MTXLightOrtho(Mtx m, f32 top, f32 bottom, f32 left, f32 right, f32 scaleS, f32 scaleT, f32 transS, f32 transT);

void PSMTXMultVec(const Mtx m, const Vec* src, Vec* dst);
void PSMTXMultVecArray(const Mtx m, const Vec* src, Vec* dst, u32 count);
void PSMTXMultVecSR(const Mtx m, const Vec* src, Vec* dst);

void C_MTXFrustum(Mtx44 m, f32 top, f32 bottom, f32 left, f32 right, f32 nearZ, f32 farZ);
void C_MTXPerspective(Mtx44 m, f32 fovY, f32 aspect, f32 nearZ, f32 farZ);
void C_MTXOrtho(Mtx44 m, f32 top, f32 bottom, f32 left, f32 right, f32 nearZ, f32 farZ);

void PSVECAdd(const Vec* a, const Vec* b, Vec* dst);
void PSVECNormalize(const Vec* src, Vec* dst);
f32 PSVECMag(const Vec* v);
f32 PSVECDotProduct(const Vec* a, const Vec* b);
void PSVECCrossProduct(const Vec* a, const Vec* b, Vec* dst);
void C_VECHalfAngle(const Vec* a, const Vec* b, Vec* half);
f32 PSVECSquareDistance(const Vec* a, const Vec* b);

#ifdef __cplusplus
}
#endif

#endif
