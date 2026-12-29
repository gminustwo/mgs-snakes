#ifndef GAME_SMOKETRAIL_H
#define GAME_SMOKETRAIL_H

#include "Engine/Math.h"

/* Something flies off, falls and bounces, and leaves smoke behind for so many frames (Game/SmokeTrail.c). */
void* NewSmokeTrail(Vec4* at, Vec4* velocity, s32 frames);          /* 7F1F4114 */

#endif
