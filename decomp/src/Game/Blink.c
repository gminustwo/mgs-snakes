#include "Game/Blink.h"
#include "Engine/Actor.h"
#include "Engine/Memory.h"
#include "Runtime/String.h"

typedef struct Blinker {
    Actor mActor;                   /* 0x00 */
    Blink* mFirst;                  /* 0x30 */
    Blink* mLast;                   /* 0x34 */
} Blinker;
CHECK_SIZEOF(Blinker, 0x38);

static Blinker* sBlinker;

static void BlinkerAdd(Blinker* self, Blink* blink) {
    blink->mPrev = self->mLast;
    blink->mNext = NULL;
    if (self->mLast != NULL) {
        self->mLast->mNext = blink;
    }
    self->mLast = blink;
    if (self->mFirst == NULL) {
        self->mFirst = blink;
    }
}

Blink* BlinkNew(BodyShadow* figure, s32 name, s32 r5) {
    Blink* blink;

    if (sBlinker == NULL) {
        return NULL;
    }
    if (figure == NULL) {
        return NULL;
    }
    blink = GV_AllocMemory(sizeof(Blink));
    if (blink == NULL) {
        return NULL;
    }
    blink->mFigure = figure;
    blink->mState = kBlinkBegins;
    blink->mMotion = -1;
    blink->mWait = 0;
    blink->mWaitMore = 0;
    blink->mTime = 0;
    FaceInit(&blink->mFace, name, r5);
    BlinkerAdd(sBlinker, blink);
    return blink;
}

s32 BlinkFree(Blink* blink) {
    Blinker* self = sBlinker;

    if (self == NULL) {
        return -1;
    }
    if (blink == NULL) {
        return -1;
    }
    if (blink->mPrev != NULL) {
        blink->mPrev->mNext = blink->mNext;
    }
    if (blink->mNext != NULL) {
        blink->mNext->mPrev = blink->mPrev;
    }
    if (self->mFirst == blink) {
        self->mFirst = blink->mNext;
    }
    if (self->mLast == blink) {
        self->mLast = blink->mPrev;
    }
    GV_FreeMemory(blink);
    return 0;
}

s32 BlinkSet(Blink* blink, s32 motion, s32 wait, s32 waitMore) {
    if (sBlinker == NULL) {
        return -1;
    }
    if (blink == NULL) {
        return -1;
    }
    blink->mWait = wait;
    blink->mWaitMore = waitMore;
    blink->mTime = 0;
    blink->mMotion = motion;
    blink->mState = kBlinkBegins;
    return 0;
}

static s32 BlinkUpdate(Blinker* self, Blink* blink) {
    switch (blink->mState) {
    case kBlinkRests:
        FacePlace(blink->mFigure, &blink->mFace);
        /* and on */
    case kBlinkBegins:
        if (blink->mMotion < 0) {
            break;
        }
        blink->mState = kBlinkMoves;
        FaceBegin(&blink->mFace, blink->mMotion);
        /* and on */
    case kBlinkMoves:
        FaceNext(&blink->mFace);
        FacePlace(blink->mFigure, &blink->mFace);
        if (!(blink->mFace.mFlags & 1)) {
            if (blink->mWait < 0) {
                blink->mMotion = -1;
                blink->mState = kBlinkRests;
            } else {
                blink->mState = kBlinkWaits;
                blink->mTime = 0;
                blink->mMore = (rand() >> 16) % (blink->mWaitMore + 1);
            }
        }
        break;
    case kBlinkWaits:
        blink->mTime += 5;
        if (blink->mTime >= blink->mWait + blink->mMore) {
            FaceBegin(&blink->mFace, blink->mMotion);
            blink->mState = kBlinkMoves;
        }
        break;
    }
    return 0;
}

static void BlinkerUpdate(Blinker* self) {
    Blink* blink;

    for (blink = self->mFirst; blink != NULL; blink = blink->mNext) {
        BlinkUpdate(self, blink);
    }
}

static void BlinkerEnd(Blinker* self) {
    Blink* blink = self->mFirst;
    Blink* next;

    while (blink != NULL) {
        next = blink->mNext;
        BlinkFree(blink);
        blink = next;
    }
    if (sBlinker == self) {
        sBlinker = NULL;
    }
}

static s32 BlinkerInit(Blinker* self) {
    if (sBlinker != NULL) {
        return -1;
    }
    self->mLast = NULL;
    self->mFirst = NULL;
    sBlinker = self;
    return 0;
}

void* NewBlinker(void) {
    Blinker* self = ActorNew(1, 0x2000, sizeof(Blinker), 0);

    if (self == NULL) {
        return NULL;
    }
    ActorSetFuncs(self, (ActorFunc)BlinkerUpdate, (ActorFunc)BlinkerEnd);
    self->mActor.mFlags |= 0x80;
    self->mActor.mSibling = NULL;
    self->mActor.mOwner = NULL;
    self->mActor.mChild = NULL;
    self->mActor.mMessage = ActorDefaultMessage;
    if (BlinkerInit(self)) {
        ActorEnd(self);
        return NULL;
    }
    return self;
}
