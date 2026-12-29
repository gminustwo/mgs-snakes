#ifndef GAME_FORTSIDEDUST_H
#define GAME_FORTSIDEDUST_H

#include "Engine/Math.h"

/* 7F33FA3C  puffs (at most 8) that sink from a place and spread to the sides. wait: frames until they begin, speed: how much faster they fall each
   frame. NULL: no memory */
void* NewFortSideDust(Vec4* at, s32 count, s32 wait, f32 speed);

#endif
