#ifndef GAME_MANTISCARDREAD_H
#define GAME_MANTISCARDREAD_H

#include "types.h"

/* What Psycho Mantis finds on the memory cards (Game/MantisCardRead.c). */
typedef struct CardResult {
    u8 mHasCard;                    /* 0x0  0, and he has nothing to say about it */
    u8 mHasOwn;                     /* 0x1  files of this game, */
    u8 mOwnCount;                   /* 0x2  and how many */
    u8 mHasSave[4];                 /* 0x3  how many files there are of four other games, by the first letters of their codes: GAL, GMS, GZL, GED */
    u8 x7_;
} CardResult;
CHECK_SIZEOF(CardResult, 0x8);

void* NewCardReader(CardResult* to);        /* 7F31C3B4  starts reading */
s32 CardReaderIsBusy(void* reader);         /* 7F31BF8C  1: it isn't done yet */
void CardReaderEnd(void* reader);           /* 7F31BF94 */

#endif
