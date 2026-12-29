#ifndef GAME_STAGE_H
#define GAME_STAGE_H

#include "types.h"

extern s32 gStageLoad;                              /* 80556CC0  nonzero: a stage has to be loaded; 0x10, 0x40, 0x80: how */

extern s32 gStageReturns;                           /* 805560E8  StageReturnSet brought a new name */

void StageReturnSet(const char* name);              /* 7F012184 */
void StageNameSet(s32 unused, const char* name);    /* 7F0121F0 */
char* StageNameGet(void);                           /* 7F012240 */
void StageArgumentSet(s32 which, const char* text); /* 7F012278 */
char* StageArgumentGet(s32 which);                  /* 7F0122B0 */
void StageArgumentsClear(void);                     /* 7F0122CC */
s32 StageLoadAgain(void);                           /* 7F0192E0  what StageLoadCommand put off for the change of disks */
void StageLoadForget(void);                         /* 7F019308 */

#endif
