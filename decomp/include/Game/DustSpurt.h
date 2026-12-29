#ifndef GAME_DUSTSPURT_H
#define GAME_DUSTSPURT_H

#include "Engine/Math.h"

/* Sixteen puffs of dust or smoke that shoot out one way (below the water only: a guess, as they stop at its height). kind: 0: dark, for 500
   frames; 1: gray, 2: brown, both in the fog; 3: all at once; 4: they grow faster. NULL: not made */
void* NewDustSpurt(Vec4* place, Vec4* way, s32 kind, f32 speed);        /* 7F21CAEC */

#endif
