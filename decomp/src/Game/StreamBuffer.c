#include "Game/StreamBuffer.h"
#include "Engine/DiscReader.h"
#include "Engine/Thread.h"

enum { kBuffers = 2 };

/* Memory is copied in pieces as large as a quarter of the smallest block. */
typedef struct TwoDoubles {
    f64 a, b;
} TwoDoubles;

#define HEAD(at) ((StreamBlockHead*)(at))

static StreamBuffer* sReading;              /* the disk reads for this one */
static StreamBuffer sBuffers[kBuffers];
static s32 sSemaphore;                      /* held by who works with the buffers */

static s32 BytesFromTo(StreamBuffer* self, u8* from, u8* to);
static s32 StreamBufferMoveRest(StreamBuffer* self, u8* block);
static void StreamRequestFinish(DiscRequest* request);

void StreamBuffersInit(void) {
    SemaphoreSetup setup;

    setup.mFirst = 1;
    setup.mMost = 1;
    sSemaphore = fn_8000D660(&setup);
}

/* The disk has read a piece. */
static void StreamPieceRead(DiscRequest* request) {
    StreamBuffer* self = sReading;
    u8* next;
    u8* to;
    u8* block;
    u8* end;

    self->mTo = request->mTo;
    self->mWhere = request->mWhere;
    if (self->mIsStopped || self->mIsAllRead) {
        StreamRequestFinish(request);
        goto done;
    }
    block = self->mLast;
    for (;;) {
        next = block + HEAD(block)->mSize;
        to = self->mTo;
        if (next <= to - sizeof(StreamBlockHead)) {
            block = next;
            if (HEAD(next)->mKind == kBlockLast) {
                self->mIsAllRead = 1;
                self->mLast = next;
                StreamRequestFinish(request);
                goto done;
            }
        } else {
            if (next > self->mEnd || to + kDiscSector > self->mEnd) {
                if (StreamBufferMoveRest(self, block) < 0) {
                    self->mCut = block;
                    StreamRequestFinish(request);
                    goto done;
                }
                request->mTo = self->mTo;
                request->mSize -= (self->mTo - self->mMemory + kDiscSector - 1) / kDiscSector * kDiscSector;
                if (request->mSize < request->mDone) {
                    request->mSize = request->mDone;
                }
            } else if (to >= self->mEnd) {
                end = self->mMemory + self->mSize;
                if (to < end - sizeof(StreamBlockHead)) {
                    HEAD(to)->mKind = kBlockJump;
                }
                self->mTo = self->mLast = request->mTo = self->mMemory;
                self->mEnd = end;
            }
            break;
        }
        self->mLast = next;
    }
    if (request->mDone >= request->mSize) {
done:
        self->mIsRead = 0;
        sReading = NULL;
    }
}

/* The block that the memory's end cuts goes to the start, and the disk goes on behind it. -1: there is no room yet. */
static s32 StreamBufferMoveRest(StreamBuffer* self, u8* block) {
    s32 room;
    TwoDoubles* from;
    TwoDoubles* to;

    room = BytesFromTo(self, block, self->mFirst);
    if (room == 0) {
        room = self->mSize;
    }
    if (BytesFromTo(self, block, self->mMemory + HEAD(block)->mSize) > room) {
        return -1;
    }
    from = (TwoDoubles*)block;
    to = (TwoDoubles*)self->mMemory;
    while ((u8*)from < self->mTo) {
        *to++ = *from++;
    }
    self->mTo = (u8*)to;
    HEAD(block)->mKind = kBlockJump;
    room = self->mSize - (self->mTo - self->mMemory);
    self->mEnd = self->mTo + room / kDiscSector * kDiscSector;
    self->mLast = self->mMemory;
    return 0;
}

static s32 BytesFromTo(StreamBuffer* self, u8* from, u8* to) {
    s32 way = to - from;

    if (way < 0) {
        way += self->mSize;
    }
    return way;
}

static void StreamRequestFinish(DiscRequest* request) {
    request->mSize = request->mDone;
}

/* Fills the room there is. */
static s32 StreamBufferRead(StreamBuffer* self) {
    s32 room, piece;

    if (DiscStatus() != kDiscIdle) {
        return 0;
    }
    if (self->mCut != NULL) {
        if (StreamBufferMoveRest(self, self->mCut) < 0) {
            return -1;
        }
        self->mCut = NULL;
    }
    room = self->mFirst - self->mTo;
    if (room < 0) {
        room += self->mEnd - self->mMemory;
    }
    room = room / kDiscSector * kDiscSector;
    if (self->mTo + room >= self->mEnd) {
        piece = self->mEnd - self->mTo;
    } else {
        piece = -1;
    }
    sReading = self;
    self->mIsRead = 1;
    DiscReadPieces(self->mTo, self->mWhere, room, StreamPieceRead, piece);
    return 0;
}

static void StreamBufferSetMemory(StreamBuffer* self, u8* memory, s32 size) {
    self->mMemory = memory;
    self->mSize = size;
}

static void StreamBufferStart(StreamBuffer* self, s32 where) {
    self->mIsAllRead = 0;
    self->mIsStopped = 0;
    self->mEnd = self->mMemory + self->mSize;
    self->mCut = NULL;
    self->mTo = self->mLast = self->mFirst = self->mMemory;
    self->mWhere = where;
    self->mIsSearched = 0;
    self->x3c_ = 0;
    self->mState = -1;
    sReading = self;
    self->mIsRead = 1;
    DiscReadPieces(self->mTo, self->mWhere, self->mSize, StreamPieceRead, -1);
}

static s32 StreamBufferStep(StreamBuffer* self) {
    s32 status, size;
    u8* first;
    s32 isAllRead;

    if (self->mIsSearched) {
        return 1;
    }
    status = DiscStatus();
    isAllRead = self->mIsAllRead;
    if (isAllRead || self->mIsStopped) {
        self->mState = 0;
        return 0;
    }
    if (self->mState == -1) {
        if (status != kDiscIdle) {
            return 1;
        }
        self->x18_ = self->mMemory;
        self->mState = 1;
    }
    first = self->mFirst;
    while (first != self->mLast) {
        if (HEAD(first)->mKind == kBlockJump) {
            first = self->mMemory;
            continue;
        }
        if (HEAD(first)->mKind != kBlockUsed) {
            break;
        }
        first += HEAD(first)->mSize;
        if (first >= self->mMemory + self->mSize) {
            first = self->mMemory;
        }
    }
    self->mFirst = first;
    if (status == kDiscIdle && !isAllRead) {
        size = self->mSize;
        if (size - BytesFromTo(self, self->mFirst, self->mTo) > size / 3) {
            StreamBufferRead(self);
        }
    }
    return 1;
}

static StreamBuffer* StreamBufferUnused(void) {
    s32 i;

    for (i = 0; i < kBuffers; i++) {
        if (sBuffers[i].mMemory == NULL) {
            return &sBuffers[i];
        }
    }
    return NULL;
}

StreamBuffer* StreamBufferBegin(s32 where, u8* memory, s32 size, s32 unused) {
    StreamBuffer* self = StreamBufferUnused();

    StreamBufferSetMemory(self, memory, size);
    StreamBufferStart(self, where);
    return self;
}

void StreamBufferEnd(StreamBuffer* self) {
    self->mMemory = NULL;
}

s32 StreamBufferUpdate(StreamBuffer* self) {
    s32 goesOn;

    fn_8000D754(sSemaphore);
    goesOn = StreamBufferStep(self);
    fn_8000D704(sSemaphore);
    return goesOn;
}

void* fn_7F0FEA64(StreamBuffer* self, s32 kind) {
    void* found;
    u8* other = NULL;               /* these two aren't used */
    u8* other2 = NULL;

    fn_8000D754(sSemaphore);
    if (self->mIsStopped) {
        found = NULL;
    } else {
        u8* at;
        s32 before = self->mIsSearched;

        self->mIsSearched = 1;
        found = NULL;
        at = self->mFirst;
        while (at != self->mLast) {
            s32 its = HEAD(at)->mKind;

            if (its != kBlockJump && its != kBlockUsed && other == NULL) {
                other = at;
            } else if (other2 == NULL && other != NULL && its != kBlockUsed) {
                other2 = at;
            }
            if (its == kBlockJump) {
                at = self->mMemory;
                continue;
            }
            if (its == kind) {
                HEAD(at)->mKind = its | kBlockTaken;
                found = at + sizeof(StreamBlockHead);
                break;
            }
            at += HEAD(at)->mSize;
            if (at >= self->mMemory + self->mSize) {
                at = self->mMemory;
            }
        }
        self->mIsSearched = before;
    }
    fn_8000D704(sSemaphore);
    return found;
}

void fn_7F0FEB80(StreamBuffer* self, void* block) {
    fn_8000D754(sSemaphore);
    ((StreamBlockHead*)block)[-1].mKind &= ~kBlockTaken;
    fn_8000D704(sSemaphore);
}

void fn_7F0FEBD4(StreamBuffer* self, void* block) {
    fn_8000D754(sSemaphore);
    ((StreamBlockHead*)block)[-1].mKind = kBlockUsed;
    fn_8000D704(sSemaphore);
}

s32 StreamBufferNextKind(StreamBuffer* self) {
    void* block = fn_7F0FEA64(self, kBlockAsked);
    s32 kind;

    if (block == NULL) {
        return 0;
    }
    kind = ((StreamBlockHead*)block)[-1].mBytes;
    fn_7F0FEBD4(self, block);
    return kind;
}

s32 fn_7F0FEC74(StreamBuffer* self, void* block) {
    return ((StreamBlockHead*)block)[-1].mSize - (s32)sizeof(StreamBlockHead);
}

void StreamBufferStop(StreamBuffer* self) {
    if (self != NULL) {
        fn_8000D754(sSemaphore);
        self->mIsStopped = 1;
        self->mIsAllRead = 1;
        self->mState = 0;
        if (self->mIsRead) {
            if (DiscStatus() != kDiscIdle) {
                fn_7F00A88C();
            }
        }
        fn_8000D704(sSemaphore);
    }
}

s32 StreamBufferState(StreamBuffer* self) {
    if (self == NULL) {
        return 0;
    }
    return self->mState;
}

s32 StreamsAreRead(void) {
    s32 isBusy = 0;

    if (DiscStatus() != kDiscIdle || sReading != NULL) {
        isBusy = 1;
    }
    return isBusy != 0;
}

s32 StreamBufferIsRead(StreamBuffer* self) {
    if (DiscStatus() == kDiscIdle) {
        self->mIsRead = 0;
        sReading = NULL;
    }
    return self->mIsRead;
}

s32 fn_7F0FEDAC(StreamBuffer* self) {
    return self->x3c_;
}
