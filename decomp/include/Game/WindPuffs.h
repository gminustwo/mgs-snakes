#ifndef GAME_WINDPUFFS_H
#define GAME_WINDPUFFS_H

#include "Engine/Math.h"

/* 7F409A50  Puffs of smoke that rise from a place one after another, sway, and drift with the wind. color: red in the lowest byte, alpha in
 * the highest; spread: how far from the place they begin, mm. Message 2 {.., r, g, b, half of alpha}: another color; 4: it goes on; 5: no more
 * puffs. */
void* NewWindPuffs(const Matrix* place, u32 color, f32 size, f32 spread);

#endif
