#ifndef GAME_TURNMATRIX_H
#define GAME_TURNMATRIX_H

#include "Engine/Math.h"

/* Matrices made from angles, 4096 a turn. Only the low 12 bits of an angle count. */

void MatrixOfAngles(const Angles* angles, Matrix* to);      /* 7F091790  turned about z, x, y; at 0, 0, 0 */
void fn_7F091928(s32 angle, Matrix* matrix);                /* turns one about x */

#endif
