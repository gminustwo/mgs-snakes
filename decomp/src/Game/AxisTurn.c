#include "Engine/Matrix.h"
#include "Game/AxisTurn.h"

static s32 lbl_80580E78;

void fn_7F2D2EE0(void) {
    lbl_80580E78 = 0;
}

void AngleToCircle(f32* to, f32 angle) {
    to[0] = sinf(angle);
    to[1] = cosf(angle);
}

void MatrixAboutAxis(Matrix* to, const Vec4* axis, f32 angle) {
    f32 cosine = cosf(angle);
    f32 sine = -sinf(angle);
    f32 rest = 1.0f - cosine;
    f32 part;

    part = rest * axis->x;
    to->mRow[0].x = part * axis->x + cosine;
    to->mRow[0].y = part * axis->y - axis->z * sine;
    to->mRow[0].z = part * axis->z + axis->y * sine;
    to->mRow[0].w = 0.0f;
    part = rest * axis->y;
    to->mRow[1].x = part * axis->x + axis->z * sine;
    to->mRow[1].y = part * axis->y + cosine;
    to->mRow[1].z = part * axis->z - axis->x * sine;
    to->mRow[1].w = 0.0f;
    part = rest * axis->z;
    to->mRow[2].x = part * axis->x - axis->y * sine;
    to->mRow[2].y = part * axis->y + axis->x * sine;
    to->mRow[2].z = part * axis->z + cosine;
    to->mRow[2].w = 0.0f;
    to->mRow[3].x = 0.0f;
    to->mRow[3].y = 0.0f;
    to->mRow[3].z = 0.0f;
    to->mRow[3].w = 1.0f;
}

void MatrixAbout(Matrix* to, f32 x, f32 y, f32 z, f32 angle) {
    Vec4 axis;

    axis.x = x;
    axis.y = y;
    axis.z = z;
    VecNormalize(&axis, &axis);
    MatrixAboutAxis(to, &axis, angle);
}
