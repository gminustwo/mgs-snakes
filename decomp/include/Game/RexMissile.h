#ifndef GAME_REXMISSILE_H
#define GAME_REXMISSILE_H

#include "Engine/Math.h"

/* A missile that Rex fires; it flies after Snake (Game/RexMissile.c). to is only where it looks for him at first. */
void* NewRexMissile(Matrix* from, Vec4* to, s32 r5, s32 force);             /* 7F06B5B0 */

#endif
