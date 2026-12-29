#ifndef GAME_CLOUDBLAST_H
#define GAME_CLOUDBLAST_H

#include "Engine/Math.h"

/* An explosion of puffs. The colors are those of the flash, of what follows and of the smoke (r is the lowest byte); kind: 0 to 3. The matrix is
   copied. */
void* NewCloudBlast(Matrix* at, u32 color, u32 color2, u32 color3, s32 kind);        /* 7F41547C */
void* NewSceneCloudBlast(Matrix* at);                       /* 7F4159C4  waits for message 0 to start one (Game/SceneCloudBlast.c) */

#endif
