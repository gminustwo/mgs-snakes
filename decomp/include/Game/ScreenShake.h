#ifndef GAME_SCREENSHAKE_H
#define GAME_SCREENSHAKE_H

#include "types.h"

/* The first view's picture jumps about by up to x, y for some frames; fades: less every frame. An actor, NULL: no memory. */
void* fn_7F27FAF4(s32 frames, s32 x, s32 y, s32 fades);

#endif
