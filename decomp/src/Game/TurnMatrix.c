#include "Engine/Matrix.h"
#include "Game/TurnMatrix.h"

#define PI 3.1415927f

/* 12 bits with a sign: within half a turn */
#define SIGNED(angle) ((angle) & 0x800 ? (s32)((u32)(angle) | ~0xFFFLL) : (angle) & 0xFFF)

/* A matrix that turns about z, x and y. */
void MatrixOfAngles(const Angles* angles, Matrix* to) {
    f32 x, z;
    s32 y;

    z = PI * SIGNED(angles->z) / 2048.0f;
    x = PI * SIGNED(angles->x) / 2048.0f;
    y = SIGNED(angles->y);
    PSMTX44Identity(to);
    MatrixTurnZ(to, to, z);
    MatrixTurnX(to, to, x);
    MatrixTurnY(to, to, PI * y / 2048.0f);
    to->mRow[3].x = 0.0f;
    to->mRow[3].y = 0.0f;
    to->mRow[3].z = 0.0f;
}

void fn_7F091928(s32 angle, Matrix* matrix) {
    f32 pi = PI;
    s32 turn = (s16)angle;

    MatrixTurnX(matrix, matrix, pi * SIGNED(turn) / 2048.0f);
}
