#ifndef GAME_CODECPARTS_H
#define GAME_CODECPARTS_H

#include "Engine/Actor.h"

/* The small actors that the codec's screen has as children. Their times are 1/300 s: 5 of them a frame. The names are guesses. */

/* Game/CodecMovie.c: a movie in place of the faces. One at a time. */
void CodecMovieEnd(void);                                   /* 7F18CB34  it goes with its next update */
void CodecMovieShow(s32 on);                                /* 7F18CB54  on or not, it is shown */
void* NewCodecMovie(void* picture);                         /* 7F18CDDC  what of the screen's layout it goes into */

/* Game/CodecNoise.c: a sound again and again, as when the talk is wound on. The other kinds make nothing. */
enum { kCodecNoiseSkip = 1 };
void* fn_7F18D1A8(s32 side, s32 kind, s32 length);          /* length 0: until it is told to stop */

/* Game/CodecVibration.c */
void* NewCodecVibration(s32 strength, s32 length);          /* 7F18D388  the second motor; length 0: only one frame */

/* Game/CodecLines.c: when something is said */
s32 CodecIsSaid(void);                                      /* 7F1920E8 */
s32 CodecLinesInit(void);                                   /* 7F1921F8 */

/* What the parts are told (ActorSendToChildren) */
enum {
    kCodecStopNoise = 0x23,
    kCodecStopVibration = 0x33,
    kCodecQuiet = 0x43,
    kCodecStopSkip = 0x44,
    kCodecStopAll = 0x53,           /* all noises that have a kind */
    kCodecStopOthers = 0x54         /* all but the one of the skipping */
};

#endif
