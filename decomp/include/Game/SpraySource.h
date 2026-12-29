#ifndef GAME_SPRAYSOURCE_H
#define GAME_SPRAYSOURCE_H

#include "Engine/Math.h"

/* 7F4106FC  A spray of blood (Game/SprayDots.h) out of a place, along its z, at each message 0; NULL when the game shows no blood. 0x8000 a
 * matrix: another place. color: red in the lowest byte, alpha in the highest. */
void* NewSpraySource(const Matrix* at, u32 color);

#endif
