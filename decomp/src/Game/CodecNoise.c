#include "Engine/Actor.h"
#include "Game/CodecParts.h"
#include "Game/CodecTools.h"
#include "Game/SoundPlace.h"

/* A sound that is played again and again: while the codec's talk is wound on, and when the script asks for it. */

typedef struct CodecNoise {
    Actor mActor;                   /* 0x00 */
    s32 mSide;                      /* 0x30  which face it belongs to. Only the second one's is heard */
    s32 x34_;                       /* 0x34  mSide + 2 */
    s32 mKind;                      /* 0x38 */
    s32 mTime;                      /* 0x3C */
    s32 mLength;                    /* 0x40  0: until it is told to stop */
    s32 mEndTime;                   /* 0x44  how long it has been ending */
    u8 x48_[8];
    struct {
        s32 mTime;                  /* 0x50  since the last sound */
        s8 mIsOn : 1;               /* 0x54 */
    } mSound;
    s8 mEnds : 1;                   /* 0x58 */
} CodecNoise;
CHECK_SIZEOF(CodecNoise, 0x5C);

enum { kEndLength = 30 };           /* it isn't heard any more by then (a guess) */

static CodecNoise* sNoises[2] = {NULL, NULL};               /* the newest of each side */
static s32 sNoiseCounts[2] = {0, 0};

static void CodecNoiseStart(CodecNoise* self) {
    self->mSound.mTime = 0;
    self->mSound.mIsOn = 1;
}

static void CodecNoisePlay(CodecNoise* self) {
    if (self->mSide != 0 && self->mSound.mIsOn) {
        self->mSound.mTime += 5;
        if (self->mSound.mTime >= 15) {
            self->mSound.mTime -= 15;
            SoundPlay(0, 63, 0xC6);
        }
    }
}

static void CodecNoiseUpdate(CodecNoise* self) {
    CodecNoisePlay(self);
    self->mTime += 5;
    if (self->mEnds) {
        if (self->mEndTime >= kEndLength) {
            ActorEnd(self);
        } else {
            self->mEndTime += 5;
        }
    } else if (self->mLength > 0 && self->mTime > self->mLength) {
        self->mEnds = 1;
        self->mEndTime = self->mTime - self->mLength;
    }
}

static void CodecNoiseEnd(CodecNoise* self) {
    if (self == sNoises[self->mSide]) {
        sNoises[self->mSide] = NULL;
    }
    sNoiseCounts[self->mSide]--;
}

static s32 CodecNoiseMessage(void* actor, s32 message, s32 value) {
    CodecNoise* self = actor;
    s32 result = 0;

    switch (message) {
    case kCodecStopNoise:
        self->mEnds = 1;
        self->mEndTime = kEndLength;
        break;
    case kCodecQuiet:
        if (self->mKind == kCodecNoiseSkip) {
            self->mSound.mIsOn = 0;
        }
        break;
    case kCodecStopSkip:
        if (self->mKind == kCodecNoiseSkip) {
            self->mEnds = 1;
            self->mEndTime = kEndLength;
        }
        break;
    case kCodecStopAll:
        if (self->mKind != 0) {
            self->mEnds = 1;
            self->mEndTime = kEndLength;
        }
        break;
    case kCodecStopOthers:
        if (self->mKind != kCodecNoiseSkip) {
            self->mEnds = 1;
            self->mEndTime = kEndLength;
        }
        break;
    default:
        result = ActorDefaultMessage(self, message, value);
        break;
    }
    return result;
}

static s32 CodecNoiseInit(CodecNoise* self, s32 side, s32 length) {
    self->mSide = side;
    self->x34_ = side + 2;
    self->mTime = 0;
    self->mLength = length;
    self->mEnds = 0;
    self->mKind = kCodecNoiseSkip;
    CodecNoiseStart(self);
    ActorSetMessage(self, CodecNoiseMessage);
    sNoises[side] = self;
    sNoiseCounts[side]++;
    return 0;
}

void* fn_7F18D1A8(s32 side, s32 kind, s32 length) {
    CodecNoise* self = NULL;

    if (kind == kCodecNoiseSkip) {
        self = CodecActorNew(1, sizeof(CodecNoise), 0xEF);
        if (self == NULL) {
            return NULL;
        }
        ActorSetFuncs(self, (ActorFunc)CodecNoiseUpdate, (ActorFunc)CodecNoiseEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (CodecNoiseInit(self, side, length) != 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
