#include "Engine/Actor.h"
#include "Game/CodecFace.h"
#include "Game/CodecParts.h"
#include "Game/CodecPlay.h"
#include "Game/CodecTools.h"
#include "Game/Layout.h"
#include "Game/Picture.h"
#include "Runtime/String.h"

typedef struct ChangeStep {
    struct ChangeStep* mNext;       /* 0x00 */
    s32 mNumbers[6];                /* 0x04 */
} ChangeStep;
CHECK_SIZEOF(ChangeStep, 0x1C);

typedef struct CodecChange {
    Actor mActor;                   /* 0x00 */
    s32 mSide;                      /* 0x30 */
    s32 mPerson;                    /* 0x34 */
    s32 x38_;
    s32 mShortest;                  /* 0x3C */
    s32 mMore;                      /* 0x40  how much longer it may take */
    s32 mLength;                    /* 0x44  until the next change */
    s32 mTime;                      /* 0x48 */
    s32 x4c_;                       /* 0x4C  see kCodecChangeSet */
    s32 mLast;                      /* 0x50  the picture that is shown, -1: another one is over it */
    s32 mCount;                     /* 0x54 */
    s32* mList;                     /* 0x58 */
    s32 mSet;                       /* 0x5C  of textures, for mPicture */
    Picture* mPicture;              /* 0x60 */
    CodecFace* mFace;               /* 0x64 */
    ChangeStep* mSteps;             /* 0x68 */
    s8 mHasPicture : 1;             /* 0x6C  now and then another picture covers the face */
    s8 mEnds : 1;
    u8 x6d_[3];
} CodecChange;
CHECK_SIZEOF(CodecChange, 0x70);

typedef struct FacePlace {
    s32 mNumbers[6];                /* angles are 4096 to a circle, the others thousandths */
} FacePlace;

enum { kPersonWithPicture = 0x64B3F4 };

/* a number of 16 bits, from the high half of rand's (the console's rand has only 15 bits: it is always 0) */
#define RAND() (rand() >> 16)

static s32 sPictures[2] = {0x5C68DB, 0x8FC20D};
static FacePlace sPlaces[2] = {
    {{1000000, 10565, -18, -1477, -2, 9897}},
    {{601793, 7250, -262, 14421, 6, 10796}},
};
static CodecChange* sChanges[kCodecFaces] = {NULL, NULL};

void CodecChangeAdd(s32 side, s32 r4, s32 r5, s32 r6, s32 r7, s32 r8, s32 r9) {
    CodecChange* self = sChanges[side];

    if (self != NULL) {
        ChangeStep* step = CodecAlloc(sizeof(ChangeStep));

        if (step != NULL) {
            step->mNumbers[0] = r4;
            step->mNumbers[1] = r5;
            step->mNumbers[2] = r6;
            step->mNumbers[3] = r7;
            step->mNumbers[4] = r8;
            step->mNumbers[5] = r9;
            step->mNext = self->mSteps;
            self->mSteps = step;
            fn_7F19F1D4(side, r4, r5, r6, r7, r8, r9);
        }
    }
}

#define TO_ANGLE(x) (3.1415927f * (2.0f * (x)) / 4096.0f)

static void ChangePlaceFace(CodecChange* self, s32 which) {
    f32 first = sPlaces[which].mNumbers[2];
    f32 second = sPlaces[which].mNumbers[4];

    first = TO_ANGLE(first);
    second = TO_ANGLE(second);
    fn_7F19EF68(self->mSide, sPlaces[which].mNumbers[0] / 1000.0f, sPlaces[which].mNumbers[1] / 1000.0f, first, sPlaces[which].mNumbers[3] / 1000.0f, second, sPlaces[which].mNumbers[5] / 1000.0f);
}

static void ChangeUpdate(CodecChange* self) {
    s32 which;
    ChangeStep* step;

    if (self->mEnds) {
        ActorEnd(self);
        return;
    }
    self->mTime += 5;
    if (self->mTime < self->mLength) {
        return;
    }
    which = self->mCount;
    self->mTime -= self->mLength;
    if (self->mHasPicture && RAND() % 100 < 10) {
        which = RAND() % 2;
        fn_7F18D1A8(self->mSide, 1, 3);
        fn_7F2E3F94(self->mPicture, sPictures[which], self->mSet);
        fn_7F2E1D24(self->mPicture, 128, 128, 128, 128);
        self->mPicture->mFlags &= ~kPictureUnseen;
        ChangePlaceFace(self, which);
        self->mLast = -1;
        self->mLength = RAND() % 10 + 25;
        return;
    }
    which = RAND() % (which - 1);
    if (which >= self->mLast) {
        which++;
    }
    self->mLast = which;
    if (self->mHasPicture) {
        self->mPicture->mFlags |= kPictureUnseen;
    }
    fn_7F18D1A8(self->mSide, RAND() % 3 != 0, 3);
    self->mFace = fn_7F1A02F4(0, self->x38_, self->mSide, self->mList[which], self->mPerson);
    for (step = self->mSteps; step != NULL; step = step->mNext) {
        fn_7F19F1D4(self->mSide, step->mNumbers[0], step->mNumbers[1], step->mNumbers[2], step->mNumbers[3], step->mNumbers[4],
            step->mNumbers[5]);
    }
    self->mLength = self->mShortest + RAND() % self->mMore;
    if (which == 0) {
        self->mLength = self->mLength * 3 / 2;
    }
}

static void ChangeEnd(CodecChange* self) {
    ChangeStep* step;
    ChangeStep* next;

    if (self->mHasPicture) {
        fn_7F2E18D4(self->mPicture);
        fn_7F2E4330(self->mSet);
    }
    for (step = self->mSteps; step != NULL; step = next) {
        next = step->mNext;
        CodecFree(step);
    }
    if (self == sChanges[self->mSide]) {
        sChanges[self->mSide] = NULL;
    }
}

static s32 ChangeMessage(CodecChange* self, s32 message, s32 value) {
    s32 result = 0;

    switch (message) {
    case kCodecStopChange:
        self->mEnds = 1;
        break;
    case kCodecChangeSet:
        if (value >> 24 == self->mSide) {
            self->x4c_ = value & 0xFFFFFF;
        }
        break;
    default:
        result = ActorDefaultMessage(self, message, value);
        break;
    }
    return result;
}

CodecFace* CodecChangeFace(CodecChange* self) {
    return self->mFace;
}

static s32 ChangeInit(CodecChange* self, s32 side, s32 r5, s32 person, s32 time, s32 more, s32* list) {
    s32 count;

    ActorSetMessage(self, (ActorMessageFunc)ChangeMessage);
    self->mSide = side;
    self->mSteps = NULL;
    self->mHasPicture = 0;
    self->mEnds = 0;
    self->mPerson = person;
    self->mShortest = 150;
    if (time >= 0) {
        self->mShortest = time;
    }
    self->mMore = 250;
    if (more >= 0) {
        self->mMore = more;
    }
    if (person == kPersonWithPicture) {
        self->mHasPicture = 1;
        self->mSet = fn_7F2E425C(0x7232C8);
        self->mPicture = fn_7F2E17D4(kPictureTexture, side + 2, NULL);
        fn_7F2E1D00(self->mPicture, 512.0f, 384.0f);
        fn_7F2E1D24(self->mPicture, 128, 128, 128, 128);
        self->mPicture->mFlags |= 0x2000;
        self->mPicture->mFlags |= kPictureUnseen;
    }
    for (count = 0; list[count] >= 0; count++) {
    }
    self->mCount = count;
    self->mLength = self->mShortest + RAND() % self->mMore;
    self->mLength = self->mLength * 3 / 2;
    self->mTime = 0;
    self->x38_ = r5;
    self->mList = list;
    self->mLast = 0;
    self->mFace = fn_7F1A02F4(0, r5, side, list[0], person);
    self->x4c_ = -1;
    sChanges[side] = self;
    return 0;
}

CodecChange* NewCodecChange(s32 side, s32 r4, s32 person, s32 time, s32 more, s32* list) {
    CodecChange* self = CodecActorNew(1, sizeof(CodecChange), 0xF0);

    if (self == NULL) {
        return NULL;
    }
    ActorSetFuncs(self, (ActorFunc)ChangeUpdate, (ActorFunc)ChangeEnd);
    self->mActor.mFlags |= 0x80;
    self->mActor.mSibling = NULL;
    self->mActor.mOwner = NULL;
    self->mActor.mChild = NULL;
    self->mActor.mMessage = ActorDefaultMessage;
    if (ChangeInit(self, side, r4, person, time, more, list) != 0) {
        ActorEnd(self);
        return NULL;
    }
    return self;
}
