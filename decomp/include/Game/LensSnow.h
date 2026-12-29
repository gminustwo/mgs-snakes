#ifndef GAME_LENSSNOW_H
#define GAME_LENSSNOW_H

#include "types.h"

/* Flakes of snow that land on the camera's glass and melt into drops (Game/WaterDrops.h): the more, the more the camera looks up. */

/* 7F20D7F0  the script's command, in the table of actors. Options, all with one number: 'p' how many textures (up to 3), 'v' how many
   flakes of each (up to 10), 'i' 1: hidden, 'l' is read and does nothing. Messages: 0 hides them, 1 shows them, 2 as many wherever the
   camera looks, 3 not so any more, 8 also under a roof. There is only one: a second call ends the first. NULL: no memory */
void* NewLensSnow(s32 name, s32 script);

#endif
