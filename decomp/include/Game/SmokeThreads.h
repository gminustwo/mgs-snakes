#ifndef GAME_SMOKETHREADS_H
#define GAME_SMOKETHREADS_H

#include "Engine/Math.h"

/* 7F40EF10  Thin threads of smoke (Game/SmokeThread.h) from a place, another one every 16 or 17 frames, for 180 frames at first. color: red in
 * the lowest byte, alpha in the highest. Messages: 0 {.., how long, 1/300 s}: more of them; 0x8000 a matrix: another place. */
void* NewSmokeThreads(const Matrix* at, u32 color);

#endif
