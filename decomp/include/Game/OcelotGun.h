#ifndef GAME_OCELOTGUN_H
#define GAME_OCELOTGUN_H

#include "Game/Body.h"

/* Ocelot's revolver, an actor of its own. It does what the bits of *orders say (Game/OcelotGun.c). */
void* NewOcelotGun(Body* owner, Matrix* hand, s32* orders, s32 model);      /* 7F039EEC */

#endif
