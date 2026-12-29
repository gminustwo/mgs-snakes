#ifndef GAME_DUSTRINGS_H
#define GAME_DUSTRINGS_H

#include "Engine/Math.h"

/* Rings of dust (a guess) that rise and widen, a new one every frame while whoever makes them moves. One actor draws all. */

/* Follows a place, which it is told by message 0x8000; 0 shows the rings, 1 hides them, 2: their size in percent. color: r, g, b, a. */
void* NewDustTrail(const Matrix* at, const s32* color);        /* 7F2D6524 */

#endif
