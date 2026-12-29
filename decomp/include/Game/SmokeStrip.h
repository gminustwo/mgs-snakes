#ifndef GAME_SMOKESTRIP_H
#define GAME_SMOKESTRIP_H

#include "Engine/Math.h"

/* NewSmokeStrip: a strip of smoke from a place, relative to matrix unless that is NULL. width: by how much it gets wider at most (it is never
   narrower than 4). NULL: not made */
void* fn_7F21DAD0(Matrix* matrix, Vec4* at, s32 frames, f32 speed, f32 width);

#endif
