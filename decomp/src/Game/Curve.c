#include "Engine/Matrix.h"
#include "Game/Limb.h"

/* Hermite's cubic curves. */

static Matrix kHermite = {{{2.0f, -2.0f, 1.0f, 1.0f}, {-3.0f, 3.0f, -2.0f, -1.0f}, {0.0f, 0.0f, 1.0f, 0.0f}, {1.0f, 0.0f, 0.0f, 0.0f}}};

void fn_7F10F018(Vec4* to, Vec4* from, Vec4* end, Vec4* leaving, Vec4* arriving, f32 t) {
    Matrix curve;
    Vec4 powers;

    powers.y = t * t;
    powers.x = t * powers.y;
    powers.z = t;
    powers.w = 1.0f;
    curve.mRow[0] = *from;
    curve.mRow[1] = *end;
    curve.mRow[2] = *leaving;
    curve.mRow[3] = *arriving;
    PSMTX44Concat(&kHermite, &curve, &curve);
    MatrixApply(&curve, &powers, to);
}

/* The same with longer or shorter directions. */
void fn_7F10F10C(Vec4* to, Vec4* from, Vec4* end, Vec4* leaving, Vec4* arriving, f32 t, f32 scale) {
    Matrix curve;
    Vec4 powers;

    powers.y = t * t;
    powers.x = t * powers.y;
    powers.z = t;
    powers.w = 1.0f;
    curve.mRow[0] = *from;
    curve.mRow[1] = *end;
    curve.mRow[2] = *leaving;
    curve.mRow[3] = *arriving;
    curve.mRow[2].x *= scale;
    curve.mRow[2].y *= scale;
    curve.mRow[2].z *= scale;
    curve.mRow[2].w *= scale;
    curve.mRow[3].x *= scale;
    curve.mRow[3].y *= scale;
    curve.mRow[3].z *= scale;
    curve.mRow[3].w *= scale;
    PSMTX44Concat(&kHermite, &curve, &curve);
    MatrixApply(&curve, &powers, to);
}
