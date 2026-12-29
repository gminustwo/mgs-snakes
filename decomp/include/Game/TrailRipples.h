#ifndef GAME_TRAILRIPPLES_H
#define GAME_TRAILRIPPLES_H

#include "Engine/Math.h"

/* Ripples on the water where somebody has been in the last half second. Every wait frames (from minWait to maxWait) there are five new
 * ones, the bigger the faster he went. above, below: how far from the surface he makes any. offset: from the control to the place, looked
 * at every frame. A ripple fades in the frames that have none of fadeMask's bits. */
void* NewTrailRipples(s32 name, u32 control, s32 minWait, s32 maxWait, f32 size, f32 maxSize, f32 above, f32 below, Vec4* offset,
                      s32 fadeMask);            /* 7F3533D8 */

#endif
