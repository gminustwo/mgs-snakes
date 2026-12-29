#ifndef GAME_STORM_H
#define GAME_STORM_H

#include "Game/StormSquad.h"

/* One of the guards that hunt Snake as a group: his actor (Storm.c) and what he does for his orders (StormMoves.c). */

s32 StormObey(WatcherActs* acts);               /* 7F387110  WatcherActs.mObey */
s32 StormObeyLow(WatcherActs* acts);            /* 7F387BC8  the same for those with trait 8 */
void* NewStorm(s32 name);                       /* 7F38A150  0x455F00 in gAllActors, made from a script */

/* Other files of theirs. */
void fn_7F374634(WatcherWork* work);            /* he is hurt or held, and still on his feet (a guess) */
void fn_7F376E18(WatcherWork* work);            /* a frame of WatcherWork.x304_ 5 */
void fn_7F376EA4(WatcherWork* work);            /* it begins */
void fn_7F3791AC(WatcherWork* work);            /* a frame of the search */
s32 fn_7F3770FC(WatcherActs* acts);             /* WatcherActs.mObey for it */

#endif
