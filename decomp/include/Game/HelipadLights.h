#ifndef GAME_HELIPADLIGHTS_H
#define GAME_HELIPADLIGHTS_H

#include "Engine/Math.h"

/* The two searchlights of the helipad ("area02a_helipad"). */

extern Vec4 lbl_7F47F4D8[2];                    /* where their spots are on the ground, for others to read */

void* NewHelipadLights(s32 name);               /* 7F2046E4  a script's command */

#endif
