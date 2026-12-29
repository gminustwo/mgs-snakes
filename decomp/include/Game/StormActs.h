#ifndef GAME_STORMACTS_H
#define GAME_STORMACTS_H

#include "Game/StormSquad.h"

/* What the guards of Game/StormSquad.h do: WatcherActs.mFunc. */

void fn_7F37B5FC(WatcherActs* acts, s32 time);                              /* goes, by xf4e_ */
void fn_7F37BA74(WatcherActs* acts, s32 time);                              /* throws something to mGoTo */
void fn_7F37BED8(WatcherActs* acts, s32 time);                              /* throws three */
void fn_7F37C1BC(WatcherActs* acts, s32 time);                              /* shoots a grenade there (a guess) */
void fn_7F37C39C(WatcherActs* acts, s32 time);                              /* loads his gun */
void fn_7F37C5E8(WatcherActs* acts, s32 time);
void fn_7F37C70C(WatcherActs* acts, s32 time);                              /* changes xa8_ of his face */
void fn_7F37C9FC(WatcherActs* acts, s32 time);                              /* he is startled, or the like (a guess) */
void fn_7F37CB40(WatcherActs* acts, s32 time);                              /* throws something at Snake */

extern Vec4 gStormThrowAt[3];                                               /* where fn_7F37BED8 throws to */

#endif
