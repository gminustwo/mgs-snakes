#ifndef GAME_TIMEBOMB_H
#define GAME_TIMEBOMB_H

/* The time bomb that Snake finds among his items. */

void TimeBombUse(void);             /* 7F277D68  he takes it out to throw it; it has to be there */
void* NewTimeBomb(s32 r3, s32 r4);   /* 7F27878C */

#endif
