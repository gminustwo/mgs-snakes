#ifndef GAME_LAMPSPOT_H
#define GAME_LAMPSPOT_H

#include "Engine/Math.h"
#include "Sdk/GX.h"

/* A small lamp that somebody wears: a glow and its trail at a point of a part. It is seen while *state is 1 or more; matrix, state: looked
   at in every frame. NULL: no memory */
void* NewLampSpot(Matrix* matrix, Vec4* at, GXColor* color, s32* state);        /* 7F382B9C */

#endif
