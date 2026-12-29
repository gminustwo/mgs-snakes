#ifndef GAME_PUFFJET_H
#define GAME_PUFFJET_H

#include "Engine/Math.h"

/* A jet of white puffs (Game/PuffJet.c). follows: at is looked at every frame, else only now. */
void* NewPuffJet(Vec4* at, Vec4* direction, s32 follows, s32 r6, s32 frames, f32 speed, f32 moreSpeed, f32 size, f32 growth, f32 most);
void* NewUsualPuffJet(Vec4* at, Vec4* direction);           /* 7F1F2420  eight seconds of it */

#endif
