#ifndef GAME_CLOUDIMPACT_H
#define GAME_CLOUDIMPACT_H

#include "Engine/Math.h"

/* Clouds of puffs and a dark mark where something hits (a guess). Colors: r is the lowest byte. flashCount, smokeCount, fireCount: puffs, 0: no
   such cloud. kind: only 0 does anything. isAsLong: the sizes don't change how long the clouds live. The matrix is copied. */
void* NewCloudImpact(Matrix* at, u32 flash, u32 mark, u32 smoke, u32 fire, s32 kind, f32 time, f32 flashSize, f32 markSize, f32 smokeSize,
    f32 fireSize, s32 flashCount, s32 smokeCount, s32 fireCount, s32 isAsLong);      /* 7F416C0C */

#endif
