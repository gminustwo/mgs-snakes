#ifndef GAME_AURORA_H
#define GAME_AURORA_H

#include "Engine/Math.h"

/* 7F3ED82C  curtains of light that hang in the sky, wave and change their colors ("oarora00"). count: curtains there is room for, four of
   them for each. color: red in the lowest byte, alpha in the highest. Messages: 0 a list: an unknown number, how many curtains, height,
   width (quarters), depth, how much the colors differ, how many of the curtains are moved to the side, the random numbers' seed; 2 off;
   0x8000 a new matrix. NULL: no memory. */
void* NewAurora(Matrix* at, s32 count, u32 color);

#endif
