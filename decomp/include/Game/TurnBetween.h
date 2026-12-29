#ifndef GAME_TURNBETWEEN_H
#define GAME_TURNBETWEEN_H

#include "Engine/Math.h"

/* The quaternion that turns a direction so that it points from one place to another. 0: it points the opposite way already, and the turn
   is half a one about x. */
s32 TurnToPoint(Vec4* turn, Vec4* from, Vec4* to, Vec4* direction);                                 /* 7F0FC3CC */
s32 TurnToPointOf(Vec4* turn, Vec4* from, Vec4* to, const Matrix* matrix, Vec4* direction);         /* 7F0FC620  the direction is one of
    the matrix's; the result goes through fn_7F114FB0 as well */

#endif
