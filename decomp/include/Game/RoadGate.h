#ifndef GAME_ROADGATE_H
#define GAME_ROADGATE_H

#include "Engine/Math.h"

/* What the road of the jeep chase puts in the jeep's way: place is where the piece of the road begins (Game/JeepRoad.c). */
void* fn_7F0BA528(s32 name, const Angles* place, s32 which);        /* one of six small things, 0 to 5; NULL */
void* fn_7F0BAE78(s32 name, const Angles* place, s32 side);         /* one of the two barriers, an actor */

#endif
