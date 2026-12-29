#ifndef GAME_OCELOT_H
#define GAME_OCELOT_H

#include "Game/Body.h"
#include "Game/Target.h"

/* The fight with Revolver Ocelot. */

void* NewOcelot(s32 name, s32 script);
s32 OcelotIsAlive(void);            /* 7F041848  0: he is there, but beaten */
/* The mark of a bullet on a body's part, or a shock (guesses). Baker has it, too. */
void fn_7F03FE14(Body* body, s32 part, Vec4* way, TargetDamage* damage);

void fn_7F03F67C(void** things, Matrix* matrix);     /* moves four walls there, for Raven */

#endif
