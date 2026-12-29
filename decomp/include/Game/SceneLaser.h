#ifndef GAME_SCENELASER_H
#define GAME_SCENELASER_H

#include "Engine/Math.h"

/* A ray with a dot at its beginning, the light of a gun's sight (a guess). Color: red in the lowest byte, alpha in the highest. */
void* NewSceneLaser(const Matrix* at, u32 color, s32 length, s32 r6, s32 dotSize);      /* 7F1A46E8  length 0: hidden */

#endif
