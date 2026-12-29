#ifndef GAME_STREAM_H
#define GAME_STREAM_H

#include "types.h"

/* What the actors that a stream from the disk makes for its kinds of blocks know about it. */
typedef struct Stream {
    s32 mName;                      /* 0x00  a guess: what a script function is told */
    s32 mState;                     /* 0x04  2: nothing more comes */
    s32 mTime;                      /* 0x08 */
    struct StreamBuffer* mBuffer;   /* 0x0C */
    s16 mPriority;                  /* 0x10  the subtitles of a higher one win */
    s16 mSound;                     /* 0x12  which of the two streamed sounds, -1: none yet */
    s32 mStopped;                   /* 0x14  the time stands still until its sound has begun */
    s32 mLastCount;                 /* 0x18  vertical blanks when the time was last moved on, -1: not yet */
    s32 mCallback;                  /* 0x1C  a script function's name << 8 (a guess) */
} Stream;

typedef struct StreamKind {
    struct StreamKind* mNext;       /* 0x0 */
    s32 mKind;                      /* 0x4 */
    void* (*mNew)(Stream* stream, s32 kind);        /* 0x8 */
} StreamKind;

/* What is before a block's contents. */
typedef struct StreamBlockHead {
    s32 mKind;                      /* 0x0  see Game/StreamBuffer.h */
    s32 mSize;                      /* 0x4  0x10 more than the contents */
    s32 mTime;                      /* 0x8 */
    s32 mBytes;                     /* 0xC  see 7F0244F0 */
} StreamBlockHead;

void* fn_7F0FEA64(struct StreamBuffer* buffer, s32 kind);       /* the next block of that kind, NULL: none there */
void fn_7F0FEB80(struct StreamBuffer* buffer, void* block);     /* takes a mark off it (a guess): it stays for later */
void fn_7F0FEBD4(struct StreamBuffer* buffer, void* block);     /* is through with it */
s32 fn_7F0FEC74(struct StreamBuffer* buffer, void* block);      /* its contents' size */
void fn_7F018020(StreamKind* kind, s32 number);                 /* adds a kind of blocks */

struct StreamSkip;
void StreamSkipUpdate(struct StreamSkip* self);                            /* 7F022908 */
void* NewStreamSkip(Stream* stream, s32 kind);                  /* 7F02298C */
s32 StreamIsOver(Stream* stream);                               /* 7F024A44 */

#endif
