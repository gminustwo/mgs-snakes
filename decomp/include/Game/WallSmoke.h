#ifndef GAME_WALLSMOKE_H
#define GAME_WALLSMOKE_H

#include "Engine/Math.h"

/* A cloud of smoke. rotation: 0, 0: up. NULL: no memory */
void* NewWallSmoke(Vec4* place, Angles* rotation);        /* 7F325740 */

/* Game/WallSmokeAt.c: the same away from the walls near a place. 0 */
s32 WallSmokeAt(Vec4* at);                                      /* 7F324E5C */

#endif
