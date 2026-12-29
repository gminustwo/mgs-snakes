#ifndef GAME_BOXGROUND_H
#define GAME_BOXGROUND_H

#include "Engine/Object.h"
#include "Game/BoxSweep.h"

/* Small things and the boxes they lie on (Game/BoxGround.c). boxes: of the stage, or NULL: only those in gScratchpad. */

/* the box that is at most "depth" below a place, or NULL. The other two aren't looked at */
CollideBox* fn_7F33AF4C(CollideBox* boxes, Vec4* at, Vec4* way, f32 depth, f32 length);
/* 1: another box than the one that stopped it last is below it; way: from that one's middle, "length" long, or NULL */
s32 fn_7F33B008(CollideBox* boxes, Vec4* at, Vec4* way, f32 depth, f32 length);
/* puts something on the ground near a place, turned by chance (as far as the masks let it); 0: there is no ground */
s32 fn_7F33B0D0(Matrix* to, Vec4* at, s32 pitches, s32 yaws, f32 spread, CollideBox* boxes, Vec4* size);
void fn_7F33B3AC(Object* object, const Matrix* turn, Vec4* size);       /* half the size of an object that is turned */

#endif
