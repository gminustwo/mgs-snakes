#ifndef GAME_POINTMARK_H
#define GAME_POINTMARK_H

#include "Engine/Math.h"

/* A mark for one frame: a white-hot dot at a place or, if at is NULL, the three axes of a matrix. NULL if there is no room. */
void* NewPointMark(Vec4* at, Matrix* axes, u32 color, f32 size, f32 nearer);       /* 7F4554D8  color: the dot's, r in the lowest byte */

#endif
