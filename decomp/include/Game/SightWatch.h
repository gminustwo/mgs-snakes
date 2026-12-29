#ifndef GAME_SIGHTWATCH_H
#define GAME_SIGHTWATCH_H

#include "Engine/Math.h"

/* Watches whether anything of the maps stands between two points that move. Each frame one of so many pieces of the way is looked at.
   *result: 1: free for so many frames, -1: something was in the way in all of them, 0: neither. kinds and the masks: as fn_7F10B744 takes
   them; x4c: above 0, nobody reads it. */
void* NewSightWatch(s32 maps, Vec4* from, Vec4* to, s32 kinds, s32 wallMask, s32 floorMask, s32* result, f32 x4c, s32 frames,
                    s32 pieces);                            /* 7F22E20C */

#endif
