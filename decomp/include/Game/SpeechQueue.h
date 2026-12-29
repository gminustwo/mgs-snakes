#ifndef GAME_SPEECHQUEUE_H
#define GAME_SPEECHQUEUE_H

#include "types.h"

/* What the figures say, one line after the other: up to six voices wait, and the subtitles that go with them. */

void SpeechClear(void);                     /* 7F09116C */
s32 SpeechAddVoice(s32 voice);              /* 7F091254  -1: full */
s32 SpeechAddText(s32 text);                /* 7F091290  -1: full */
void SpeechAddLater(s32 voice, s32 frames); /* 7F0912CC  one voice, by itself, */
void SpeechSetLaterText(s32 text);          /* 7F0912EC  and its subtitle */
void SpeechUpdate(void);                    /* 7F0912F8  every frame */
s32 SpeechHasEnded(void);                   /* 7F091608  a line did in this frame */
s32 SpeechHasBegun(void);                   /* 7F091618 */
s32 SpeechIsOn(void);                       /* 7F091628 */
s32 SpeechWasSaid(s32 voice);               /* 7F091644  once: that one was the last, and nobody speaks */
s32 SpeechWasPlaying(void);                 /* 7F0916A0  as of the last update */
s32 SpeechPlays(void);                      /* 7F0916B0 */
void SpeechStop(u8 frames);                /* 7F09170C */

#endif
