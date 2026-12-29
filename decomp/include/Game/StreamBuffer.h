#ifndef GAME_STREAMBUFFER_H
#define GAME_STREAMBUFFER_H

#include "Game/Stream.h"

/* A stream from the disk goes round in its memory: read at one end, its blocks taken out at the other. */

enum {                              /* StreamBlockHead.mKind */
    kBlockUsed = 0,                 /* room for others */
    kBlockAsked = 0x10,             /* its mBytes is the next kind to come (a guess) */
    kBlockTaken = 0x80,             /* added to a kind: somebody has it */
    kBlockLast = 0xF0,
    kBlockJump = 0xFF               /* goes on at the memory's start */
};

typedef struct StreamBuffer {
    s32 mState;                     /* 0x00  -1: nothing is there yet, 0: over, 1 */
    s32 mWhere;                     /* 0x04  on the disk, see Engine/DiscReader.h */
    u8* mMemory;                    /* 0x08  NULL: this buffer isn't used */
    s32 mSize;                      /* 0x0C */
    u8* mEnd;                       /* 0x10  up to here it is read, then from the start again */
    u8* mFirst;                     /* 0x14  the first block that isn't used up */
    u8* x18_;                       /* 0x18  mMemory */
    u8* mCut;                       /* 0x1C  a block that didn't fit at the end and has to be moved to the start as soon as there is room */
    u8* mTo;                        /* 0x20  where the disk's next bytes go */
    u8* mLast;                      /* 0x24  the last block that is there as a whole, or the one that isn't quite */
    s32 x28_;
    s32 mIsRead;                    /* 0x2C  the disk is busy with it */
    s32 mIsAllRead;                 /* 0x30 */
    s32 mIsStopped;                 /* 0x34 */
    s32 mIsSearched;                /* 0x38  nothing may move now */
    s32 x3c_;                       /* 0x3C  0 */
} StreamBuffer;
CHECK_SIZEOF(StreamBuffer, 0x40);

void StreamBuffersInit(void);                                       /* 7F0FE400 */
StreamBuffer* StreamBufferBegin(s32 where, u8* memory, s32 size, s32 unused);       /* 7F0FE9A8  no buffer free isn't looked for */
void StreamBufferEnd(StreamBuffer* buffer);                         /* 7F0FE9FC */
s32 StreamBufferUpdate(StreamBuffer* buffer);                       /* 7F0FEA08  0: all is read */
s32 StreamBufferNextKind(StreamBuffer* buffer);                     /* 7F0FEC24  from a block of the kind 0x10, 0: none is there */
void StreamBufferStop(StreamBuffer* buffer);                        /* 7F0FEC80 */
s32 StreamBufferState(StreamBuffer* buffer);                        /* 7F0FECFC */
s32 StreamsAreRead(void);                                           /* 7F0FED14 */
s32 StreamBufferIsRead(StreamBuffer* buffer);                       /* 7F0FED64 */
s32 fn_7F0FEDAC(StreamBuffer* buffer);                              /* x3c_ */

#endif
