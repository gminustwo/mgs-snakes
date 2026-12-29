#ifndef GAME_BLOODFALL_H
#define GAME_BLOODFALL_H

#include "Engine/Math.h"

/* A stain on the ground right below a place. frames: how long it takes to grow (a guess), x4c: not used by what is left, place: for guards
   to find (Game/Blood.h). Always NULL */
void* fn_7F1E33AC(Vec4* at, s32 frames, s32 x4c, s32 place);

#endif
