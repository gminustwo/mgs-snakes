#ifndef GAME_THERMALGOGGLES_H
#define GAME_THERMALGOGGLES_H

#include "types.h"

void* NewThermalDisplay(s32 name);          /* 7F24D480  what the thermal goggles show over the picture; name: who may turn the warm colors on and off by
                                               a message (then they are on), 0: nobody */

#endif
