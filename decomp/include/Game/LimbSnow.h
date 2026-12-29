#ifndef GAME_LIMBSNOW_H
#define GAME_LIMBSNOW_H

#include "Engine/Math.h"

struct Control;

/* Snow (or the like) that comes off a figure's hands, elbows, knees and feet and falls: the faster they move, the more. */

/* colors: r, g, b, a from the top; the second one's a is what the darker copy has. Frames: how long a flake lives, from and to.
   time: that long new ones come, 0: until a message ends it. kind 2, 4: snow; 1: drops (a guess) */
void* NewLimbSnow(s32 name, s32 control, s16 r5, s16 r6, s16 pieces, s16 points, s32 color, s32 darkColor, f32 size, f32 sizeRange,
                  s32 minFrames, s32 maxFrames, s32 time, s32 kind);        /* 7F352010 */
void* NewLimbSnowScript(s32 name, s32 script);                              /* 7F35215C */
void* NewLimbSnowOn(s32 name, struct Control* control, s16 r5, s16 r6, s16 pieces, s16 points, s32 time, f32 size, f32 sizeRange,
                    u32 color, u32 darkColor, s32 minFrames, s32 maxFrames);        /* 7F352350  on somebody who has no name */

#endif
