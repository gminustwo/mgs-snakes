#ifndef GAME_PUTTOOLS_H
#define GAME_PUTTOOLS_H

#include "Engine/Matrix.h"
#include "Sdk/MTX.h"

/* Small helpers that the files of the things a stage puts down (magazines, bottles, potatoes, lamps, ...) have copies of. */

/* All that is left of the makers' messages. */
INLINE s32 Complain(const char* format, ...) {
    return -1;
}

/* an angle, 4096 a full turn, as -2048 to 2047 */
#define ANGLE_SIGNED(angle) (((angle) & 0xFFF) - ((((angle) & 0xFFF) >> 11) << 12))

/* 4096 is a full turn */
INLINE void MatrixTurnXY(Matrix* to, const Matrix* from, s16 x, s16 y) {
    MatrixTurnX(from, to, 3.1415927f * ANGLE_SIGNED(x) / 2048.0f);
    MatrixTurnY(to, to, 3.1415927f * ANGLE_SIGNED(y) / 2048.0f);
}

INLINE void MatrixTurnZY(Matrix* to, const Matrix* from, s16 z, s16 y) {
    MatrixTurnZ(from, to, 3.1415927f * ANGLE_SIGNED(z) / 2048.0f);
    MatrixTurnY(to, to, 3.1415927f * ANGLE_SIGNED(y) / 2048.0f);
}

INLINE void MatrixMoveBy(Matrix* matrix, const Vec4* by) {
    PSVEC4Add(&matrix->mRow[3], by, &matrix->mRow[3]);
    matrix->mRow[3].w = 1.0f;
}

/* Makes a box big enough for a point. */
INLINE void BoxExtend(Vec4* low, Vec4* high, const Vec4* at) {
    high->x = high->x >= at->x ? high->x : at->x;
    low->x = low->x < at->x ? low->x : at->x;
    high->y = high->y >= at->y ? high->y : at->y;
    low->y = low->y < at->y ? low->y : at->y;
    high->z = high->z >= at->z ? high->z : at->z;
    low->z = low->z < at->z ? low->z : at->z;
}

/* a - b; w stays */
INLINE void VecBetween(Vec4* to, const Vec4* a, const Vec4* b) {
    to->x = a->x - b->x;
    to->y = a->y - b->y;
    to->z = a->z - b->z;
}

#endif
