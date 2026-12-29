#ifndef GAME_WHITEFLASH_H
#define GAME_WHITEFLASH_H

#include "types.h"

/* The picture turns white for a moment (Game/WhiteFlash.c). One at a time: NULL while there is another one. frames: how long until the next
   may come, at least 4; r4 isn't looked at. */
void* NewWhiteFlash(s32 frames, s32 r4);                    /* 7F1F33B4 */

extern s32 lbl_80575D60;                                    /* 0 while it lasts; Game/Pickup.c: 1: no sparkles (a guess) */

#endif
