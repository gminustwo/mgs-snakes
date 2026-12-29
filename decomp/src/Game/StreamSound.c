#include "Engine/Actor.h"
#include "Engine/Memory.h"
#include "Game/Stream.h"
#include "Game/StreamSound.h"
#include "Runtime/String.h"
#include "Sdk/OS.h"
#include "Sound/Driver.h"
#include "Sound/Playing.h"
#include "Sound/Stream.h"
#include "Sound/StreamParts.h"
#include "Sound/Voice.h"

/* StreamRequest::mState */
enum { kRequestWanted = 1, kRequestFilled = 2, kRequestStop = 3, kRequestStopped = 4, kRequestGivenBack = 5 };

/* The first block. */
typedef struct SoundHead {
    s32 mBlocks;                    /* 0x0 */
    s32 mBlockSize;                 /* 0x4 */
} SoundHead;

typedef struct StreamSound {
    Actor mActor;                   /* 0x00 */
    s32 mKind;                      /* 0x30 */
    Stream* mStream;                /* 0x34 */
    struct StreamBuffer* mBuffer;   /* 0x38 */
    SoundHead mHead;                /* 0x3C */
    u32 mVoice;                     /* 0x44 */
    OSMessageQueue mQueue;          /* 0x48 */
    void* mMessages[16];            /* 0x68 */
    StreamRequest* mFirst;          /* 0xA8 */
    StreamRequest* mLast;           /* 0xAC */
    s32 mOver;                      /* 0xB0  no more blocks come */
    s32 mStop;                      /* 0xB4 */
    s32 mSize;                      /* 0xB8  the ring: one block more than the head says */
    s32 mUsed;                      /* 0xBC */
    u8* mRead;                      /* 0xC0 */
    u8* mWrite;                     /* 0xC4 */
    u8* mMemory;                    /* 0xC8 */
} StreamSound;
CHECK_SIZEOF(StreamSound, 0xCC);


static void StreamSoundUpdate(StreamSound* self);

static s32 sCount;                  /* 805566F8 */
static s32 sTaken;                  /* 805566FC */
static s32 sMarked;                 /* 80556700 */
static StreamKind sKind;            /* 80556704 */
static s32 sVoice;                  /* 80556710 */

s32 StreamSoundsCount(void) {
    return sCount;
}

static s32 StreamSoundTakeAny(void) {
    if (!(sTaken & 1)) {
        sTaken |= 1;
        return 0;
    }
    if (!(sTaken & 2)) {
        sTaken |= 2;
        return 1;
    }
    return -1;
}

s32 StreamSoundTake(s32 sound) {
    if (sound < 0) {
        return StreamSoundTakeAny();
    }
    if (sTaken & (1 << sound)) {
        return -1;
    }
    sTaken |= 1 << sound;
    return sound;
}

static void StreamSoundFree(s32 sound);

void StreamSoundLeave(s32 sound) {
    StreamSoundFree(sound);
}

static void StreamSoundFree(s32 sound) {
    sTaken &= ~(1 << sound);
}

static void StreamSoundEnd(StreamSound* self) {
    if (ActorIsEndedByOthers(self) || ActorIsEndedByLevel(self)) {
        sMarked &= ~(1 << self->mStream->mSound);
    }
    GV_FreeMemory(self->mMemory);
    self->mStream->mStopped = 0;
    self->mStream->mLastCount = -1;
    sCount--;
}

static void SoundFill(StreamSound* self);

/* Stops the voice, then goes on until the driver has said so. */
static void StreamSoundStop(StreamSound* self) {
    if (self->mStop != 0) {
        ActorEnd(self);
    } else {
        if (self->mVoice != 0 && fn_80051BB0(self->mVoice, 0, 0) != 0) {
            fn_80050B54(self->mVoice, 0);
            self->mVoice = 0;
            sVoice = 0;
            self->mOver = 1;
        }
        SoundFill(self);
    }
}

static void StreamSoundSetStop(StreamSound* self);

static s32 StreamSoundMessage(StreamSound* self, s32 message, s32 value) {
    if (message == 0xFF01) {
        self->mActor.mFlags |= kActorEndedByOwner;
        StreamSoundSetStop(self);
        return 1;
    }
    return 0;
}

static void StreamSoundSetStop(StreamSound* self) {
    ActorSetUpdate(self, (ActorFunc)StreamSoundStop);
}

/* Gives a request back empty. */
static void SoundGiveBack(StreamRequest* request) {
    request->mState = kRequestGivenBack;
    request->mLast = 1;
    request->mFilled = 0;
    StreamRequestFilled(request);
}

/* Takes what the driver asks for and fills as much of it as there is. */
static void SoundFill(StreamSound* self) {
    void* message;
    StreamRequest* request;
    s32 goOn = 1;

    while ((u8)OSReceiveMessage(&self->mQueue, &message, 0)) {
        request = message;
        if (self->mStop != 0) {
            SoundGiveBack(request);
            continue;
        }
        switch ((s8)request->mState) {
            case kRequestWanted:
                if (self->mLast != NULL) {
                    request->mNext = NULL;
                    self->mLast->mNext = request;
                    self->mLast = request;
                } else {
                    request->mNext = NULL;
                    self->mLast = request;
                    self->mFirst = request;
                }
                break;
            case kRequestFilled:
                break;
            case kRequestStop:
                request->mState = kRequestStopped;
                StreamRequestStopped(request);
                self->mStop = 1;
                while ((request = self->mFirst) != NULL) {
                    if (request == self->mLast) {
                        self->mFirst = NULL;
                        self->mLast = NULL;
                    } else {
                        self->mFirst = request->mNext;
                    }
                    request->mNext = NULL;
                    SoundGiveBack(request);
                }
                StreamSoundSetStop(self);
                break;
        }
    }
    while (goOn && (request = self->mFirst) != NULL) {
        s32 used = self->mUsed;
        s32 size;

        switch (request->mState) {
            case kRequestWanted:
                size = request->mSize;
                if (self->mOver != 0 && size >= used) {
                    memset(request->mTo, 0, request->mSize);
                    size = used;
                    request->mLast = 1;
                }
                if (size <= used) {
                    u8* to = request->mTo;
                    s32 part = self->mMemory + self->mSize - self->mRead;

                    if (part > size) {
                        memcpy(to, self->mRead, size);
                        self->mRead += size;
                    } else {
                        memcpy(to, self->mRead, part);
                        to += part;
                        part = size - part;
                        self->mRead = self->mMemory;
                        memcpy(to, self->mRead, part);
                        self->mRead += part;
                    }
                    if (self->mFirst == self->mLast) {
                        self->mFirst = NULL;
                        self->mLast = NULL;
                    } else {
                        self->mFirst = self->mFirst->mNext;
                    }
                    request->mNext = NULL;
                    self->mUsed -= size;
                    request->mState = kRequestFilled;
                    request->mFilled = size;
                    StreamRequestFilled(request);
                } else {
                    goOn = 0;
                }
                break;
        }
    }
}

static void StreamSoundUpdate(StreamSound* self) {
    s32 size;
    void* next;
    void* block = fn_7F0FEA64(self->mBuffer, self->mKind);

    if (block != NULL) {
        if (fn_7F0FEC74(self->mBuffer, block) != 0) {
            fn_7F0FEB80(self->mBuffer, block);
        } else {
            self->mOver = 1;
            fn_7F0FEBD4(self->mBuffer, block);
        }
    }
    if (self->mOver == 0 && self->mSize - self->mUsed >= self->mHead.mBlockSize) {
        next = fn_7F0FEA64(self->mBuffer, self->mKind);
        if (next != NULL) {
            size = fn_7F0FEC74(self->mBuffer, next);
            if (size == 0) {
                self->mOver = 1;
                fn_7F0FEBD4(self->mBuffer, next);
            } else if (self->mSize - self->mUsed >= size) {
                memcpy(self->mWrite, next, size);
                self->mUsed += size;
                self->mWrite += size;
                if (self->mWrite == self->mMemory + self->mSize) {
                    self->mWrite = self->mMemory;
                }
                fn_7F0FEBD4(self->mBuffer, next);
            }
        }
    }
    SoundFill(self);
}

static s32 StreamSoundStart(StreamSound* self) {
    SoundHead* head = fn_7F0FEA64(self->mBuffer, self->mKind);

    if (head != NULL) {
        self->mHead = *head;
        self->mSize = (self->mHead.mBlocks + 1) * self->mHead.mBlockSize;
        self->mMemory = GV_AllocMemory(self->mSize);
        self->mWrite = self->mMemory;
        self->mRead = self->mMemory;
        self->mOver = 0;
        self->mStop = 0;
        self->mFirst = NULL;
        self->mLast = NULL;
        self->mUsed = 0;
        OSInitMessageQueue(&self->mQueue, self->mMessages, 16);
        self->mVoice = fn_800502C8(100, 0x21, 0, 0, &self->mQueue);
        sVoice = self->mVoice;
        fn_7F39AD00()->mStreams[self->mStream->mSound] = 0;
        fn_7F0FEBD4(self->mBuffer, head);
        if (sMarked & (1 << self->mStream->mSound)) {
            StreamSoundMark(self->mStream->mSound, 1);
        }
    } else {
        self->mStop = 1;
        return -1;
    }
    fn_7F39AD00();
    return 0;
}

static void* NewStreamSound(Stream* stream, s32 kind) {
    StreamSound* self;
    s32 sound = stream->mSound;

    if (sound < 0) {
        sound = StreamSoundTakeAny();
        if (sound < 0) {
            return NULL;
        }
    }
    self = ActorNew(1, 0x8000, sizeof(StreamSound), 0xF2);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)StreamSoundUpdate, (ActorFunc)StreamSoundEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        ActorSetMessage(self, (ActorMessageFunc)StreamSoundMessage);
        self->mStream = stream;
        self->mStream->mSound = sound;
        self->mBuffer = stream->mBuffer;
        self->mKind = kind;
        stream->mTime = -1;
        if (StreamSoundStart(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    sCount++;
    return self;
}

void StreamSoundVolume(s32 sound, s32 volume) {
    if (sound == 0) {
        SoundCommand(volume | 0xFBFE0000, NULL);
    } else if (sound == 1) {
        SoundCommand(volume | 0xFBFF0000, NULL);
    }
}

void StreamSoundPause(Stream* stream) {
    SoundCommand(0xFF000019, NULL);
}

void StreamSoundGoOn(Stream* stream) {
    SoundCommand(0xFF00001A, NULL);
}

void StreamSoundMark(s32 sound, s32 on) {
    s32 code = 0;

    if (on) {
        if (sound == 0) {
            code = 0xFF00001B;
        } else if (sound == 1) {
            code = 0xFF00001D;
        }
        sMarked |= 1 << sound;
    } else {
        code = 0xFF00001E;
        if (sound == 0) {
            code = 0xFF00001C;
        }
        sMarked &= ~(1 << sound);
    }
    if (code != 0) {
        SoundCommand(code, NULL);
    }
}

s32 StreamSoundInit(void) {
    sTaken = 0;
    sMarked = 0;
    sKind.mNew = NewStreamSound;
    fn_7F018020(&sKind, 1);
    return 0;
}

s32 StreamSoundVoice(void) {
    return sVoice;
}
