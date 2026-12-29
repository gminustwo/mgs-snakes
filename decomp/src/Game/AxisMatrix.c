#include "Game/AxisMatrix.h"
#include "Engine/Matrix.h"

void MatrixAlong(Matrix* to, Vec4* direction, Vec4* place, s32 axes) {
    Vec4 ways[3];
    Vec4 up = {0.0f, -1.0f, 0.0f, 0.0f};

    VecNormalize(direction, &ways[0]);
    fn_7F1156FC(&ways[1], &up, direction);
    VecNormalize(&ways[1], &ways[1]);
    fn_7F1156FC(&ways[2], &ways[1], &ways[0]);
    to->mRow[2] = ways[axes & 3];
    to->mRow[1] = ways[axes / 4 & 3];
    to->mRow[0] = ways[axes / 16 & 3];
    to->mRow[3] = *place;
    to->mRow[3].w = 1.0f;
}

void MatrixAlongX(Matrix* to, Vec4* direction, Vec4* place, s32 up) {
    Vec4* x = &to->mRow[0];
    Vec4* y = &to->mRow[1];
    Vec4* z = &to->mRow[2];
    Vec4 way = {0.0f, 0.0f, 0.0f, 0.0f};

    ((f32*)&way)[up & 3] = up & 0x10 ? -1.0f : 1.0f;
    VecNormalize(direction, x);
    fn_7F1156FC(y, &way, direction);
    VecNormalize(y, y);
    fn_7F1156FC(z, y, x);
    if (place != NULL) {
        to->mRow[3] = *place;
    }
    to->mRow[3].w = 1.0f;
}
