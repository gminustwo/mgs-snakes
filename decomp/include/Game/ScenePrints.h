#ifndef GAME_SCENEPRINTS_H
#define GAME_SCENEPRINTS_H

#include "Engine/Math.h"

/* 7F3D70E8  footprints for a cutscene, 32 at most. Message 0 makes one where the matrix is (words[1]: the right foot), 1 takes all away.
   onFloor: they are laid on the floor below; else they lie level at that height. Color: red in the lowest byte */
void* NewScenePrints(const Matrix* at, s32 color, s32 onFloor);

#endif
