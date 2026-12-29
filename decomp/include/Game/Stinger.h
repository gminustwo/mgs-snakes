#ifndef GAME_STINGER_H
#define GAME_STINGER_H

#include "Game/Body.h"
#include "Game/Control.h"

/* The Stinger in Snake's hands (weapon 7). */

void* NewStinger(Control* control, Body** owner, s32* part, s32* orders, s32 r7);      /* 7F24DF40 */

#endif
