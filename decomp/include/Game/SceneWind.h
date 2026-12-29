#ifndef GAME_SCENEWIND_H
#define GAME_SCENEWIND_H

#include "Engine/Math.h"

/* A wind that a scene makes in place of the stage's (lbl_7F47ED28): it blows along the matrix's z, as strongly as the matrix is away from
 * where it was. Messages: 0 on, 1 off, 2 the place now is where it was, 3 (three numbers) isn't used, 0x8000 (a Matrix) moves it.
 * The wind from before comes back at its end. */
void* NewSceneWind(const Matrix* at);

#endif
