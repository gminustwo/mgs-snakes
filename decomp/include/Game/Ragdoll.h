#ifndef GAME_RAGDOLL_H
#define GAME_RAGDOLL_H

#include "Game/Body.h"
#include "Game/Control.h"

/* What makes a body go limp: its arms, legs and back are chains whose ends fall to the ground and are kept out of walls, and shake when
   they are hit. Whoever has a body keeps one as mShake, and calls its frame after the body's. */
typedef struct Ragdoll Ragdoll;

Ragdoll* fn_7F2D2410(Control* control, Body* body);         /* a new one, NULL: no memory. It is off */
void fn_7F2D23E8(Ragdoll* shake);                           /* frees it; NULL: nothing */
s32 fn_7F2D1DE0(Ragdoll* shake);                            /* its frame. 1: it is off, or nothing moves any more */
void fn_7F2D2900(Ragdoll* shake, s32 strength);             /* 0: all of it lies; 1, 2: it falls, with one half of its limbs or the
                                                               other (a guess); -1: off */
void fn_7F2D2D64(Ragdoll* shake, s32 part);                 /* the chain with this part is hit, -1: all */
void fn_7F2D2B90(Ragdoll* to, Ragdoll* from);                   /* it goes on as another one; to keeps its own body */

#endif
