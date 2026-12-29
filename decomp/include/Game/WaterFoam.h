#ifndef GAME_WATERFOAM_H
#define GAME_WATERFOAM_H

#include "Engine/Math.h"

/* 7F37456C  foam under water at each of these places (a guess), which the owner moves. states: 0: nothing there, 1: it begins, 2: it stays.
 * color: r, g, b, a from the highest byte down, 0: gray. NULL: no memory */
void* NewWaterFoam(s32 name, Vec4* places, s16* states, s32 count, s32 color);

#endif
