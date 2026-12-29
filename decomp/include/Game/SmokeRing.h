#ifndef GAME_SMOKERING_H
#define GAME_SMOKERING_H

#include "Engine/Math.h"

/* A ring of up to twelve puffs of smoke around a matrix's y, blown apart by the wind; an actor. The matrix is only used while it is made.
   way: how fast they go, mm a frame; degrees: from one to the next; size: how much larger than 200 mm they may be; fade: they lose
   1 / fade of their alpha each frame. */
void* NewSmokeRingBrown(Matrix* at, Vec4* offset, Vec4* way, s32 r6, f32 size, f32 fade, s32 degrees);         /* 7F25B698 */
void* NewSmokeRingRed(Matrix* at, Vec4* offset, Vec4* way, s32 r6, f32 size, f32 fade, s32 degrees);           /* 7F25B6BC */
void* NewSmokeRingGreen(Matrix* at, Vec4* offset, Vec4* way, s32 r6, f32 size, f32 fade, s32 degrees);         /* 7F25B6E0 */

#endif
