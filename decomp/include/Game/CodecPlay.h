#ifndef GAME_CODECPLAY_H
#define GAME_CODECPLAY_H

#include "types.h"

/* Actors that the codec's screen has as children, for its faces. The names are guesses. */

/* Game/CodecChange.c: a face whose picture changes by itself. list: textures, the end is below 0; the first one stays longer. Times in 1/300 s;
 * below 0: the usual ones */
struct CodecChange;
struct CodecFace;
struct CodecChange* NewCodecChange(s32 side, s32 r4, s32 person, s32 time, s32 more, s32* list);    /* 7F195FA4 */
struct CodecFace* CodecChangeFace(struct CodecChange* self);                                        /* 7F195DC0 */
void CodecChangeAdd(s32 side, s32 r4, s32 r5, s32 r6, s32 r7, s32 r8, s32 r9);   /* 7F195894  for fn_7F19F1D4, now and after each change */

/* Game/CodecSway.c */
struct CodecSway;
struct CodecSway* NewCodecSway(void);                       /* 7F196534 */

/* Game/CodecStatic.c: a side is disturbed now and then */
struct CodecStatic;
struct CodecStatic* NewCodecStatic(s32 side);               /* 7F19684C */

/* What CodecChange is told */
enum {
    kCodecStopChange = 0x70,
    kCodecChangeSet = 0x71          /* with the side << 24 and a number that nobody uses */
};

#endif
