#ifndef GAME_ELEVATORFENCE_H
#define GAME_ELEVATORFENCE_H

#include "Engine/Actor.h"
#include "Engine/ObjectDraw.h"

/* The fence at the upper end of an open elevator ("NewPutElevatorFence" in the game's messages; Game/PutElevator.c has the elevator). It
   stands at first, the upper of two places, and lets people pass when it is down at second. Messages to its name: 0: down, 1: up. ended
   gets -1 when it is down and 1 when it is up. NULL: no memory */
enum { kFenceStartsSecond = 0x80 };                         /* flags: it is down when it is made */

void* NewPutElevatorFence(s32 name, s32 map, const Vec4* first, const Vec4* second, const Angles* angles, s32 flags, void (*ended)(s32 way));

#endif
