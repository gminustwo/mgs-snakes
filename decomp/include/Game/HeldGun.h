#ifndef GAME_HELDGUN_H
#define GAME_HELDGUN_H

#include "Game/Body.h"
#include "Game/Control.h"

/* The guns in Snake's hand that shoot bullets, one function for each; they are in the weapons' table at 7F485128. state: what he does with
   it, see Game/HeldGun.c. NULL: no memory. */
void* NewHeldM9(Control* control, Body** holder, s32* part, u32* state, s32 r7);            /* 7F24BDE4 */
void* NewHeldSocom(Control* control, Body** holder, s32* part, u32* state, s32 r7);         /* 7F24BE0C  with its suppressor if he has it */
void* NewHeldFamas(Control* control, Body** holder, s32* part, u32* state, s32 r7);         /* 7F24BEE8 */

extern s32 lbl_8058095C;            /* 1: the pistol has its lamp (a guess) */
s32 fn_7F24BF10(void);              /* 1: the lamp under his gun is on (a guess) */

#endif
