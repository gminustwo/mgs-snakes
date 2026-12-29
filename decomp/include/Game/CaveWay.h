#ifndef GAME_CAVEWAY_H
#define GAME_CAVEWAY_H

#include "Engine/Math.h"
#include "Game/Control.h"

/* Finding the way to a point, from one place of the map to the next (Game/CaveWay.c). Game/AllyWay.h has a copy of it. */
typedef struct CaveWay {
    s32 mHere;                      /* 0x00  the place one is in; the owner keeps it up */
    s32 mGoal;                      /* 0x04 */
    s32 mGoalBefore;                /* 0x08  -1: the way must be made anew */
    s32 mNext;                      /* 0x0C */
    Vec4 mNextPoint;                /* 0x10 */
    Vec4 mTarget;                   /* 0x20 */
} CaveWay;
CHECK_SIZEOF(CaveWay, 0x30);

void CaveWayBegin(CaveWay* way, s32 map, const Vec4* at);       /* 7F43D3B8  begins there */
void CaveWaySetGoal(CaveWay* way, s32 map, Vec4 to);            /* 7F43D454  a new goal */
void CaveWaySetGoalSnake(CaveWay* way);                         /* 7F43D4BC */
s32 CaveWayLeft(CaveWay* way, Vec4* at);                        /* 7F43D4F4  how far it still is, straight */
s32 CaveWayIsNear(CaveWay* way, Vec4* at, s32 range);           /* 7F43D560 */
s32 CaveWayTurn(CaveWay* way, Control* control);                /* 7F43D5A0  the control turns to where it goes next; -1: straight to the goal */

#endif
