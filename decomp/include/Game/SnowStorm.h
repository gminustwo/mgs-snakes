#ifndef GAME_SNOWSTORM_H
#define GAME_SNOWSTORM_H

#include "types.h"

/* Snow that falls around what the camera shows. */

void* NewSnowStorm(s32 name, s32 script);       /* 7F202EA0  a script's command. Options n: layers, up to 24; C: the view; r; c */
void* NewSceneSnowStorm(s32 count);             /* 7F2030E4  a cutscene's (Game/SceneEffects.c): that many layers */

extern s32 lbl_8057F440;                        /* a storm's x40_; 1: Game/SprayGusts.c isn't seen */

#endif
