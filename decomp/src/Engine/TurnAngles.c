#include "Engine/Matrix.h"
#include "Game/Motion.h"
#include "Sdk/MTX.h"

/* Quaternions to three angles and back. */

/* w is of no use. */
void fn_7F113F90(Vec4* to, const Vec4* rotation) {
    Matrix matrix;
    Vec4 cosines, sines;
    f32 square;

    fn_7F113430(&matrix, rotation);
    sines.z = -matrix.mRow[1].x;
    square = sines.z * sines.z;
    cosines.z = SqrtAbs(1.0f - square);
    if (sines.z != 1.0f && sines.z != -1.0f) {
        sines.x = matrix.mRow[1].z;
        cosines.x = matrix.mRow[1].y;
        sines.y = matrix.mRow[2].x;
        cosines.y = matrix.mRow[0].x;
    } else {
        cosines.x = matrix.mRow[0].y;
        sines.x = -matrix.mRow[2].y;
        cosines.y = 1.0f;
        sines.y = 0.0f;
    }
    fn_7F10F6E8(to, &sines, &cosines);
}

void fn_7F11406C(Vec4* to, Vec4* angles) {
    Vec4 v, half;
    f32 cx, cy, cz, sx, sy, sz;

    half.x = angles->x / 2.0f;
    half.y = angles->y / 2.0f;
    half.z = angles->z / 2.0f;
    fn_7F10F68C(&v, &half);
    cx = v.x;
    cy = v.y;
    cz = v.z;
    fn_7F10F630(&v, &half);
    sx = v.x;
    sy = v.y;
    sz = v.z;
    to->w = cz * (cx * cy) + sz * (sx * sy);
    to->x = cz * (sx * cy) - sz * (cx * sy);
    to->y = cz * (cx * sy) - sz * (sx * cy);
    to->z = sz * (cx * cy) + cz * (sx * sy);
}
