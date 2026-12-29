#ifndef GAME_WATERSPLASH_H
#define GAME_WATERSPLASH_H

#include "Engine/Math.h"

/* Splashes on the water of a stage, up to 16 new ones a frame. way: how they fly up, and how high. 1: it was made. */
s32 SplashBurstAt(Vec4* at, Vec4* way);         /* 7F1DBF14  Game/SplashBurst.c */
void* NewSplashBurst(s32 name, s32 map);        /* 7F1DC338  its actor; SplashBurstAt makes it when it is needed */
s32 SplashDropAt(Vec4* at, Vec4* way);          /* 7F1DC9D8  Game/SplashDrops.c. 0 while the status has 0x10000000 and its actor isn't there yet */
void* NewSplashDrops(s32 name, s32 map);        /* 7F1DCDF0 */

#endif
