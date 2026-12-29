#ifndef GAME_WATERBUBBLES_H
#define GAME_WATERBUBBLES_H

#include "types.h"

/* Small bubbles in the water around the camera, groups of 256. */
void* NewWaterBubbles(s32 name, s32 script);                /* 7F1D64F4  options 'n' groups, 'i' off, 'c' color, 's' speeds and sizes */
void* fn_7F1D6768(s32 frames, u32 color, s32 groups);       /* for a scene; the frames and the color are not used */

#endif
