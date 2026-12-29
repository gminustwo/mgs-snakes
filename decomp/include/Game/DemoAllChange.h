#ifndef GAME_DEMOALLCHANGE_H
#define GAME_DEMOALLCHANGE_H

#include "Game/Body.h"

/* Another object for a scene's figure, as long as the actor lives; or NULL. what: 1 to 6, whose; isWhole: it doesn't matter if there is none. */
void* NewDemoAllChange(s32 control, Body* body, s32 what, s32 number, s32 isWhole);

#endif
