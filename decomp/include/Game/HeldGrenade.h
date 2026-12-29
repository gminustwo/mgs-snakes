#ifndef GAME_HELDGRENADE_H
#define GAME_HELDGRENADE_H

#include "Game/Body.h"
#include "Game/Control.h"

/* A grenade in Snake's hand, one function for each kind; they are in the weapons' table at 7F485128. state: what he does with it, see
   Game/HeldGrenade.c. NULL: no memory. */
void* NewHeldChaff(Control* control, Body** holder, s32* part, u32* state, s32 r7);          /* 7F249990 */
void* NewHeldStun(Control* control, Body** holder, s32* part, u32* state, s32 r7);           /* 7F2499B4 */
void* NewHeldMagazine(Control* control, Body** holder, s32* part, u32* state, s32 r7);       /* 7F2499D8  thrown to be heard */
void* NewHeldGrenade(Control* control, Body** holder, s32* part, u32* state, s32 r7);        /* 7F2499FC */

/* How it flies when it is thrown; the tank's gunner needs other numbers. */
void fn_7F249A20(Vec4 velocity, f32 z, f32 y);              /* z, y: how much each step of strength adds */
void fn_7F249A50(void);                                     /* the usual values again */

#endif
