#include "Engine/Actor.h"
#include "Game/CodecParts.h"
#include "Game/CodecPlay.h"
#include "Game/CodecTools.h"
#include "Game/SoundPlace.h"
#include "Runtime/String.h"

/* Now and then one side of the codec is disturbed, as if the reception was bad. */

typedef struct CodecStatic {
    Actor mActor;                   /* 0x00 */
    s32 mSide;                      /* 0x30 */
    s32 mKind;                      /* 0x34  for fn_7F18D1A8, or -1: nothing this time */
    s32 mLength;                    /* 0x38 */
    s32 mWait;                      /* 0x3C */
    s32 mTime;                      /* 0x40  5 a frame */
    s32 mSound;                     /* 0x44 */
    s8 mEnds : 1;                   /* 0x48 */
    u8 x49_[3];
} CodecStatic;
CHECK_SIZEOF(CodecStatic, 0x4C);

typedef struct StaticChoice {
    s32 mPercent;                   /* 0x00  how often */
    s32 mKind;                      /* 0x04 */
    s32 mWait;                      /* 0x08 */
    s32 mShortest, mLongest;        /* 0x0C */
} StaticChoice;

static CodecStatic* sStatics[2] = {NULL, NULL};         /* nobody sets them */
static StaticChoice sChoices[2] = {
    {60, -1, 150, 200, 450},
    {40, 2, 80, 70, 120},
};

static void StaticChoose(CodecStatic* self) {
    s32 number = rand() % 100;
    s32 i = 0;
    s32 shortest;

    while (number >= sChoices[i].mPercent) {
        number -= sChoices[i].mPercent;
        i++;
    }
    self->mKind = sChoices[i].mKind;
    shortest = sChoices[i].mShortest;
    self->mLength = shortest + rand() % (sChoices[i].mLongest - shortest);
    self->mWait = sChoices[i].mWait + rand() % 100 + self->mLength;
    self->mTime = 0;
}

static void StaticUpdate(CodecStatic* self) {
    if (self->mEnds) {
        ActorEnd(self);
        return;
    }
    if ((self->mTime += 5) < self->mWait) {
        return;
    }
    if (self->mKind >= 0) {
        void* noise = fn_7F18D1A8(self->mSide, self->mKind, self->mLength);

        if (self->mKind == 0) {
            SoundPlay(0x20, 63, self->mSound);
        }
        if (noise != NULL) {
            ActorLink(self, noise);
        }
    }
    StaticChoose(self);
}

static void StaticEnd(CodecStatic* self) {
}

static s32 StaticMessage(CodecStatic* self, s32 message, s32 value) {
    s32 result = 0;

    switch (message) {
    case kCodecStopNoise:
        self->mEnds = 1;
        break;
    default:
        result = ActorDefaultMessage(self, message, value);
        break;
    }
    return result;
}

static s32 StaticInit(CodecStatic* self, s32 side) {
    if (sStatics[side] != NULL) {
        return -1;
    }
    ActorSetMessage(self, (ActorMessageFunc)StaticMessage);
    self->mLength = 0;
    StaticChoose(self);
    self->mSide = side;
    self->mEnds = 0;
    self->mSound = side == 0 ? 89 : 202;
    return 0;
}

CodecStatic* NewCodecStatic(s32 side) {
    CodecStatic* self = CodecActorNew(1, sizeof(CodecStatic), 0xF0);

    if (self == NULL) {
        return NULL;
    }
    ActorSetFuncs(self, (ActorFunc)StaticUpdate, (ActorFunc)StaticEnd);
    self->mActor.mFlags |= 0x80;
    self->mActor.mSibling = NULL;
    self->mActor.mOwner = NULL;
    self->mActor.mChild = NULL;
    self->mActor.mMessage = ActorDefaultMessage;
    if (StaticInit(self, side) != 0) {
        ActorEnd(self);
        return NULL;
    }
    return self;
}
