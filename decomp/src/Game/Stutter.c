#include "Engine/Actor.h"
#include "Engine/System.h"
#include "Game/SceneActors.h"

/* For a scene: the picture moves on only now and then, for some time. */

typedef struct Stutter {
    Actor mActor;                   /* 0x00 */
    s32 mTime;                      /* 0x30 */
    s32 mLeft;                      /* 0x34 */
    s32 x38_;                       /* 0x38  1 */
    u8 x3c_[8];
    s32 mPeriod;                    /* 0x44  updates that are passed over */
    s32 mCount;                     /* 0x48 */
} Stutter;
CHECK_SIZEOF(Stutter, 0x4C);

extern s32 lbl_7F4932E0;            /* 1: this frame's picture is made as usual (a guess; 7F3B75BC looks at it) */

void StutterUpdate(Stutter* self) {
    if (gPause == 0) {
        self->mLeft -= gFrameTicks * 5 + 5;
        self->mCount++;
        if (self->mLeft < 0) {
            self->mLeft = 0;
        }
        lbl_7F4932E0 = 0;
        if (self->mCount > self->mPeriod) {
            self->mCount = 0;
            self->x38_ = 1;
            lbl_7F4932E0 = 1;
        }
    }
    if (self->mLeft == 0) {
        ActorEnd(self);
    }
}

void StutterEnd(Stutter* self) {
    lbl_7F4932E0 = 1;
}

s32 StutterInit(Stutter* self, s32 time) {
    self->mTime = time;
    self->mLeft = time;
    self->x38_ = 1;
    self->mCount = 0;
    lbl_7F4932E0 = 1;
    return 0;
}

void* NewStutter(s32 time, s32 period) {
    Stutter* self = ActorNew(10, 0x2000, sizeof(Stutter), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)StutterUpdate, (ActorFunc)StutterEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mPeriod = period;
        if (StutterInit(self, time) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
