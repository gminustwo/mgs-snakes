#ifndef GAME_SCREENHAZE_H
#define GAME_SCREENHAZE_H

#include "Engine/Math.h"

typedef struct ScreenHaze ScreenHaze;

ScreenHaze* NewScreenHaze(const Matrix* at, f32 size, f32 sway);        /* 7F3DA324  or the one there is already */
ScreenHaze* ScreenHazeGet(void);                                        /* 7F3DA498  NULL: none */
void ScreenHazePuff(ScreenHaze* self, Vec4* at, s32 life, f32 rise, f32 size);  /* 7F3DA4A8  one more, if there is room */
void* NewHazeSource(const Matrix* at);                                  /* 7F3DA7CC  Game/HazeSource.c: makes such puffs. It ignores the place */

#endif
