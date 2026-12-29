#ifndef GAME_BODYARCS_H
#define GAME_BODYARCS_H

#include "Game/Body.h"

/* Electric arcs around a body for so many frames, -1: until a message to the name ends them. They wait for a message (0) to begin.
   color: red is the highest byte */
void* NewBodyArcs(s32 name, Body* body, u32 color, s32 frames);         /* 7F17D254 */

#endif
