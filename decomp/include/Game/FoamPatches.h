#ifndef GAME_FOAMPATCHES_H
#define GAME_FOAMPATCHES_H

#include "Engine/Math.h"

/* 7F35B368  patches of foam on the water around a place (Game/FoamPatches.c), count at a time, waitLeast to waitMost frames apart. The
 * order of floats and ints among the parameters is a guess. */
void* NewFoamPatches(Vec4* at, f32 radius, s32 frames, s32 count, s32 waitLeast, s32 waitMost, f32 size, f32 sizeMost);

#endif
