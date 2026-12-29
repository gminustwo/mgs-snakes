#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Vector.h"
#include "Game/Camera.h"
#include "Game/Effects.h"
#include "Game/Status.h"

/* The picture shakes, less and less. */

typedef struct ViewShake {
    Actor mActor;                   /* 0x00 */
    f32 mNow;                       /* 0x30  how strong it is */
    f32 mSpecial;                   /* 0x34  how strong with the first two bits of gSnakeStatus, 0: no difference */
    f32 mStrength;                  /* 0x38 */
    f32 mFrames;                    /* 0x3C */
    s32 mTime;                      /* 0x40  frames that are left */
    s32 mView;                      /* 0x44 */
    Vec4 mShift;                    /* 0x48 */
} ViewShake;
CHECK_SIZEOF(ViewShake, 0x58);

#define kPi 3.1415937f

static void ViewShakeUpdate(ViewShake* self) {
    f32 angle, part;

    if (self->mSpecial != 0.0f) {
        if ((gSnakeStatus & 1) || (gSnakeStatus & 2)) {
            self->mNow = self->mSpecial;
        } else {
            self->mNow = self->mStrength;
        }
    }
    if (self->mTime == self->mFrames) {
        angle = 2.0f * kPi * Random01();
        self->mShift.x = self->mNow * sinf(angle);
        self->mShift.y = self->mNow * cosf(angle);
    } else if (self->mTime > 0) {
        angle = 2.0f * kPi * Random01();
        part = self->mTime / self->mFrames;
        self->mShift.x = part * (self->mNow * (sinf(angle) * Random01()));
        self->mShift.y = part * (self->mNow * (cosf(angle) * Random01()));
    } else {
        ActorEnd(self);
    }
    ViewSetShift(self->mView, &self->mShift.x);
    self->mTime--;
}

static void ViewShakeEnd(ViewShake* self) {
}

static s32 ViewShakeInit(ViewShake* self, s32 view, f32 strength, s32 frames) {
    self->mView = view;
    self->mNow = strength;
    self->mStrength = strength;
    self->mTime = frames;
    self->mFrames = frames;
    self->mShift = lbl_7F493220;
    return 0;
}

void* fn_7F1C7B2C(s32 channel, s32 strength, s32 frames, const Vec4* at) {
    ViewShake* self = ActorNew(6, kActorNoLowMemory, sizeof(ViewShake), 0);
    f32 distance;

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)ViewShakeUpdate, (ActorFunc)ViewShakeEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        distance = VecDistance(&gChannels[channel].mCamera.mRow[3], at);
        if (distance > 10000.0f) {
            distance = 10000.0f;
        } else if (distance < 1000.0f) {
            distance = 1000.0f;
        }
        if (ViewShakeInit(self, channel, strength * (1.0f - (distance - 1000.0f) / 9000.0f), frames) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

void* fn_7F1C7C74(s32 view, s32 strength, s32 special, s32 frames) {
    ViewShake* self = ActorNew(6, kActorNoLowMemory, sizeof(ViewShake), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)ViewShakeUpdate, (ActorFunc)ViewShakeEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (ViewShakeInit(self, view, strength, frames) < 0) {
            ActorEnd(self);
            return NULL;
        }
        self->mSpecial = special;
    }
    return self;
}
