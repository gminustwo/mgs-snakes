#ifndef GAME_DOME_H
#define GAME_DOME_H

#include "Engine/Prim.h"

/* Domes of light that grow around a place and leave smaller ones behind (Game/Dome.c), and what starts them (Game/DomeSource.c). The names
   are guesses. */

enum { kDomeRings = 8, kDomeColumns = 16, kDomeStrips = kDomeRings - 1 };

extern Vec4 gDomePoints[kDomeStrips][kDomeColumns][2];      /* 8057E030  the shape all of them share, made by a source */
extern s32 gDomesEnd;                                       /* 8057E028  1: all of them go */
extern s32 gDomeRandom;                                     /* 7F47EDF8  their own random number */

/* color: red is the highest byte, the lowest is its light. more: how many smaller ones it leaves behind. growth: its first speed as a share
   of the radius, multiplied by drag every frame. */
void* NewDome(const Vec4* at, const Vec4* speed, f32 radius, f32 growth, f32 drag, u32 color, s32 more);
void* NewDomeSource(s32 name, Matrix* part);                /* one at a time while GameStatus(0x10000000) */

#endif
