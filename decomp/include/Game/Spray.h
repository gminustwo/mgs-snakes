#ifndef GAME_SPRAY_H
#define GAME_SPRAY_H

#include "Engine/Math.h"

/* Drops that splash up around a place, and smoke that rises from there with the wind (Game/Spray.c). The place sinks while it lasts. The
   drops last so many frames, the smoke smokeFrames longer. */
void* NewSpray(Vec4* place, s32 frames, s32 smokeFrames);       /* 7F18AE7C */

#endif
