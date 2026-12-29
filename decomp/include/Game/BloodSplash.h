#ifndef GAME_BLOODSPLASH_H
#define GAME_BLOODSPLASH_H

#include "Engine/Math.h"
#include "Game/Target.h"

/* 7F187128  Blood that spurts from a part of a model where it was hit. at: the hit, which is changed to the part's own view if the model has a
   file of its vertices; number: the part's */
void* fn_7F187128(Vec4* at, TargetDamage* damage, Matrix* part, s32 number, s32 model);

#endif
