#ifndef GAME_FOGCOMMANDS_H
#define GAME_FOGCOMMANDS_H

#include "types.h"

/* What a script has set for the fog while Snake looks through the PSG1's scope (Game/SnakeAims.c). */
extern s32 lbl_8059F250;            /* 1: the next two are used in place of the fog's own range (a guess) */
extern f32 lbl_8059F254, lbl_8059F258;      /* where it begins, where it hides all */

#endif
