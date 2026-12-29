#include "Engine/Actor.h"
#include "Game/LipSync.h"
#include "Game/StreamSound.h"
#include "Runtime/String.h"
#include "Sound/Voice.h"

typedef struct Mouth {
    u16 mName;                      /* 0x0  0: nobody */
    s8 mBlinks;                     /* 0x2 */
    s8 mOpen;                       /* 0x3  which picture of the mouth, 0: shut (a guess) */
} Mouth;

enum { kMouths = 6 };

typedef struct LipEvent {
    s32 mNext;                      /* 0x00  how far the next one is, 0: the last one */
    s32 mStart;                     /* 0x04 */
    s32 mLength;                    /* 0x08 */
    s32 xc_;                        /* 0x0C */
    u8 mData[4];                    /* 0x10 */
} LipEvent;

/* A block: when it begins and ends, and where its codes and events are. */
typedef struct LipBlock {
    s32 mStart;                     /* 0x0 */
    s32 mEnd;                       /* 0x4 */
    s16 mCodes;                     /* 0x8 */
    s16 mEvents;                    /* 0xA */
} LipBlock;

typedef struct LipBuffer {
    s32 x0_;                        /* 0x0 */
    LipBlock mBlock;                /* 0x4 */
} LipBuffer;

typedef struct LipSync {
    Actor mActor;                   /* 0x00 */
    Stream* mStream;                /* 0x30 */
    s32 mKind;                      /* 0x34 */
    s32 mState;                     /* 0x38  0: needs a block, 1: waits for its time, 2: runs */
    s32 x3c_;                       /* 0x3C */
    s32 x40_;                       /* 0x40 */
    s32 mTime;                      /* 0x44  so far the codes were followed, -1: nothing yet */
    LipBlock* mBlock;               /* 0x48 */
    u8* mCode;                      /* 0x4C  the next one, NULL: all are done */
    s32 mWho;                       /* 0x50  whose mouth, from 1 on */
    s32 mWait;                      /* 0x54 */
    LipEvent* mEvent;               /* 0x58 */
    s32 mEventEnd;                  /* 0x5C  0: it hasn't begun */
    StreamClock mClock;             /* 0x60 */
} LipSync;
CHECK_SIZEOF(LipSync, 0x68);

extern LipBuffer lbl_80574730;      /* a block as it was in the stream; how big it may be isn't known */
static s32 sEventCount;             /* 80574714 */
static Mouth sMouths[kMouths];      /* 80574718 */

static void MouthSet(s32 who, s32 open) {
    Mouth* mouth = &sMouths[who - 1];

    if (open == 4) {
        mouth->mBlinks = 1;
    } else if (open < 4) {
        mouth->mOpen = open;
    }
}

s32 LipSyncMouth(s32 name) {
    Mouth* mouth = sMouths;
    s32 i;

    for (i = 0; i < kMouths; i++) {
        if (mouth->mName == name) {
            s32 result = mouth->mBlinks << 8 | mouth->mOpen;

            mouth->mBlinks = 0;
            return result;
        }
        mouth++;
    }
    return 0;
}

static void MouthsForget(void) {
    s32 i;

    for (i = 0; i < kMouths; i++) {
        sMouths[i].mName = 0;
    }
}

static void MouthSetName(s32 who, s32 name) {
    sMouths[who - 1].mName = name;
}

static void LipSyncShut(LipSync* self) {
    if (self->mCode != NULL) {
        Mouth* mouth = sMouths;
        s32 i;

        for (i = 0; i < kMouths; i++) {
            mouth->mBlinks = 0;
            mouth->mOpen = 0;
            mouth++;
        }
    }
}

static s32 ReadShort(u8* at) {
    return at[0] << 8 | at[1];
}

static void LipSyncUpdate(LipSync* self) {
    s32 time;
    s32 now;

    if (StreamSoundsCount() != 0 && fn_800569E4() != 0) {
        time = fn_80051AF0(StreamSoundVoice(), 0) * 300 / 1000;
        if (time < 0) {
            time = 0;
        }
    } else {
        time = fn_7F39ADA8(&self->mClock);
    }
    if (time < 0) {
        if (self->mTime >= 0) {
            ActorEnd(self);
        }
        return;
    }
    /* how far a sound is ahead of its codes (a guess) */
    if (time > 17600) {
        now = (f32)time / 13.85;
    } else if (time > 6096) {
        now = (f32)time / 13.75;
    } else {
        now = (f32)time / 13.5;
    }
    switch (self->mState) {
    case 0: {
        s32 size;
        void* block = fn_7F0FEA64(self->mStream->mBuffer, self->mKind);

        if (block == NULL) {
            if (StreamIsOver(self->mStream)) {
                ActorEnd(self);
            }
            return;
        }
        size = fn_7F0FEC74(self->mStream->mBuffer, block);
        memcpy(&lbl_80574730, block, size);
        fn_7F0FEBD4(self->mStream->mBuffer, block);
        if (self->mBlock == NULL) {
            LipBlock* taken = &lbl_80574730.mBlock;
            LipEvent* event;

            self->mBlock = taken;
            self->mCode = (u8*)taken + taken->mCodes;
            event = (LipEvent*)((u8*)taken + taken->mEvents);
            if (event->mNext == 0 && event->mStart == 0 && event->mLength == 0) {
                event = NULL;
            }
            self->mEvent = event;
            self->mEventEnd = 0;
            self->mWait = 0;
        }
        self->mState = 1;
    }
    case 1:
        if (now < self->mBlock->mStart) {
            return;
        }
        self->mTime = self->mBlock->mStart;
        self->mState = 2;
    case 2: {
        LipEvent* event = self->mEvent;

        if (event != NULL) {
            if (self->mEventEnd == 0) {
                if (now >= event->mStart) {
                    gLipSyncEvent = event->mData;
                    sEventCount++;
                    self->mEventEnd = event->mStart + event->mLength;
                }
            } else if (now >= self->mEventEnd) {
                LipEvent* next;

                self->mEventEnd = (s32)(gLipSyncEvent = next = NULL);
                if (event->mNext != 0) {
                    next = (LipEvent*)((u8*)event + event->mNext);
                }
                self->mEvent = next;
            }
        }
        if (self->mCode != NULL) {
            while (self->mTime < now) {
                self->mTime++;
                self->mWait--;
                while (self->mWait <= 0) {
                    s32 code = *self->mCode++;

                    if (code & 0x80) {
                        MouthSet(self->mWho, code >> 4 & 7);
                        self->mWait = code & 0xF;
                    } else {
                        switch (code >> 4) {
                        case 0:
                            MouthSet(self->mWho, 0);
                            self->mCode = NULL;
                            goto done;
                        case 1:
                            MouthSet(self->mWho, code & 0xF);
                            self->mWait = *self->mCode++;
                            break;
                        case 2:
                            MouthSetName(code & 0xF, ReadShort(self->mCode));
                            self->mCode += 2;
                            break;
                        case 4:
                            self->mWho = code & 0xF;
                            break;
                        case 5:
                            MouthSet(self->mWho, code & 0xF);
                            self->mWait = ReadShort(self->mCode);
                            self->mCode += 2;
                            break;
                        case 6:
                            self->mWait = *self->mCode++;
                            break;
                        }
                    }
                }
            }
        }
    done:
        if (now > self->mBlock->mEnd) {
            self->mBlock = NULL;
            self->mState = 0;
        }
        break;
    }
    }
}

static void LipSyncEnd(LipSync* self) {
    LipSyncShut(self);
    gLipSyncEvent = NULL;
}

static void* NewLipSync(Stream* stream, s32 kind) {
    LipSync* self = ActorNew(1, 0x2000, sizeof(LipSync), 0xF2);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)LipSyncUpdate, (ActorFunc)LipSyncEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mStream = stream;
        self->mKind = kind;
        MouthsForget();
        self->x3c_ = 0;
        self->x40_ = 0;
        self->mTime = -1;
        self->mBlock = NULL;
        self->mState = 0;
        sEventCount = 0;
        fn_7F39AD54(&self->mClock, 0);
    }
    return self;
}

s32 LipSyncEventCount(void) {
    return sEventCount;
}

static StreamKind sKind = {NULL, 0, NewLipSync};

s32 LipSyncAddKind(void) {
    fn_7F018020(&sKind, 7);
    return 0;
}
