#ifndef GAME_TWINEFFECT_H
#define GAME_TWINEFFECT_H

#include "Engine/Math.h"

/* Rays of light and puffs at one place, made and told what to do together; an actor. count: of the puffs, the rays get 4 times that;
 * color: 0xAABBGGRR. What can be sent to it:
 * 0: s32[4]: numbers for both, see TwinEffectMessage; 1: passed on; 0x8000: a Matrix, passed on */
void* NewTwinEffect(const Matrix* at, s32 count, u32 color);        /* 7F3E11F0 */

#endif
