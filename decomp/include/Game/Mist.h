#ifndef GAME_MIST_H
#define GAME_MIST_H

#include "Engine/Math.h"

/* Mist over the ground, blown aside by who walks through it and by explosions. */

void MistBlow(const Vec4* at, f32 radius);          /* 7F00EF80  once, as an explosion does */
s32 MistAddWalker(const Vec4* at, f32 radius);      /* 7F00F070  from now on around that place; at most two. 0: no room or no mist */
void* NewMist(s32 name, s32 script);                /* 7F0104EC */

#endif
