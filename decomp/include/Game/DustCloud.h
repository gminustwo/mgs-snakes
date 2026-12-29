#ifndef GAME_DUSTCLOUD_H
#define GAME_DUSTCLOUD_H

#include "Engine/Actor.h"
#include "Sdk/MTX.h"

/* 7F41B794  a burst of dust or smoke out of one place, three puff clouds (Game/PuffCloud.h) at once: a quick one, one that rolls out near
   the ground and one that flies far (guesses from their numbers). color2 is that of the last two; red is the lowest byte of a color.
   kind: only 0 makes anything. count, count2: puffs of the first and the last cloud, 0: none. size, size2, speed and speed2 are factors
   (1: as usual). xa4 is PuffCloudKind.mWind of all three, xa8 mGravity of the first. */
void* NewDustCloud(const Matrix* at, s32 color, s32 color2, s32 kind, f32 time, f32 size, f32 size2, f32 speed, f32 speed2,
                   s32 count, s32 count2, f32 xa4, f32 xa8);

#endif
