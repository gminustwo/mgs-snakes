#ifndef GAME_LIGHTSSCALED_H
#define GAME_LIGHTSSCALED_H

#include "Engine/Light.h"

/* The light on small things (Game/LightsScaled.c). */
void fn_7F33BF50(Vec4* at, Lighting* to, f32 part, s32 map);    /* LightsAtStill, darker, and with the map's own light; map 0: without */
void fn_7F33C120(Matrix* matrix, s32 row);                      /* an Instance's color goes halfway to that of the light there; row: of its normal */

#endif
