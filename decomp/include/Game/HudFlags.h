#ifndef GAME_HUDFLAGS_H
#define GAME_HUDFLAGS_H

#include "Game/StatusSet.h"

/* The bits of HudWindowFlags that the rest of the game sets. */

void HudFlagsClear(s32 bits);                               /* 7F01808C */
void HudFlagsSet(s32 bits);                                 /* 7F0180A0 */
s32 HudFlagsGet(s32 bits);                                  /* 7F018418  with those of 80556CBC */

#endif
