#ifndef GAME_SCENEMISSILE_H
#define GAME_SCENEMISSILE_H

#include "Engine/Math.h"

/* What its owner tells it, bits of *orders. */
enum {
    kMissileLights = 1,             /* its engine starts */
    kMissileEnds = 2,
    kMissileLeaves = 4              /* once: smoke behind it, and the piece that falls off */
};

/* The flame, smoke and sparks of a missile in a cutscene, without the missile; an actor. at: where it is, looked at in every frame. */
void* NewSceneMissile(Matrix* at, s32* orders);             /* 7F45A74C */

#endif
