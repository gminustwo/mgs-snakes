#ifndef GAME_KETCHUPSPREAD_H
#define GAME_KETCHUPSPREAD_H

#include "Game/BoxSweep.h"

/* A spot of ketchup (or what else was in a bottle) that spreads on the ground below a place. way: where to, NULL: anywhere. color: red is
   the lowest byte. height: this much above the ground. NULL: no ground, no memory */
void* NewKetchupSpread(CollideBox* boxes, Vec4* at, Vec4* way, u32 color, f32 height);      /* 7F333824 */

#endif
