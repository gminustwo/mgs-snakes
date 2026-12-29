#ifndef GAME_LIPSYNC_H
#define GAME_LIPSYNC_H

#include "types.h"

/* How the mouths move to a speech from the disk: a kind of blocks in its stream (Game/Stream.h). Up to six people. */

s32 LipSyncMouth(s32 name);         /* 7F1A1610  0 to 3: how far somebody's mouth is open (a guess); 0x100: he has blinked since the last call */
s32 LipSyncEventCount(void);        /* 7F1A1C28  how many of the speech's events have begun */
s32 LipSyncAddKind(void);           /* 7F1A1C38  returns 0 */
extern void* gLipSyncEvent;         /* 80574710  the contents of the event that lasts now, or NULL */

#endif
