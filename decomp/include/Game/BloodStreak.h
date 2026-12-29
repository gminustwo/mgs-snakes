#ifndef GAME_BLOODSTREAK_H
#define GAME_BLOODSTREAK_H

#include "Engine/Math.h"

/* 7F40D8A0  A picture with streaks that shoot out of it, flat (z) before the place, along its x. color: red in the lowest byte, alpha in the
 * highest; count: how many over each other, up to 42; follows: the matrix is looked at every frame; shines: the color is added to what is
 * behind it, or else what the color lacks is taken away; width of the picture and length of the streaks in mm; frames: until they are
 * that long. */
void* NewBloodStreak(Matrix* matrix, u32 color, s32 count, s32 follows, s32 shines, f32 width, f32 length, f32 frames);

#endif
