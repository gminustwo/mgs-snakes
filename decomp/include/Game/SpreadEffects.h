#ifndef GAME_SPREADEFFECTS_H
#define GAME_SPREADEFFECTS_H

#include "Engine/Math.h"

/* Three effects that wait for a message with their numbers. A color has red in its lowest byte, alpha in its highest. NULL: no memory. */
void* NewSpreadWaves(const Matrix* at, s32 count, u32 color);                           /* 7F3DB4C8  points, not waves: 4 for each */
void* NewLightRays(const Matrix* at, s32 count, u32 color, u32 texture, s32 blend);     /* 7F3DC628  the same; a number for BlendOf */
void* NewSpinBits(const Matrix* at, s32 count, u32 color, f32 radius, f32 sizeMin, f32 sizeMax, f32 growMin, f32 growMax, f32 rise);
                                                                                        /* 7F3DD54C */

#endif
