#ifndef GAME_RIPPLES_H
#define GAME_RIPPLES_H

#include "Engine/Math.h"

/* Rings on the water where small things fall in: 512 at most, the oldest go first. All are one actor's, that comes with the first. */
s32 RippleAdd(Vec4* at);                            /* 7F1DAD70  0: no memory, or none are made now */
void* NewRipples(s32 x30, s32 x34);                 /* 7F1DB298 */

#endif
