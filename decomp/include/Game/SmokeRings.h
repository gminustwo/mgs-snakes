#ifndef GAME_SMOKERINGS_H
#define GAME_SMOKERINGS_H

#include "Engine/Math.h"

/* Several rings of brown smoke in one place (Game/SmokeRing.h has what the rest means), each with a speed and size of its own up to these. */
void* NewSmokeRings(s32 count, Matrix* at, Vec4* offset, Vec4* way, s32 r7, f32 size, f32 fade, s32 degrees);      /* 7F25B9FC */

#endif
