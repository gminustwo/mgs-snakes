#ifndef GAME_LENSDROPS_H
#define GAME_LENSDROPS_H

#include "Engine/Math.h"

/* Drops on the picture while the player looks through Snake's eyes near a jet of steam: it goes from a place backwards along z as the angles
   turn it. There is only one: a second call moves it and starts its time again, and returns NULL. */
void* NewLensDrops(Vec4* at, const Angles* angles, s32 frames, f32 length);     /* 7F1FDC30 */

#endif
