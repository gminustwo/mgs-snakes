#ifndef GAME_SCOPESHADE_H
#define GAME_SCOPESHADE_H

#include "types.h"

/* A dark frame with a round hole on the screen, as if one looked through a tube (Game/ScopeShade.c). There is one at most.
   0: seen, its hole small; made if there was none, and then the hole closes in. 1: not seen. -1: the hole opens again.
   -2: it closes in anew (guesses). Returns the actor when it was made, otherwise NULL. r4 isn't used. */
void* NewScopeShade(s32 mode, s32 r4);      /* 7F2EEA18 */

#endif
