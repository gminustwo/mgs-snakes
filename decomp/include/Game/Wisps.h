#ifndef GAME_WISPS_H
#define GAME_WISPS_H

#include "Engine/Math.h"

/* Several strings of sprites (Game/Wisp.h) on one disc. A message goes on to all of them. */

void* NewWisps(const Matrix* at, f32 radius, f32 size, s32 count);      /* 7F452C64  for the cutscenes (Game/SceneThingsC.c) */
void* NewWispsCommand(s32 name, s32 script);                            /* 7F452D48  a script makes it (gAllActors) */

#endif
