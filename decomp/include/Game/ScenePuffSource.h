#ifndef GAME_SCENEPUFFSOURCE_H
#define GAME_SCENEPUFFSOURCE_H

#include "Engine/Math.h"

/* Up to count puffs of smoke for a cutscene. Message 0 starts them with a list: an unknown number, how many a frame, size, life, time (5 a
   frame), radius, and two angles to the matrix's z in degrees. 1, 2 and 0x8000: see Game/PuffSource.h. */
void* NewScenePuffSource(Matrix* at, s32 count, s32 color);     /* 7F3E9608 */

#endif
