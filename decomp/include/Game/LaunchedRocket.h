#ifndef GAME_LAUNCHEDROCKET_H
#define GAME_LAUNCHEDROCKET_H

#include "Engine/Math.h"

/* A rocket that only flies and falls and hits nothing. from: the weapon's matrix, moved to its muzzle; r4 isn't used. */
void* NewLaunchedRocket(Matrix* from, s32 r4);      /* 7F23EDA8 */

#endif
