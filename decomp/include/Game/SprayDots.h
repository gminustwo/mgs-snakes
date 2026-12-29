#ifndef GAME_SPRAYDOTS_H
#define GAME_SPRAYDOTS_H

#include "Engine/Math.h"

/* 7F40EC58  128 small shining sprites that fly out of a place towards goal, most of them scattered, and fall, for 100 frames. offset isn't used;
 * color: red in the lowest byte, alpha in the highest; speed: 1 is usual. */
void* NewSprayDots(Matrix* place, Vec4* offset, Vec4* goal, u32 color, f32 speed);

#endif
