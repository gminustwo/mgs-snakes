#ifndef GAME_STINGERSIGHT_H
#define GAME_STINGERSIGHT_H

#include "types.h"

/* What is seen through the Stinger: frames around all targets, and the one it follows. */

struct Target;
extern struct Target* lbl_80580000;         /* the target it is locked on, NULL: none */

void fn_7F24E030(s32 isOff);                /* 1: nothing can be locked on */
void* fn_7F250D68(s32 name);                /* a new one; a message to that name whose first word is 1 ends it */
s32 fn_7F2509BC(s32 layout, s32 isHidden);  /* shows or hides a display; 1: it is shown, -1: not (the game's flag 0x8000 hides all of them) */

#endif
