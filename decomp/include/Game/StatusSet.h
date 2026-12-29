#ifndef GAME_STATUSSET_H
#define GAME_STATUSSET_H

#include "types.h"

/* Changing the words of Game/Status.h, and those that say what the heads-up display shows. */
extern s32 HudWindowFlags;          /* 80556CB8  0x800 the usual one, 0x200 the item window is open, 0x100 the weapon window */
extern s32 gHudFlags2;              /* 80556CBC  more of them (a guess) */

void fn_7F0208B8(void);             /* empty */
s32 DiskRegion(void);               /* 7F0208BC */
void GameStatusSet(s32 bits);       /* 7F0208E4 */
void GameStatusClear(s32 bits);     /* 7F0208F8 */
void GameStatus2Set(s32 bits);      /* 7F02090C */
void GameStatus2Clear(s32 bits);    /* 7F020920 */
void HudFlags2Set(s32 bits);        /* 7F020934 */
void HudFlags2Clear(s32 bits);      /* 7F020948 */

#endif
