#ifndef GAME_POISONGAS_H
#define GAME_POISONGAS_H

#include "types.h"

void* NewPoisonGas(s32 name, s32 script);       /* 7F39D554 */

/* Called every frame: *at goes from from to goal in so many frames, one step at a time. */
void FadeByte(s32 frame, u8* at, const u8* goal, const u8* from, s32 frames);      /* 7F39B214 */

/* Script commands (the names are guesses) */
s32 PoisonGasShowNow(char* at);                 /* 7F39C72C */
s32 PoisonGasShow(char* at);                    /* 7F39C744 */
void PoisonGasKills(char* at);                  /* 7F39C7A4 */
s32 PoisonGasTurn(char* at);                    /* 7F39C7F4 */
s32 SnakeHurtCommand(char* at);                 /* 7F39CB28 */

#endif
