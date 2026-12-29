#ifndef GAME_SCENESMOKE_H
#define GAME_SCENESMOKE_H

#include "Engine/Math.h"

/* The smoke that a gun of a cutscene leaves. */

/* A puff that flies along the matrix's z. *kind: 0: it isn't seen now, 2: it only grows */
void* NewSmokeShot(const Matrix* at, s32* kind);            /* 7F1A2D9C */
void* NewSceneSmoke(const Matrix* at, s32 kind);            /* 7F1A22EC  makes one whenever the scene says so */

#endif
