#ifndef GAME_FOAMSOURCE_H
#define GAME_FOAMSOURCE_H

#include "Engine/Math.h"

/* 7F40F2A0  Bubbles (Game/FoamBubbles.h) at a place, from the first message 0 to 4 on, which they get too; 0x8000 a matrix: another place.
 * color: red in the lowest byte, alpha in the highest; force isn't used. */
void* NewFoamSource(const Matrix* at, u32 color, f32 force);

#endif
