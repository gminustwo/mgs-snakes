#ifndef GAME_GULLDROP_H
#define GAME_GULLDROP_H

#include "Engine/Math.h"

/* What a gull lets fall (a guess), once it has hit something. */

/* 7F354B48  one falls from there (a guess) */
void* NewGullDrop(Vec4* at);
/* 7F355A88  on Snake's face, seen through his eyes; at: in the world. Nine at a time at most */
void* NewGullDropOnView(Vec4* at, s32 frames);
/* 7F3568AC  on the ground. bounds: it doesn't go beyond them; least x, least z, greatest x, greatest z */
void* NewGullDropOnGround(Vec4* at, Vec4* bounds);

#endif
