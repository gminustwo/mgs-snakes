#include "Game/Effects.h"
#include "Game/Items.h"
#include "Game/SnakeActor.h"

/* Tells the prints of Snake's feet on the ground (Game/GroundPrints.c) when one of them comes down. */

enum { kItemDisguise = 6 };         /* gItemNames has no name for it; guards and cameras can overlook him with it (a guess: their uniform) */

typedef struct SnakeSteps {
    Actor mActor;                   /* 0x00 */
    Motion* mMotion;                /* 0x30  his */
    void* mPrints;                  /* 0x34  fn_7F1F5448's */
    s32 mFeet;                      /* 0x38  what it is told: 1: the right one, 2: the left one, 4: he wears kItemDisguise,
                                             8: he has put it on or off (guesses) */
    s32 mItem;                      /* 0x3C  in his hand a frame ago */
    s16 mIsNew;                     /* 0x40  told since the last frame */
    s16 mTime;                      /* 0x42  frames since then */
    s16 mLeft, mRight;              /* 0x44  the frames of the motion when they come down; mLeft < 0: when it begins and in its middle */
    f32 mPart;                      /* 0x48  how much of the motion was over a frame ago */
} SnakeSteps;
CHECK_SIZEOF(SnakeSteps, 0x4C);

s32 lbl_7F485118 = 5;               /* it stops after 300 / 5 * 10 frames without steps */

static void SnakeStepsUpdate(SnakeSteps* self) {
    s32 item = SnakeItemInUse();
    s32 feet = item == kItemDisguise ? 4 : 0;

    if (self->mIsNew) {
        if (self->mLeft < 0) {
            MotionLayer* layer = self->mMotion->mLayers;
            f32 part = layer->mTime / layer->mLength;

            if (self->mPart > part) {
                self->mFeet = feet | 2;
            } else if (part >= 0.55f && self->mPart < 0.55f) {
                self->mFeet = feet | 1;
            }
            self->mPart = part;
        } else if (self->mLeft < self->mRight) {
            if (MotionPassed(self->mMotion->mLayers, self->mLeft * 5)) {
                self->mFeet = feet | 2;
            } else if (MotionPassed(self->mMotion->mLayers, self->mRight * 5)) {
                self->mFeet = feet | 1;
            }
        } else {
            if (MotionPassed(self->mMotion->mLayers, self->mRight * 5)) {
                self->mFeet = feet | 1;
            } else if (MotionPassed(self->mMotion->mLayers, self->mLeft * 5)) {
                self->mFeet = feet | 2;
            }
        }
        self->mIsNew = 0;
    } else {
        if (++self->mTime >= 300 / lbl_7F485118 * 10) {
            self->mPart = 0.0f;
            ActorAddFlags(self, kActorPaused);
        }
    }
    if (self->mItem != item && (self->mItem == kItemDisguise || item == kItemDisguise)) {
        self->mFeet |= 8;
    }
    self->mItem = item;
}

SnakeSteps* fn_7F28FC30(SnakeActor* snake, s32 r4) {
    SnakeSteps* self = ActorNew(5, 0x2000, sizeof(SnakeSteps), 0);

    if (self == NULL) {
        return NULL;
    }
    ActorSetFuncs(self, (ActorFunc)SnakeStepsUpdate, NULL);
    self->mActor.mFlags |= 0x80;
    self->mActor.mSibling = NULL;
    self->mActor.mOwner = NULL;
    self->mActor.mChild = NULL;
    self->mActor.mMessage = ActorDefaultMessage;
    self->mMotion = snake->mBody.mMotion;
    self->mPrints = fn_7F1F5448(&snake->mBody, &snake->mControl, &self->mFeet, r4);
    if (self->mPrints == NULL) {
        return self;
    }
    ActorLink(self, self->mPrints);
    ActorAddFlags(self, kActorPaused);
    self->mItem = SnakeItemInUse();
    return self;
}

void fn_7F28FD0C(SnakeSteps* self, s32 isNew, s32 left, s32 right) {
    if (self != NULL) {
        self->mTime = 0;
        self->mIsNew = 1;
        self->mLeft = left;
        self->mRight = right;
        if (isNew) {
            self->mPart = 0.0f;
        }
        ActorClearFlags(self, kActorPaused);
    }
}

void fn_7F28FD64(SnakeSteps* self) {
    if (self != NULL) {
        ActorClearFlags(self, kActorPaused);
    }
}

void fn_7F28FD90(SnakeSteps* self, s32 feet) {
    if (self != NULL) {
        s32 flags = SnakeItemInUse() == kItemDisguise ? 4 : 0;

        self->mFeet = 0;
        if (feet & 1) {
            self->mFeet |= flags | 2;
        }
        if (feet & 2) {
            self->mFeet |= flags | 1;
        }
    }
}
