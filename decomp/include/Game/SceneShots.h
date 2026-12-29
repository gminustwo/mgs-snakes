#ifndef GAME_SCENESHOTS_H
#define GAME_SCENESHOTS_H

#include "Engine/Math.h"

/* What is seen of a shot of Snake's weapon in a cutscene. what: which parts of it (Game/SceneShots.c); at: the hand. r3 isn't used. */
void fn_7F25A324(s32 r3, s32 what, Matrix* at);             /* the pistol */
void fn_7F25A354(s32 r3, s32 what, Matrix* at);             /* the SOCOM */

#endif
