#ifndef GAME_PLACEDGLOW_H
#define GAME_PLACEDGLOW_H

#include "Engine/Math.h"

/* One bright sprite at a place, for a cutscene. Color: red is the lowest byte, alpha the highest. texture: a picture's name. Nothing reads x90.
   Messages: 0: it is on, 1: off, 0x8000: a matrix, where it is now. */
void* NewPlacedGlow(const Matrix* at, u32 color, f32 size, s32 texture, s32 x90);       /* 7F403BF8 */

#endif
