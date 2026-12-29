#ifndef GAME_GROWINGRINGS_H
#define GAME_GROWINGRINGS_H

#include "Engine/Math.h"

/* Rings on the water that grow and fade, an actor. count: the most of them, times 4; spread: how far from the place
 * they begin; color: 0xAABBGGRR; to - from: how long they live; atOnce: how many at a time; life: 5 a frame, -1000: forever; then the
 * least and the most frames between two times. What can be sent to it:
 * 0: s32[7]: -, atOnce, life, from * 100, to * 100, waitLeast, waitMost
 * 0x8000: a Matrix, its new place */
void* NewGrowingRings(const Matrix* at, s32 count, f32 spread, u32 color, f32 from, f32 to, s32 atOnce, s32 life, s32 waitLeast,
    s32 waitMost);          /* 7F3E0C5C */

#endif
