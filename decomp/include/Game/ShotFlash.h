#ifndef GAME_SHOTFLASH_H
#define GAME_SHOTFLASH_H

#include "Engine/Math.h"

/* The cutscenes' muzzle flash with its tracers. */
void* NewShotFlash(const Matrix* at, f32 size, s32 color, s32 tracerColor);       /* 7F457240  colors: alpha in the highest byte. Message 0: a flash, 1: with a tracer */

#endif
