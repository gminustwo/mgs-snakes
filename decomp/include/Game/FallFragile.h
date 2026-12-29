#ifndef GAME_FALLFRAGILE_H
#define GAME_FALLFRAGILE_H

#include "Engine/Math.h"

/* Small shreds that come loose one after another around a place, fall turning, and fade after "time" frames. gap: frames from one to the next. */
void* NewFallFragile(Vec4* at, s32 count, s32 time, s32 gap, f32 spread);

#endif
