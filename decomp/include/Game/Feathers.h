#ifndef GAME_FEATHERS_H
#define GAME_FEATHERS_H

#include "Engine/Math.h"

/* 7F3581E4  feathers fly up at a place in that direction, sail down and lie on the floor or swim, for 10 seconds. seed: the same feathers
   for the same number, below 0: any. 17 at a time at most */
void* NewFeathers(Vec4* at, Vec4* way, s32 count, s32 seed);

#endif
