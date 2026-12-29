#ifndef GAME_PICKUP_H
#define GAME_PICKUP_H

#include "Engine/Math.h"

/* What lies around to be taken: a box that turns over the ground, with an item or a weapon's ammunition. */

struct Pickup;

void fn_7F1C34D8(struct Pickup* self, Vec4* to);            /* where it is */
void fn_7F1C34FC(struct Pickup* self, s32 xb0);             /* 1: it ends when it falls too deep (a guess) */
void fn_7F1C3504(struct Pickup* self, s32 state);           /* kPickup... */

extern Vec4 gPickupReach;           /* 7F47ED44  how near Snake must be to take one; a script may change it */

#endif
