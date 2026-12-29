#ifndef GAME_POINTWAKE_H
#define GAME_POINTWAKE_H

#include "Engine/Math.h"

/* The waves of a point that somebody else moves: NewWake (Game/Wake.h) with fixed numbers. The point is looked at every frame. */
void* NewPointWake(s32 name, Vec4* at);                     /* 7F36262C */

#endif
