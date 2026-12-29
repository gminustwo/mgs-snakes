#ifndef GAME_LETTERBOX_H
#define GAME_LETTERBOX_H

#include "types.h"

/* The black bars above and below the picture; there is one at most. Messages to its name: 0: they come, 1: they go (the second word: in how
   many frames), 2: it ends. */
void* fn_7F21A3B0(s32 name, s32 script);       /* 1: there is one already, NULL: it can't be made. The options: t, b, f */

#endif
