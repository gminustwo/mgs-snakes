#ifndef GAME_MISSILESMOKE_H
#define GAME_MISSILESMOKE_H

#include "Engine/Math.h"

/* The trail of smoke of something that flies; an actor. at: the thing, looked at in every frame; step and spread: how the puffs move and how
   far apart they start; color: r, g, b, a from 0 to 255; pieces: of 16 puffs. *state is its owner's: bit 0: no new smoke, it ends when the
   puffs are gone, bit 1: none for now. */
void* fn_7F25ECA4(s32 pieces, Matrix* at, Vec4* offset, Vec4* step, Vec4* color, Vec4* spread, u8* state, f32 size, f32 alpha, f32 fade);

#endif
