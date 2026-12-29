#ifndef GAME_NINJAIMAGE_H
#define GAME_NINJAIMAGE_H

#include "Game/Body.h"

/* A copy of the ninja as he was "delay" frames ago (up to 8), an actor. *isOn: 0: not shown, 1, 2: thrown to the side. isTextured 0: it
   has one color. */
void* fn_7F0BB40C(Body* of, s32 delay, s32* isOn, s32 isTextured);

#endif
