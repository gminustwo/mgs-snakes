#ifndef GAME_WINDPLACES_H
#define GAME_WINDPLACES_H

#include "Engine/Math.h"

/* The wind at a place: a stage can have boxes where it blows another way than in the open (lbl_7F47ED28 in Game/SmokePlume.h). */

s32 WindAt(const Vec4* at, Vec4* wind);             /* 7F1FF888  1: a box has its own, 0: the wind of the open */
s32 WindStrengthAt(const Vec4* at, Vec4* wind);     /* 7F1FFA40  the same, but returns how strong it is. 1 in the box that moves: a mistake */
s32 WindMovingAt(const Vec4* at, Vec4* wind);       /* 7F1FFB7C  Game/WindMoving.c  only the box that moves with somebody */

struct WindMoving;
extern struct WindMoving* lbl_8057F518;    /* NULL: there is none; always so, nothing sets it */

#endif
