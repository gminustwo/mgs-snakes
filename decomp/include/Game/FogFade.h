#ifndef GAME_FOGFADE_H
#define GAME_FOGFADE_H

#include "types.h"

/* The fog (Engine/View.h) changes to another color and range. time: frames; 0: at once. */
void* NewFogFade(s32 red, s32 green, s32 blue, s32 time, f32 start, f32 end);  /* 7F1DEC28 */

#endif
