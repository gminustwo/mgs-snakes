#ifndef GAME_SCENEWEAPON_H
#define GAME_SCENEWEAPON_H

#include "Engine/Math.h"

/* A weapon in a cutscene, with its second model. It takes the messages 0: fires (five words: which of its effects), 1: is hidden,
   2: is shown, 0x8000: goes to a matrix. spare: the weapon if Snake has none at hand, 0-2. NULL: not made. */
void* fn_7F21AB3C(s32 name, Matrix* matrix, s32 spare, s32 unused);

#endif
