#ifndef GAME_BLOODSPATTER_H
#define GAME_BLOODSPATTER_H

#include "Engine/Math.h"

/* 7F40CE1C  Spots that show up one after another, within some frames, the near ones first and larger. They lie flat (z) before the place, at
 * most length away and spread degrees to either side of up. color: red in the lowest byte, alpha in the highest; count: up to 64; follows:
 * the matrix is looked at every frame; shines: the color is added to what is behind it, or else what the color lacks is taken away. */
void* NewBloodSpatter(Matrix* matrix, u32 color, s32 count, s32 follows, s32 shines, f32 length, f32 spread);

#endif
