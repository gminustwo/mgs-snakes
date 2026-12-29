#ifndef GAME_LAMPTRAIL_H
#define GAME_LAMPTRAIL_H

#include "Engine/Math.h"

/* An actor: the red streak behind a small lamp at a place on something that moves. state: 2: it is on, -1: ends this. */
void* fn_7F1D1E80(Matrix* carrier, Vec4* lamp, s32* state, s32* map);

#endif
