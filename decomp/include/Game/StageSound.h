#ifndef GAME_STAGESOUND_H
#define GAME_STAGESOUND_H

#include "types.h"

s32 StageSoundVolume(void);                 /* 7F11CC74  40 or 100: how loud voices are now (a guess), in percent */
void* NewStageSound(s32 name, s32 map);     /* 7F11CFE0  made from a script */

void fn_7F16E250(u8 frames, s32 level);     /* unless something with a higher level goes on (a guess) */
void fn_7F20F008(s32 percent);              /* sets lbl_7F47F6A8 */

#endif
