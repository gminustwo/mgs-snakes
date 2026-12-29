#ifndef GAME_PADREPEAT_H
#define GAME_PADREPEAT_H

#include "Engine/Pad.h"

/* The first pad's buttons for a menu: one that stays down counts as pressed again after a while. */
typedef struct PadRepeat {
    s32 mButtons;                   /* 0x00 */
    s32 mPressed;                   /* 0x04  since the last frame */
    s32 mRepeated;                  /* 0x08  the same, and those that count again */
    s32 xc_;
    s32 mFrames[32];                /* 0x10  how long each is down */
} PadRepeat;
CHECK_SIZEOF(PadRepeat, 0x90);

void fn_7F306FA4(PadRepeat* repeat, s32 first, s32 every, s32 isOff);       /* isOff: the frames are counted, but nothing counts again */

#endif
