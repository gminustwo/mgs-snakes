#ifndef GAME_ALLYWAY_H
#define GAME_ALLYWAY_H

#include "Engine/Math.h"
#include "Game/Control.h"

/* Finding the way to a point, from one place of the map to the next (Game/AllyWay.c): Meryl's, and Psycho Mantis's. */
typedef struct AllyWay {
    s32 mHere;                      /* 0x00  the place one is in, -1: look anew */
    s32 mGoal;                      /* 0x04 */
    s32 mGoalBefore;                /* 0x08  -1: the way must be made anew */
    s32 mNext;                      /* 0x0C */
    Vec4 mNextPoint;                /* 0x10 */
    Vec4 mTarget;                   /* 0x20 */
    s32 x30_;
} AllyWay;
CHECK_SIZEOF(AllyWay, 0x34);
void fn_7F056DE8(AllyWay* way, s32* map, const Vec4* at);       /* begins there */
void fn_7F056E80(AllyWay* way, s32* map, Vec4* to);             /* a new goal */
void fn_7F056EE8(AllyWay* way);                                 /* the goal is Snake */
f32 fn_7F056F20(AllyWay* way, Vec4* at);                        /* how far it still is, straight */
s32 fn_7F056F80(AllyWay* way, Control* control);                /* the control turns to where it goes next; -1: straight to the goal */

#endif
