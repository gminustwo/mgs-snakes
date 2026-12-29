#ifndef GAME_STREAMSOUND_H
#define GAME_STREAMSOUND_H

#include "Game/Stream.h"

/* The sound in a stream: the blocks of kind 1 go through a ring of memory to the sound driver. There are two at a time. */

/* The time of a stream without a sound. */
typedef struct StreamClock {
    u32 mSince;                     /* 0x0  ms, when it was started */
    s32 mTime;                      /* 0x4  the time then */
} StreamClock;

void fn_7F39AD54(StreamClock* clock, s32 time);             /* starts it */
s32 fn_7F39ADA8(StreamClock* clock);                        /* its time now */

s32 StreamSoundsCount(void);                                /* 7F018438 */
s32 StreamSoundTake(s32 sound);                             /* 7F01848C  below 0: any. -1: it is taken */
void StreamSoundLeave(s32 sound);                           /* 7F0184E4 */
void StreamSoundVolume(s32 sound, s32 volume);              /* 7F018CCC */
void StreamSoundPause(Stream* stream);                      /* 7F018D14 */
void StreamSoundGoOn(Stream* stream);                       /* 7F018D40 */
void StreamSoundMark(s32 sound, s32 on);                    /* 7F018D6C */
s32 StreamSoundInit(void);                                  /* 7F018E1C */
s32 StreamSoundVoice(void);                                 /* 7F018E6C  the driver's number of the last one */

#endif
