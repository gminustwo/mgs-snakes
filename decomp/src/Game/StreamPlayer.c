#include "Engine/Actor.h"
#include "Engine/gcn_dgd.h"
#include "Engine/Pool.h"
#include "Engine/Script.h"
#include "Game/DataFiles.h"
#include "Game/HudFlags.h"
#include "Game/Stage.h"
#include "Game/StreamBuffer.h"
#include "Game/StreamPlayer.h"
#include "Game/StreamSound.h"
#include "Game/Subtitles.h"
#include "Sound/Playing.h"
#include "Sound/Voice.h"

enum { kPlayers = 2 };

/* mStream.mState */
enum {
    kWaitsForDisk = -2,             /* the disk plays another one */
    kOpens = -1,
    kReads = 0,
    kPlays = 1,
    kRunsOut = 2                    /* nothing more comes */
};

typedef struct StreamPlayer {
    Actor mActor;                   /* 0x00 */
    Stream mStream;                 /* 0x30 */
    u8 x50_[4];
    s32 mSlot;                      /* 0x54 */
    s32 mFlags;                     /* 0x58 */
    s32 mCut;                       /* 0x5C  somebody stopped it */
    s32 mStart;                     /* 0x60  the count of vertical blanks */
    void* mMemory;                  /* 0x64 */
    s32 mSize;                      /* 0x68 */
} StreamPlayer;
CHECK_SIZEOF(StreamPlayer, 0x6C);

typedef struct StreamWork {
    Pool mPool;                     /* 0x00 */
    s32 mNext;                      /* 0x1C  the next one's number */
    s32 mNumbers[kPlayers];         /* 0x20 */
    StreamPlayer* mPlayers[kPlayers];       /* 0x28 */
    StreamKind* mKinds;             /* 0x30 */
} StreamWork;
CHECK_SIZEOF(StreamWork, 0x34);

extern u8* lbl_805ACC00;            /* the main heap's end */

static StreamWork sWork;            /* 80556638 */

static s32 StreamTakeSlot(StreamPlayer* self, s32 slot) {
    if (sWork.mPlayers[slot] == NULL) {
        sWork.mNumbers[slot] = sWork.mNext;
        sWork.mPlayers[slot] = self;
        self->mSlot = slot;
        if (++sWork.mNext < 0) {
            sWork.mNext = 1;
        }
        return sWork.mNumbers[slot];
    }
    self->mSlot = -1;
    return -1;
}

static s32 StreamTakeAnySlot(StreamPlayer* self) {
    s32 i;

    for (i = 0; i < kPlayers; i++) {
        s32 number = StreamTakeSlot(self, i);

        if (number >= 0) {
            return number;
        }
    }
    return -1;
}

static StreamPlayer* StreamFind(s32 number) {
    s32 i;

    if (number < 0) {
        return NULL;
    }
    for (i = 0; i < kPlayers; i++) {
        if (sWork.mNumbers[i] == number) {
            return sWork.mPlayers[i];
        }
    }
    return NULL;
}

static void StreamLeaveSlot(s32 number) {
    s32 i;

    for (i = 0; i < kPlayers; i++) {
        if (sWork.mNumbers[i] == number) {
            sWork.mNumbers[i] = -1;
            sWork.mPlayers[i] = NULL;
            return;
        }
    }
}

/* Makes the actor that takes the blocks of a kind. The low half of kind is the kind. */
static void StreamAddTaker(StreamPlayer* self, s32 kind) {
    s32 number = kind & 0xFFFF;
    StreamKind* at;

    for (at = sWork.mKinds; at != NULL; at = at->mNext) {
        if (at->mKind == number) {
            void* taker = at->mNew(&self->mStream, kind);

            if (taker == NULL) {
                break;
            }
            if (taker != (void*)1) {
                ActorLink(self, taker);
            }
            return;
        }
    }
    ActorLink(self, NewStreamSkip(&self->mStream, kind));
}

static void StreamMoveTime(StreamPlayer* self) {
    s32 count;

    if (self->mStream.mStopped != 0) {
        return;
    }
    count = gVBlankTotal;
    if (self->mStream.mTime < 0) {
        self->mStream.mTime = 0;
    }
    if (self->mStream.mLastCount < 0) {
        self->mStream.mLastCount = count;
    }
    if ((self->mFlags & kStreamRunsOn) || (!(self->mFlags & kStreamIsPaused) && !(gPause & 2))) {
        self->mStream.mTime += (count - self->mStream.mLastCount) * 5;
    }
    self->mStream.mLastCount = count;
}

static void StreamPause(StreamPlayer* self) {
    if (self->mFlags & kStreamPauses) {
        if (gPause & 4) {
            if (!(self->mFlags & kStreamIsPaused)) {
                StreamSoundPause(&self->mStream);
                self->mFlags |= kStreamIsPaused;
            }
        } else if (self->mFlags & kStreamIsPaused) {
            StreamSoundGoOn(&self->mStream);
            self->mFlags &= ~kStreamIsPaused;
        }
    }
}

static void StreamPlayerEnd(StreamPlayer* self) {
    Stream* stream = &self->mStream;

    if (self->mFlags & kStreamIsPaused) {
        StreamSoundGoOn(stream);
    }
    StreamLeaveSlot(stream->mName);
    if (stream->mState >= kOpens && stream->mBuffer != NULL) {
        StreamBufferEnd(stream->mBuffer);
    }
    if (self->mMemory != NULL) {
        PoolFree(&sWork.mPool, self->mMemory, self->mSize);
        self->mMemory = NULL;
    }
    if (stream->mSound >= 0) {
        StreamSoundLeave(stream->mSound);
    }
    if (self->mSlot >= 0) {
        HudFlagsClear(0x100000 << self->mSlot);
    }
    if (gStageLoad == 0 && (self->mFlags & kStreamCalls)) {
        ScriptArgs args;
        s32 cut;

        args.mCount = 1;
        args.mValues = &cut;
        cut = self->mCut != 0;
        ScriptCall((u32)self->mFlags >> 8, &args);
    }
}

/* Everything is read. */
static void StreamRunOut(StreamPlayer* self) {
    StreamMoveTime(self);
    StreamPause(self);
    if (self->mActor.mChild == NULL && StreamBufferIsRead(self->mStream.mBuffer) == 0 && fn_7F0FEDAC(self->mStream.mBuffer) == 0) {
        ActorEnd(self);
    }
}

static void StreamUpdate(StreamPlayer* self) {
    s32 kind;

    if (self->mCut != 0) {
        self->mStream.mState = kRunsOut;
        ActorSetUpdate(self, (ActorFunc)StreamRunOut);
        return;
    }
    switch (self->mStream.mState) {
        case kOpens:
            StreamBufferUpdate(self->mStream.mBuffer);
            if (StreamBufferState(self->mStream.mBuffer) == -1) {
                break;
            }
            self->mStream.mState = kReads;
        case kReads:
            StreamPause(self);
            if (self->mFlags & kStreamHolds) {
                break;
            }
            self->mStart = gVBlankTotal;
            while ((kind = StreamBufferNextKind(self->mStream.mBuffer)) != 0) {
                StreamAddTaker(self, kind);
            }
            self->mStream.mState = kPlays;
            break;
        case kPlays:
            StreamPause(self);
            StreamMoveTime(self);
            if (StreamBufferUpdate(self->mStream.mBuffer) == 0) {
                self->mStream.mState = kRunsOut;
                ActorSetUpdate(self, (ActorFunc)StreamRunOut);
            }
            break;
    }
    fn_7F3972D4(NULL, NULL);
}

static void StreamWait(StreamPlayer* self) {
    if (self->mCut != 0) {
        self->mStream.mBuffer = NULL;
        ActorEnd(self);
    } else if (StreamsAreRead() == 0) {
        self->mStream.mBuffer = StreamBufferBegin((s32)self->mStream.mBuffer, self->mMemory, self->mSize, 0);
        self->mStream.mState = kOpens;
        ActorSetUpdate(self, (ActorFunc)StreamUpdate);
    }
}

s32 NewStream(struct StreamBuffer* place, s32 size, s32 flags, s32 text) {
    StreamPlayer* self = ActorNew(1, 0x8000, sizeof(StreamPlayer), 0xF1);
    s32 number;
    s32 slot;
    void* memory;

    if (self != NULL) {
        slot = -1;
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        ActorSetFuncs(self, (ActorFunc)StreamWait, (ActorFunc)StreamPlayerEnd);
        ActorSetGroups(self, 1);
        if (flags & kStreamFirst) {
            slot = 0;
        } else if (flags & kStreamSecond) {
            slot = 1;
        }
        if (text & 0x70000000) {
            if (text & 0x50000000) {
                slot = 1;
            }
            self->mStream.mSound = StreamSoundTake(slot);
            if (self->mStream.mSound < 0) {
                ActorEnd(self);
                return -1;
            }
            StreamSoundVolume(self->mStream.mSound, 0x203F);
        }
        if (slot < 0) {
            number = StreamTakeAnySlot(self);
        } else {
            number = StreamTakeSlot(self, slot);
        }
        if (number < 0) {
            ActorEnd(self);
            return -1;
        }
        self->mStream.mName = number;
        memory = PoolAlloc(&sWork.mPool, size);
        self->mMemory = memory;
        self->mSize = size;
        if (memory == NULL) {
            ActorEnd(self);
            return -1;
        }
        HudFlagsSet(0x100000 << self->mSlot);
        self->mStream.mState = kOpens;
        if (StreamsAreRead() == 0) {
            self->mStream.mBuffer = StreamBufferBegin((s32)place, self->mMemory, self->mSize, 0);
            ActorSetUpdate(self, (ActorFunc)StreamUpdate);
        } else {
            self->mStream.mBuffer = place;
            self->mStream.mState = kWaitsForDisk;
        }
        self->mFlags = flags;
        self->mCut = 0;
        self->mStream.mTime = 0;
        self->mStream.mLastCount = -1;
        self->mStream.mStopped = 0;
        self->mStream.mCallback = flags & 0xFF;
        self->mStream.mPriority = 0x80;
        return number;
    }
    return -1;
}

void* StreamIsThere(s32 number) {
    return StreamFind(number);
}

void StreamsInit(void) {
    PoolInit(&sWork.mPool, "STREAM", lbl_805ACC00, lbl_805ACC00 + lbl_7F46B400, 0x800);
    sWork.mNext = 1;
    sWork.mKinds = NULL;
    StreamSoundInit();
    SubtitlesInit();
}

s32 StreamPlayVoice(s32 text, s32 unused, s32 flags) {
    s32 place = DataFilePlace(kDataFileVox, text);

    if (place < 0) {
        return -1;
    }
    return NewStream((struct StreamBuffer*)place, lbl_7F46B400 / 4, flags, text);
}

s32 StreamState(s32 number) {
    StreamPlayer* player = StreamFind(number);

    if (player == NULL) {
        return 3;
    }
    return player->mStream.mState;
}

void StreamGo(s32 number) {
    StreamPlayer* player = StreamFind(number);

    if (player != NULL) {
        player->mFlags &= ~kStreamHolds;
    }
}

void StreamStop(s32 number) {
    StreamPlayer* player = StreamFind(number);

    if (player != NULL) {
        if (player->mStream.mState >= kOpens) {
            StreamBufferStop(player->mStream.mBuffer);
        }
        player->mCut = 1;
        ActorSendToChildren(player, 0xFF01, 0);
    }
}

void StreamsStop(void) {
    s32 i;

    for (i = 0; i < kPlayers; i++) {
        if (sWork.mPlayers[i] != NULL) {
            StreamStop(sWork.mNumbers[i]);
        }
    }
    fn_800518D4(-1, 5, 4, 1);
    fn_800518D4(-1, 0x21, 4, 1);
    fn_80050B98(5);
    fn_800518D4(-1, 5, 4, 2);
    fn_800518D4(-1, 0x21, 4, 2);
}

s32 StreamsCount(void) {
    s32 count = 0;
    s32 i;

    for (i = 0; i < kPlayers; i++) {
        if (sWork.mPlayers[i] != NULL) {
            count++;
        }
    }
    return count;
}

void StreamSetCallback(s32 number, s32 function) {
    StreamPlayer* player = StreamFind(number);

    if (player != NULL) {
        player->mStream.mCallback = (player->mStream.mCallback & 0xFF) | (function << 8);
    }
}

void fn_7F018020(StreamKind* kind, s32 number) {
    StreamKind* at;

    for (at = sWork.mKinds; at != NULL; at = at->mNext) {
        if (at == kind) {
            return;
        }
    }
    kind->mKind = number;
    kind->mNext = sWork.mKinds;
    sWork.mKinds = kind;
}

void StreamRemoveKind(StreamKind* kind) {
    StreamKind* at;

    for (at = sWork.mKinds; at != NULL; at = at->mNext) {
        if (at == kind) {
            sWork.mKinds = at->mNext;
            return;
        }
    }
}
