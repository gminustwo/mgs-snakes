#ifndef GAME_SMOKEMIX_H
#define GAME_SMOKEMIX_H

#include "Engine/Math.h"

/* 7F40F92C  Smoke and fire of four parts at a place, begun by message 0: a haze (Game/SmokeHaze.h) and, higher, puffs in the wind
 * (Game/WindPuffs.h) and rising ones, light and dark (Game/RisingPuffs.h). Messages 1, 2, 3 {.., r, g, b, half of alpha}: the color of the haze,
 * the puffs in the wind, the light ones; 4: they go on; 5: no more puffs; 0x8000 a matrix: another place, for the next message 0. */
void* NewSmokeMix(const Matrix* at);

#endif
