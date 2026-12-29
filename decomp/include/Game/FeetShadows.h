#ifndef GAME_FEETSHADOWS_H
#define GAME_FEETSHADOWS_H

#include "Engine/Math.h"

struct Body;

/* The shadows of a body's feet on flat ground at a height, for a cutscene: each becomes wider or narrower away from the light. near, far: how wide
   it is at the foot and at its end; reach: at this height above the ground a foot has none. Color: red is the lowest byte, alpha the highest.
   Messages: 0: they are on, 1: off, 2: s32[6]: -, height, near, far, length, reach. */
void* NewFeetShadows(struct Body* body, s32 color, f32 height, f32 near, f32 far, f32 length, f32 reach);       /* 7F401748 */

#endif
