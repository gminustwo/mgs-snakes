#ifndef ENGINE_MATRIX_H
#define ENGINE_MATRIX_H

#include "Sdk/MTX.h"

/* The engine's own matrices (Engine/Math.h): row vectors, the last row is the place. First what they are given, then where it goes,
   which may be the same. Angles are radians. */
void MatrixApply(const Matrix* by, const Vec4* from, Vec4* to);             /* all four */
void MatrixApplyDirection(const Matrix* by, const Vec4* from, Vec4* to);    /* without the place */
u32 MatrixInvert(const Matrix* from, Matrix* to);
void MatrixTurnX(const Matrix* from, Matrix* to, f32 angle);                /* about its own axes */
void MatrixTurnY(const Matrix* from, Matrix* to, f32 angle);
void MatrixTurnZ(const Matrix* from, Matrix* to, f32 angle);
void MatrixToMtx(const Matrix* from, Mtx to);                               /* as the graphics library has them */
void MatrixTurned(const Matrix* from, Matrix* to);                          /* rows and columns swapped */
void MatrixTranspose(const void* from, Matrix* to);                         /* the same again */
void fn_7F113430(Matrix* to, const Vec4* rotation);                         /* of a quaternion */
void fn_7F11365C(Vec4* to, const Matrix* from);                             /* the quaternion of a matrix */
void fn_7F1139E4(Vec4* to, const Vec4* from);                               /* another quaternion (as MotionStream uses it, normalized: a guess) */
/* quaternions; more of them in Sdk/MTX.h */
void fn_7F114D04(const Vec4* a, const Vec4* b, Vec4* to);                   /* one turn and the other */
void fn_7F115048(Vec* axis, Vec4* to, f32 angle);                     /* about an axis */
f32 fn_7F1150B4(const Vec4* from, const Vec4* to, f32 most);                /* the part of the way between two that is no more than an angle */
void fn_7F11514C(const Vec4* from, const Vec4* to, Vec4* out, f32 part);    /* so far from one to the other */
void fn_7F115334(const Vec* from, const Vec* to, Vec* axis, Vec4* turn);   /* what turns one direction to another; axis: for opposite ones */
void fn_7F114E84(Mtx from, Matrix* to);                                     /* MatrixToMtx the other way */
void VecNormalize(const Vec4* from, Vec4* to);                              /* or 0, 0, 0 */
void fn_7F115684(Vec4* __restrict to, const Vec4* a, const Vec4* b);        /* each number of one times that of the other */
void fn_7F1156FC(Vec4* to, const Vec4* a, const Vec4* b);                   /* the cross product */

/* more quaternions; angles are in radians */
void fn_7F11350C(Vec4* to, const Vec4* angles);                             /* of angles about x, y and z */
void fn_7F113AB0(Vec4* to, const Vec4* a, const Vec4* b);                   /* the product */
void fn_7F113B68(Vec4* to, const Vec4* from);
void fn_7F113C18(Vec4* to, const Vec4* from, const Vec4* goal);             /* what turns one direction into the other */
void fn_7F113E2C(const Vec4* turn, Vec4* swing, Vec4* twist);
void fn_7F113F40(const Vec4* turn, Vec4* twist, Vec4* swing);
void fn_7F113F90(Vec4* to, const Vec4* rotation);                           /* its angles; w is of no use */
void fn_7F11406C(Vec4* to, Vec4* angles);                                   /* and back */
void fn_7F114FB0(const Vec4* from, Vec4* to);                               /* of an axis with the angle in w */
/* more matrices */
void fn_7F1146F0(Mtx from, Mtx to, f32 angle);
void fn_7F114954(Matrix* __restrict to, const Vec* normal, s32 isDirection, f32 x, f32 y, f32 z);   /* throws shadows on a plane */
void fn_7F114B40(const Matrix* from, Matrix* to, const Vec4* by);           /* moves it */
void MatrixPlaceCopy(const Matrix* matrix, Vec4* to);                           /* its place */
/* vectors */
f32 fn_7F114F00(const f32* a, const f32* b);                                /* a0 * b0 + a1 * b1 */
f32 fn_7F114F1C(const f32* a);                                              /* a0 * a0 + a1 * a1 */
f32 fn_7F114F34(const f32* a, const f32* b);                                /* a0 * b1 - a1 * b0 */
s8 fn_7F115490(const Vec* v);                                               /* which direction is the longest */
u8 fn_7F115568(const Vec* at, u16 count, const Vec* corners, s8 axis);      /* 1: it is between them, seen along the axis */
void fn_7F1156C8(Vec4* to, const Vec4* from, const Vec4* goal, f32 part);   /* between two points */

extern Matrix lbl_7F471C90;                                                 /* all 0; whose it is isn't known */

/* the library's */
void PSMTX44Identity(Matrix* to);
void PSMTX44Copy(const Matrix* from, Matrix* to);
void PSMTX44Concat(const Matrix* first, const Matrix* second, Matrix* to);
void MTX44Transpose(const Matrix* from, Matrix* to);
u32 MTX44Inverse(const Matrix* from, Matrix* to);                           /* 80025BE8  0: it has none */

/* a point by a matrix; its w counts as 1 */
INLINE void PointApply(Vec4* to, const Matrix* by, Vec4* point) {
    Vec4 at = *point;

    at.w = 1.0f;
    MatrixApply(by, &at, to);
}

/* a direction by a matrix: its w is 0, so the matrix' place doesn't count */
INLINE void NormalApply(Vec4* to, const Matrix* by, Vec4* normal) {
    Vec4 at = *normal;

    at.w = 0.0f;
    MatrixApply(by, &at, to);
}

INLINE void MatrixInvertTo(Matrix* to, const Matrix* from) {
    MatrixInvert(from, to);
}

void fn_7F22F07C(Matrix* to, Vec4* direction, Vec4* place);                 /* its z goes that way (a guess) */
void fn_7F22F204(Matrix* to, Vec4* direction, Vec4* up, Vec4* place);         /* the same with its y as near to up as can be; NULL: 0, 1, 0 */
void fn_7F22EFC8(Matrix* to, const Matrix* from, const Vec4* scale);        /* a copy with its columns scaled, not its place */
void fn_7F22F628(Angles* to, Vec4* direction);                              /* the angles of a direction of length 1 */
f32 fn_7F22F6C4(s32 angle);                                                 /* a sine from a table, 4096 is a full turn */
s32 fn_7F22F408(Angles* to, const Matrix* matrix);                          /* how it is turned (a guess); -2: it isn't a turn, -1: straight up */

#endif
