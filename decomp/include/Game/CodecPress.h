#ifndef GAME_CODECPRESS_H
#define GAME_CODECPRESS_H

#include "types.h"

/* On the codec L2 and R2 make somebody say something, another thing for each of four strengths they are pressed with (Game/CodecPress.c). */
void CodecPressOff(void);                           /* 7F18C548 */
void CodecPressOn(void);                            /* 7F18C56C */
void CodecPressLeave(void);                         /* 7F18C590  it ends when nothing is being said */
void CodecPressSetSounds(s32 isLeft, s32* sounds);  /* 7F18C5B4  four, the weakest first; -1: nothing */
void* NewCodecPress(void);                          /* 7F18CA74  NULL if there is one */

#endif
