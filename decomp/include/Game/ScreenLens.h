#ifndef GAME_SCREENLENS_H
#define GAME_SCREENLENS_H

#include "Engine/Math.h"

/* A round piece of the picture, drawn smaller than it is. The address of the matrix is kept. */
void* NewScreenLens(Matrix* at, f32 size);                  /* 7F4142F4 */

#endif
