#ifndef GAME_BUBBLES_H
#define GAME_BUBBLES_H

#include "types.h"

/* Bubbles in front of the camera, 64 at most ("awa" is foam), that show what is behind them bent. */
void* NewBubbles(s32 frames);                       /* 7F1BD6D8  there is only one: called again it fills it anew */

#endif
