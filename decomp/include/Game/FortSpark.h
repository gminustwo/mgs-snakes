#ifndef GAME_FORTSPARK_H
#define GAME_FORTSPARK_H

#include "Game/BoxSweep.h"

enum { kSparkFlies = 0, kSparkFollows = 1, kSparkDrops = 2 };       /* kind; 1: one after the other, 2: hardly any speed */

/* 7F3405D8  sparks that fall, bounce on the boxes and light the floor. way: their speed. NULL: no memory */
void* NewFortSpark(const Vec4* at, const Vec4* way, CollideBox* boxes, s32 kind);

#endif
