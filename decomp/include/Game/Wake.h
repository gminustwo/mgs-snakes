#ifndef GAME_WAKE_H
#define GAME_WAKE_H

#include "Engine/Math.h"

/* The waves that something leaves on the water where it goes. The last two are how fast they spread, 10000: as fast as it goes itself (a guess). */
void* NewWake(const Vec4* at, s32 speed, s32 maxSpeed, s32 pieces, s32 mask, s32 spread, s32 innerSpread);      /* 7F1DA66C */

extern s32 gWakeEverywhere;         /* 80575D50  1: what isn't in the water makes waves too, in turns, */
extern Vec4 gWakePlace;             /* 8057EF58  there: where falling water hits (Game/SceneWaterfall.c) */
extern s32 gWakeCount;              /* 80575D54  how many make waves, Game/PointWake.c's too */

#endif
