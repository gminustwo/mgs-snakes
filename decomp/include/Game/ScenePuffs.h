#ifndef GAME_SCENEPUFFS_H
#define GAME_SCENEPUFFS_H

#include "Engine/Actor.h"
#include "Engine/Math.h"

/* Effects of the cutscenes that go by messages: 0 begins, with a list of numbers, 1 ends it at once, 2 lets it run out or changes it, 0x8000
   brings a new matrix. Colors: red in the lowest byte, alpha in the highest. NULL: no memory. */

void* NewFlatRings(Matrix* at, s32 count, s32 color);                           /* 7F3E6228  count: corners there is room for */

/* Puffs left behind on the way of a matrix, which the wind takes along. mix: what every other puff has more of each color, -1: as much
   as fits. blend: a number for BlendOf. */
void* NewDriftTrail(Matrix* at, s32 count, s32 color, s32 mix, s32 texture, s32 blend);                     /* 7F3E7690 */
void* NewSceneTrail(Matrix* at, s32 count, s32 color);                          /* 7F3E6588  that and another effect */

/* Puffs that fly out of a moving matrix along its z, spread as a cone. */
void* NewConePuffs(Matrix* at, s32 count, s32 rows, s32 color, s32 mix, s32 texture, s32 blend);            /* 7F3E9138 */
void* NewSceneCone(Matrix* at, s32 count, s32 color);                           /* 7F3E7C1C  that with its usual numbers */

#endif
