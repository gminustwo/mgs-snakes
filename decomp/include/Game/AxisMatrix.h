#ifndef GAME_AXISMATRIX_H
#define GAME_AXISMATRIX_H

#include "Engine/Math.h"

/* Matrices whose one axis is a direction that is given. */

/* axes: which of the direction (0), across (1) and up (2) the x axis is, * 16, y, * 4, and z. */
void MatrixAlong(Matrix* to, Vec4* direction, Vec4* place, s32 axes);               /* 7F0FBBE0 */
/* x is the direction, y is across it and the axis "up & 3"; up & 0x10: that one's other way. place may be NULL. */
void MatrixAlongX(Matrix* to, Vec4* direction, Vec4* place, s32 up);                /* 7F0FBD30 */

#endif
