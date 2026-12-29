#ifndef GAME_CODECTOOLS_H
#define GAME_CODECTOOLS_H

#include "types.h"

/* What the files of the codec's screen share (Game/CodecTools.c). The names are guesses. */

s32 CodecMemoryStart(void);                                 /* 7F1935A0  nothing is counted yet */
void fn_7F1935B8(void);                                     /* does nothing */
s32 fn_7F1935BC(void);                                      /* 0; the screen waits while it isn't (a guess) */
s32 CodecMemoryTake(void);                                  /* 7F1935C4  the bytes that were asked for, and starts again */
s32 CodecMemoryUsed(void);                                  /* 7F1935DC */
void* CodecActorNew(s32 list, s32 size, s32 order);         /* 7F1935EC */
void* CodecAlloc(s32 size);                                 /* 7F193618  counts it */
void CodecFree(void* p);                                    /* 7F193648 */
void CodecFreeLater(void* p);                               /* 7F193668 */

/* Who answers at a frequency (Game/CodecCalls.c). A procedure of the script; with kCodecCallRemove it is taken away again. */
enum { kCodecCallRemove = 0x80000000 };
void CodecCallsClear(void);                                 /* 7F193688 */
void CodecCallsReset(void);                                 /* 7F1936C0 */
void CodecCallSet(s32 frequency, s32 proc, s32 value);      /* 7F1937B0  goes with what is called by the player */
void CodecCallSetFirst(s32 frequency, s32 proc);            /* 7F1937E8  is looked for first */
s32 CodecCallFind(s32 frequency, s32* value);               /* 7F193820  the procedure, or -1 */

/* The picture of the game that closes in on Snake's head and goes back (Game/CodecZoom.c) */
struct CodecZoom;
struct CodecZoom* NewCodecZoom(s32 isBack, s32 atOnce);     /* 7F194698  isBack: from Snake to the whole picture */
s32 CodecZoomBack(struct CodecZoom* self, s32 atOnce);      /* 7F19476C  NULL: the one there is; -1: there is none */
s32 CodecZoomIsIn(void);                                    /* 7F1947C0  also when there is none */
s32 CodecZoomIsOut(void);                                   /* 7F1947F0 */

#endif
