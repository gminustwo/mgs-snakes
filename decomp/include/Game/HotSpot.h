#ifndef GAME_HOTSPOT_H
#define GAME_HOTSPOT_H

#include "Engine/Math.h"

/* 7F3EBF38  a glowing spot with a trail of lights from where it is to a point ahead of it. count: of the lights. color: red in the lowest
   byte, alpha in the highest. Messages: 0 a list (an unknown number, size, speed, how far ahead, how much higher): on; 1 off; 3 and 4 with
   1 or 0 as the list's second number: shown or not, stops at walls or not; 0x8000 a new matrix. NULL: no memory. */
void* NewHotSpot(Matrix* at, s32 count, u32 color);

#endif
