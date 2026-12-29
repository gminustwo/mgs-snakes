#ifndef GAME_WATERBLAST_H
#define GAME_WATERBLAST_H

#include "Engine/Math.h"

/* An explosion below the water and some of what it is made of. More of that is in Game/WaterEffects.h and Game/Effects.h. */

void* NewWaterSpray(const Vec4* place, s32 frames, f32 size);           /* 7F1C82C0  drops that rise to the surface */
void* NewWaterBlast(const Vec4* place);                                 /* 7F1C8738  the whole explosion */
void* NewWaterDome(const Matrix* at, f32 size);                         /* 7F1C9290  a bubble that opens and fades */
void* NewWaterStreak(Vec4* from, Vec4* to, f32 much);                   /* 7F1C9BA4  bubbles along a line; much: 0 to 1 */

#endif
