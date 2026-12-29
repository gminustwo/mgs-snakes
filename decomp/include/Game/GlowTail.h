#ifndef GAME_GLOWTAIL_H
#define GAME_GLOWTAIL_H

#include "Engine/Math.h"

/* A glow with a tail behind it, against z of the matrix it is told, and thin smoke where it went. Color: red is the lowest byte. Messages: 0: it
   is on, 1: off, 0x8000: a matrix, where it is now. */
void* NewGlowTail(const Matrix* at, s32 color, f32 size, f32 length);       /* 7F400DA4 */

#endif
