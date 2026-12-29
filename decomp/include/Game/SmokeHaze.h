#ifndef GAME_SMOKEHAZE_H
#define GAME_SMOKEHAZE_H

#include "Engine/Math.h"

/* Smoke that keeps rising within range (mm) of a place. Color: red is the lowest byte, alpha the highest. size: 1 for 100 mm. */
void* NewSmokeHaze(const Matrix* place, u32 color, f32 size, f32 range);    /* 7F405714 */

#endif
