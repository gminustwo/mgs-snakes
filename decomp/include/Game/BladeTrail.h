#ifndef GAME_BLADETRAIL_H
#define GAME_BLADETRAIL_H

#include "Engine/Matrix.h"

/* The trail behind an edge that moves with the matrix, an actor. kind: 0 to 5, which edge; count: strips, up to 15; name: what messages it gets,
   0: none */
void* NewBladeTrail(s32 name, Matrix* matrix, s32 kind, s32 count);                     /* 7F17810C */

#endif
