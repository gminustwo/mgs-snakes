#ifndef GAME_STATUS_H
#define GAME_STATUS_H

#include "types.h"

/* Bits that say what is going on: Snake's (two words of 64) and the game's. */
extern u64 gSnakeStatus2;           /* 80580B10 */
extern u64 gSnakeStatus;            /* 80580B18 */
extern s32 gGameStatus;             /* 80556CB0 */
extern s32 gGameStatus2;            /* 80556CB4 */

u64 SnakeStatus(u64 bits, u64 bits2);       /* 7F012018 */
void SnakeStatusClear(u64 bits, u64 bits2); /* 7F042E08  Game/StatusClear.c */
s32 GameStatus(s32 bits);                   /* 7F012050 */

/* Game/SnakeCommands.c */
s32 fn_7F2BBB3C(void);              /* 1: Snake is there and his pad works, or GameStatus(0x40000000) */
s32 fn_7F2BBBE0(void);              /* 1: Snake is there and the play stands still (a guess) */

#endif
