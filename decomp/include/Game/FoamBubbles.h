#ifndef GAME_FOAMBUBBLES_H
#define GAME_FOAMBUBBLES_H

#include "Engine/Math.h"

/* 7F40B564  Bubbles ("awa") that shoot out of a place, slow down and sway upward, up to 300. offset: from the matrix, which is looked at
 * every frame, as it is turned; color: red in the lowest byte, alpha in the highest; force isn't used. Messages:
 *   0 begin, 1 no more bubbles, 2 {.., force * 100, how many at most, how many each frame, how long they last (300: a second)},
 *   3 {.., picture 0 or 1}, 4 {.., speed upward * 100} */
void* NewFoamBubbles(Matrix* matrix, const Vec4* offset, u32 color, f32 force);

#endif
