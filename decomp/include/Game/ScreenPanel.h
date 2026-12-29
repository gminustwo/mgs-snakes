#ifndef GAME_SCREENPANEL_H
#define GAME_SCREENPANEL_H

#include "Engine/Math.h"

/* A flat panel in the world, its corner at the matrix, in three layers. */
void* NewScreenPanel(const Matrix* at, u32 color, s32 width, s32 height, s32 alpha, s32 texture);   /* 7F1BE3B8 */

#endif
