#ifndef GAME_WALLPUSH_H
#define GAME_WALLPUSH_H

#include "Engine/Math.h"

/* Keeping something round out of the walls it touches, two at most. */

/* How many of the walls count, 1 or 2: two in one line are one wall. starts: where each wall begins (x and z are the
   first two numbers), toStarts: the way there; sides: which end of the wall is the nearest, 0: none (guesses) */
s32 WallsApart(s32 count, const Vec4* place, const Vec4* starts, const Vec4* toStarts, const s8* sides);      /* 7F01E570 */
/* How far to move so that it is a radius away from all of them. toWalls: the way to each */
void WallsPush(Vec4* push, s32 count, Vec4* toWalls, s32 radius);     /* 7F01E6E8 */

#endif
