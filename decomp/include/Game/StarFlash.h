#ifndef GAME_STARFLASH_H
#define GAME_STARFLASH_H

#include "Engine/Math.h"

/* A flash of three frames, five rays around the matrix's z axis and one along it. Color: red is the lowest byte, alpha the highest. size: 1 is
   usual. */
void* NewStarFlash(const Matrix* place, u32 color, f32 size);       /* 7F4074C8 */

#endif
