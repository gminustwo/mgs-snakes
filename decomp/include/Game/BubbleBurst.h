#ifndef GAME_BUBBLEBURST_H
#define GAME_BUBBLEBURST_H

#include "Engine/Math.h"

/* A cloud of bubbles from one place: up to pieces * points of them (1024 at most), some thirty more in each frame. way: how they fly off.
 * color: r, g, b from the top. isWide: from below falling water, several meters wide; 0: from somebody's mouth, up to the surface. */
void* NewBubbleBurst(s32 name, Vec4* place, Vec4* way, f32 minSize, f32 maxSize, s32 minFrames, s32 maxFrames, s32 color, s32 pieces,
                     s32 points, s32 isWide);           /* 7F353EE0 */

#endif
