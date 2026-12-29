#ifndef SDK_MTX_H
#define SDK_MTX_H

#include "Engine/Math.h"
#include "Sdk/GX.h"

/* The library's matrices: three rows of four, the last column is the offset. */
void PSMTXIdentity(Mtx to);
void PSMTXCopy(Mtx from, Mtx to);
void PSMTXConcat(Mtx a, Mtx b, Mtx to);
u32 PSMTXInverse(Mtx from, Mtx to);             /* 0: it has none */
void PSMTXTranspose(Mtx from, Mtx to);
void PSMTXRotRad(Mtx to, char axis, f32 angle); /* 'x', 'y' or 'z' */
void PSMTXRotTrig(Mtx to, char axis, f32 sine, f32 cosine);
void PSMTXScale(Mtx to, f32 x, f32 y, f32 z);
void PSMTXTrans(Mtx to, f32 x, f32 y, f32 z);
void PSMTXTransApply(Mtx from, Mtx to, f32 x, f32 y, f32 z);            /* 800254C0  moved afterwards */
void PSMTXScaleApply(Mtx from, Mtx to, f32 x, f32 y, f32 z);            /* 80025534  scaled afterwards */
void PSMTXMultVec(Mtx by, const Vec* from, Vec* to);
void C_MTXLookAt(Mtx to, const Vec* eye, const Vec* up, const Vec* target);
void C_MTXLightFrustum(Mtx to, f32 top, f32 bottom, f32 left, f32 right, f32 zNear, f32 scaleS, f32 scaleT, f32 moveS, f32 moveT);
void C_MTXOrtho(f32 to[4][4], f32 top, f32 bottom, f32 left, f32 right, f32 zNear, f32 zFar);
void C_MTXLightPerspective(Mtx to, f32 angle, f32 aspect, f32 scaleS, f32 scaleT, f32 moveS, f32 moveT);    /* degrees */
void PSMTXQuat(Mtx to, const Vec4* from);        /* 8002558C  of a quaternion */
void C_QUATMtx(Vec4* to, Mtx from);              /* 80026218  the quaternion of a matrix */
void PSVECCrossProduct(const Vec* a, const Vec* b, Vec* to);         /* 800260FC */
void PSVECNormalize(const Vec* from, Vec* to);
f32 PSVECDotProduct(const void* a, const void* b);
f32 PSVECMag(const void* v);
f32 PSVECSquareMag(const void* v);                                     /* its square */
void PSVECAdd(const void* a, const void* b, void* to);              /* x, y, z */
void PSVECSubtract(const void* a, const void* b, void* to);         /* a - b */
f32 PSVECDistance(const void* a, const void* b);                    /* 80026160  x, y, z */
f32 PSVECSquareDistance(const void* a, const void* b);              /* 80026138  its square */
void PSVECScale(const void* from, void* to, f32 scale);
void PSVEC4Add(const void* a, const void* b, void* to);             /* and w as well; these three names are ours */
void PSVEC4Subtract(const void* a, const void* b, void* to);
void PSVEC4Scale(const void* from, void* to, f32 scale);
void PSMTX44Copy(const Matrix* from, Matrix* to);       /* four rows; more of these in Engine/Matrix.h */
u32 PSMTXInvXpose(Mtx from, Mtx to);            /* for normals; 0: it has none */
/* 1: a point is within a box, not on its sides. The corners may be given in any order. */
INLINE s32 BoxHolds(const Vec4* at, const Vec4* low, const Vec4* high) {
    Vec4 toLow, toHigh;

    PSVEC4Subtract(low, at, &toLow);
    PSVEC4Subtract(high, at, &toHigh);
    if (toLow.x * toHigh.x < 0.0f && toLow.y * toHigh.y < 0.0f && toLow.z * toHigh.z < 0.0f) {
        return 1;
    }
    return 0;
}

#endif
