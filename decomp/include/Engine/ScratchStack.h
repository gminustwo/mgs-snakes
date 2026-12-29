#ifndef ENGINE_SCRATCHSTACK_H
#define ENGINE_SCRATCHSTACK_H

#include "types.h"

/* Pieces of the scratchpad (Engine/Scratchpad.h) taken from its end, given back in the opposite order. */
void ScratchReset(void);                    /* 7F0FB8B8 */
void* ScratchTake(s32 size);                /* 7F0FB8F0  NULL: no room, or 16 are out already */
void ScratchGiveBack(void);                 /* 7F0FB95C  the last one */

#endif
