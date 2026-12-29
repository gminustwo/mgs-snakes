#ifndef GAME_BOXSPECKS_H
#define GAME_BOXSPECKS_H

#include "Engine/Math.h"

/* An actor; specks around the cardboard box. flags: 2: not shown now; mode: see the source; back: how far the box is moved. */
void* NewBoxSpecks(Matrix* place, s32* flags, s32 mode, f32 width, f32 height, f32 depth, f32 back);     /* 7F1ED070 */

#endif
