#ifndef GAME_TURNINGRINGS_H
#define GAME_TURNINGRINGS_H

#include "Engine/Math.h"

/* Flat rings (a guess: pictures of 0xA4C645) that spread around a place, each with a dark copy beside it; an actor. count: the most of
 * them, times 4; spread: how far from the place they begin. The color given is not used. What can be sent to it:
 * 0: s32[7]: -, how many at a time, life (-1000: forever), first size * 100, growth * 100, least and most frames between two times
 * 0x8000: a Matrix, its new place */
void* NewTurningRings(const Matrix* at, s32 count, u32 color, f32 spread);      /* 7F3DFB18 */

#endif
