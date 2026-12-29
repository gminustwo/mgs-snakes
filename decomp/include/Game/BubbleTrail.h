#ifndef GAME_BUBBLETRAIL_H
#define GAME_BUBBLETRAIL_H

#include "Engine/Math.h"

/* Bubbles that something leaves behind under water. source: where it is, must last as long as the trail. color: red is the highest byte,
 * 0: the usual one. */
void* NewBubbleTrail(Vec4* source, s32 frames, u32 color);          /* 7F1D6EF0 */
void BubbleTrailColorCommand(char* at);                             /* 7F1D6FD0  a script's: the color of all from now on, 0: as above */

#endif
