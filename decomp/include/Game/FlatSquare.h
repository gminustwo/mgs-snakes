#ifndef GAME_FLATSQUARE_H
#define GAME_FLATSQUARE_H

#include "Engine/Math.h"

/* A picture on a square across the matrix' x and y, 1400 to a side at size 1. It stays until it is ended. blend: Prim.mAlpha, 0x42: it darkens.
   color: r is the lowest byte. */
void* NewFlatSquare(Matrix* at, s32 blend, u32 texture, f32 size, u32 color);        /* 7F416004 */
void* NewSceneFlatSquare(Matrix* at);                       /* 7F416354  waits for message 0 to make one (Game/SceneFlatSquare.c) */

#endif
