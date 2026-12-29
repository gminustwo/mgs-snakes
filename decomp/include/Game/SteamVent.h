#ifndef GAME_STEAMVENT_H
#define GAME_STEAMVENT_H

#include "Engine/Math.h"

/* Steam that shoots out of a hole again and again. fn_7F20F008, how loud all of them are, is declared in Game/StageSound.h. */

void* NewSteamVent(s32 name, s32 where);                    /* 7F20EDF0  made from a script */
s32 fn_7F20EF40(Vec4 at, Angles angles, s32 frames, s32 force);     /* one blast, where Metal Gear Rex sets its foot down; -1: no memory */
s32 SteamVentCommand(void);                                 /* 7F20F050  script: "p", how loud they are in percent */

#endif
