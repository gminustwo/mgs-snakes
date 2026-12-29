#ifndef GAME_BREATH_H
#define GAME_BREATH_H

#include "Game/Effects.h"

/* Somebody's breath in the cold: five puffs, one after the other. Game/Effects.h has the plain one (fn_7F20C798).
   *flags is looked at in every frame. */
enum {
    kBreathShown = 1,
    kBreathStill = 2,               /* the wind doesn't take it; it fades slowly */
    kBreathOfSnake = 4,             /* it comes from Snake's head, whatever matrix is given */
    kBreathSlow = 0x10,
    kBreathDense = 0x20
};

/* 7F20C864  The same for somebody who moves: "at" is looked at for each puff. Message 0 to the name stops it. number: from
   BreathNumberTake; it is free again when the breath ends. NULL: no memory */
void* NewBreathOf(s32 name, s32 number, const Matrix* at, const Vec4* offset, s32* flags);
extern u64 lbl_8057F6B0;            /* bits: the numbers taken */
s32 BreathNumberTake(void);         /* 7F20C8C0  the first free one of 64; 64: none */
void BreathNumberFree(s32 number);  /* 7F20C958 */

#endif
