#ifndef GAME_STREAMPLAYER_H
#define GAME_STREAMPLAYER_H

#include "Game/Stream.h"

/* Plays streams from the disk: speech with its subtitles, demos, codec talks. Two can run at a time; each is known by a number. */

enum {
    kStreamHolds = 1,               /* its blocks are not handed out until StreamGo */
    kStreamCalls = 2,               /* flags >> 8: the script function that is told when it is over */
    kStreamPauses = 4,              /* stops with the game */
    kStreamIsPaused = 8,
    kStreamFirst = 0x10,            /* which of the two it has to be; none of these bits: any */
    kStreamSecond = 0x20,
    kStreamRunsOn = 0x40            /* its time goes on whatever happens */
};

extern const s32 lbl_7F46B400;      /* the memory for streams; it follows the main heap */

s32 NewStream(struct StreamBuffer* place, s32 size, s32 flags, s32 text);   /* 7F017B38  its number, -1: it can't be */
void* StreamIsThere(s32 number);                                /* 7F017D3C */
void StreamsInit(void);                                         /* 7F017D5C */
s32 StreamPlayVoice(s32 text, s32 unused, s32 flags);           /* 7F017DC4  from shared/vox.dat */
s32 StreamState(s32 number);                                    /* 7F017E28  3: there is none */
void StreamGo(s32 number);                                      /* 7F017E5C */
void StreamStop(s32 number);                                    /* 7F017E90 */
void StreamsStop(void);                                         /* 7F017EF0  all, and the sounds */
s32 StreamsCount(void);                                         /* 7F017FA4 */
void StreamSetCallback(s32 number, s32 function);               /* 7F017FDC */
void StreamRemoveKind(StreamKind* kind);                        /* 7F018058 */

s32 fn_7F16F8E0(s32 r3, s32 r4);                                /* how far the scene's stream is (a guess) */

#endif
