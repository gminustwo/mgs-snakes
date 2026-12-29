#ifndef GAME_SQUADCOMMAND_H
#define GAME_SQUADCOMMAND_H

#include "Game/Watcher.h"
#include "Game/WatcherHurt.h"         /* lbl_8057110C (option 'o') and lbl_80571110 ('z') */

/* Game/SquadCommand.c: the actor that keeps gWatcherSquad (Game/Watcher.h). Game/SquadMembers.c is the first part of the same file. */

extern s32 lbl_80571104;            /* gFrames when the pad shook last because a guard is near (a guess), */
extern s32 lbl_80571108;            /* 1: the next time there is a sound as well */
extern s32* lbl_80571114;           /* gWatcherSquad.mFlags */
extern s32 lbl_80571118;            /* only cleared here */
extern s32 lbl_8057111C;            /* number of the MapRoutes where Snake is looked for, -1: none */
extern s32 lbl_80571124;            /* frames since the play is lost because somebody saw him (a guess) */

void* fn_7F173370(s32 name, s32 map);       /* script command (table 7F46ED84) */

#endif
