#ifndef GAME_LENSBUBBLES_H
#define GAME_LENSBUBBLES_H

#include "types.h"

/* 64 bubbles in front of the camera, drawn as one mesh, that show what is behind them bent (Game/Bubbles.h has another kind). */
void* NewLensBubbles(s32 frames);                   /* 7F220018  there is only one: called again, half of them begin anew */
void LensBubblesPush(f32 x, f32 y);                 /* 7F220104  moves them in the next frame, if there are any */

#endif
