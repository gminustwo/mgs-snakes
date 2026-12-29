#ifndef GAME_SQUADMEMBERS_H
#define GAME_SQUADMEMBERS_H

#include "Game/Watcher.h"

/* Who the usual guards of a stage are, and what is told about them: Game/SquadMembers.c. What a guard's own files use is in
 * Game/Watcher.h, the radio in Game/SquadRadio.h. */

s32 fn_7F16CF2C(WatcherEvent* events);              /* reads such a list from the script; how many */
s32 fn_7F16E2E4(void);                              /* lbl_80556DC8: what the script's numbers of maps are counted from (a guess) */
void fn_7F16E2F4(s32 time);                         /* sets mSearchTime */

/* Guards who were reported, by their WatcherWork.x138_. */
void fn_7F16E730(void);                             /* so are all */
s32 fn_7F16E774(s32 name);                          /* not 0: his time is up */

void fn_7F16EACC(s32 name);

s32 fn_7F16E8F8(s32 a, s32 b, WatcherWork* work);   /* calls the script's function for these two numbers. 1: there is one */
WatcherWork* fn_7F16F778(const Vec4* at, u64 flags, s32* distance);     /* the nearest one without these in mFlags */
void fn_7F16F8B0(s32 team, s32 group);              /* counts one more */
s32 fn_7F1700CC(WatcherWork* work);                 /* 1: one more may come, and he is counted */
s32 fn_7F16F948(void);                              /* how high the alarm is (a guess) */
void fn_7F16FB9C(Vec4* at, s32* map, s32 isNear);   /* where a new one can come from; isNear: also near to Snake */
s32 fn_7F170008(s32 on);                            /* a bit of x330_ of all; 0 */
void fn_7F1701E4(s32 alarm);                        /* sets mAlarmLeast */
WatcherGroup* fn_7F170200(s32 team, s32 group);
s32 fn_7F170224(WatcherSquad* squad, WatcherTeam* team);        /* adds it, -1: there is no room */
s32 fn_7F170284(WatcherTeam* team, WatcherGroup* group);
WatcherWork* fn_7F170428(u32 name);                 /* the one whose control has that name, NULL: none */

/* What the squad's actor calls (Game/SquadCommand.c). */
void fn_7F1704DC(WatcherSquad* squad);              /* it is empty */
void fn_7F1706F0(WatcherSquad* squad);              /* does nothing */
void fn_7F1706F4(WatcherSquad* squad);              /* reads its messages */
void fn_7F1709B8(WatcherSquad* squad);              /* who hears the noise best */

#endif
