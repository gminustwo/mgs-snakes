#ifndef GAME_SMOKEWISPS_H
#define GAME_SMOKEWISPS_H

#include "Engine/Math.h"

/* Two puffs of smoke that rise from there, sway and fade. Color: red is the lowest byte, alpha (also the frames they need to come) the highest.
   size: 1 for 100 mm. */
void* NewSmokeWisps(const Matrix* place, u32 color, f32 size);      /* 7F407DBC */

#endif
