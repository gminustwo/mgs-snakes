#ifndef GAME_SCENECLOTHES_H
#define GAME_SCENECLOTHES_H

#include "Game/Control.h"

/* 7F33CC60  what hangs on a figure that got another model: hair, clothes, gear. flags: SceneNamesRead's. NULL: no memory */
void* NewSceneClothes(s32 name, Control* control, s32 model, s32 flags);

#endif
