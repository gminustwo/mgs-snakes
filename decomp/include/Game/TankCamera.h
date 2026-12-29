#ifndef GAME_TANKCAMERA_H
#define GAME_TANKCAMERA_H

#include "types.h"

s32 TankCameraIsBusy(void);         /* 7F02CE74  1: it shows a track or the hatch, or has done so a moment ago */
void fn_7F02D178(s32 on);           /* tells the name 0xC8A28D 0 or 1: 0 while somebody films a scene of their own */

#endif
