#ifndef GAME_LIGHTTRAIL_H
#define GAME_LIGHTTRAIL_H

#include "Engine/Math.h"

/* A light that leaves a trail when it moves, an actor. count: the most lights in the trail; color: 0xAABBGGRR. What can be sent to it:
 * 0: s32[5]: -, size * 100, life (-1000: forever), most frames of a trail's light * 5, speed * 100: it is lit
 * 1: it is out
 * 2: s32[3]: -, the light it goes to (0 to 255), frames * 5
 * 0x8000: a Matrix, its new place */
void* NewLightTrail(const Matrix* at, s32 count, u32 color);        /* 7F3DE668 */

#endif
