#ifndef GAME_FLASHANDSMOKE_H
#define GAME_FLASHANDSMOKE_H

#include "Engine/Math.h"

/* 7F40FD4C  At each message 0 a flash (Game/StarFlash.h) and two puffs of smoke (Game/SmokeWisps.h) at a place. Messages 1, 2 {.., r, g, b,
 * alpha}: the color of the flash, of the smoke; 0x8000 a matrix: another place. */
void* NewFlashAndSmoke(const Matrix* at);

#endif
