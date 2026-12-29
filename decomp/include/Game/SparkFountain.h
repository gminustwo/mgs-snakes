#ifndef GAME_SPARKFOUNTAIN_H
#define GAME_SPARKFOUNTAIN_H

#include "Engine/Math.h"

/* 7F3F51E8  A burst that goes on as a fountain for that many frames. spread: radians, count: streaks at the start, speed: how fast the
   later sprites fly. */
void* NewSparkFountain(const Matrix* at, u32 color, s32 frames, f32 size, f32 spread, s32 count, f32 speed);

#endif
