#include "Engine/Actor.h"
#include "Engine/Light.h"
#include "Engine/System.h"
#include "Game/FadingLight.h"
#include "Game/PairMath.h"
#include "Runtime/Convert.h"

/* Game/FadingLight.h */

enum {                              /* mFlags */
    kFadingLightIsOff = 1,
    kFadingLightShown = 2
};

typedef struct FadingLight {
    Actor mActor;                   /* 0x00 */
    Vec4 mPlace;                    /* 0x30 */
    f32 mFromRadius, mFromReach;    /* 0x40  what it was, */
    s32 mFromColor;                 /* 0x48 */
    s32 mFlags;                     /* 0x4C */
    f32 mToRadius, mToReach;        /* 0x50  what it will be */
    s32 mToColor;                   /* 0x58 */
    f32 mRadius, mReach;            /* 0x5C  and what it is now */
    s32 mColor;                     /* 0x64  red is the lowest byte; 0x80 in the highest */
    f32 mTime;                      /* 0x68 */
    f32 mFrames;                    /* 0x6C  how long it takes, 0: nothing changes */
} FadingLight;
CHECK_SIZEOF(FadingLight, 0x70);

static void FadingLightUpdate(FadingLight* self) {
    f32 part, from, to;
    s32 i;

    if (0.0f < self->mFrames) {
        part = self->mTime / self->mFrames;
        self->mRadius = self->mFromRadius + part * (self->mToRadius - self->mFromRadius);
        self->mReach = self->mFromReach + part * (self->mToReach - self->mFromReach);
        self->mColor = 0x80000000;
        for (i = 0; i < 3; i++) {
            from = (u8)((u32)self->mFromColor >> (i * 8));
            to = (u8)((u32)self->mToColor >> (i * 8));
            self->mColor |= TO_U32(from + part * (to - from)) << (i * 8);
        }
        self->mTime += 5.0f * lbl_7F47E5D0;
        if (self->mFrames <= self->mTime) {
            self->mFrames = 0.0f;
        }
    }
    if (!(self->mFlags & kFadingLightIsOff)) {
        u32 color = self->mColor;

        LightAddPoint(&self->mPlace, self->mRadius, self->mReach,
                      (color & 0xFF) << 24 | (color & 0xFF00) << 8 | (color & 0xFF0000) >> 8 | color >> 24, 0x300);
        if (self->mFlags & kFadingLightShown) {
            PairShowBall(&self->mPlace, self->mRadius, self->mColor);
            PairShowBall(&self->mPlace, self->mReach, self->mColor);
        }
    }
}

static void FadingLightEnd(FadingLight* self) {
}

/* value: a list of numbers, the first isn't looked at; or a matrix (0x8000) */
static s32 FadingLightMessage(FadingLight* self, s32 message, s32 value) {
    s32* words = (s32*)value;

    switch (message) {
    case kFadingLightOn:
        self->mFlags &= ~kFadingLightIsOff;
        break;
    case kFadingLightOff:
        self->mFlags |= kFadingLightIsOff;
        break;
    case kFadingLightTo:
        self->mFrames = words[1];
        if (self->mFrames <= 0.0f) {
            self->mRadius = words[2];
            self->mReach = words[3];
            self->mColor = words[4] | words[5] << 8 | words[6] << 16 | 0x80000000;
        } else {
            self->mFromRadius = self->mRadius;
            self->mFromReach = self->mReach;
            self->mFromColor = self->mColor;
            self->mToRadius = words[2];
            self->mToReach = words[3];
            self->mToColor = words[4] | words[5] << 8 | words[6] << 16;
            self->mTime = 0.0f;
        }
        break;
    case kFadingLightShow:
        self->mFlags |= kFadingLightShown;
        break;
    case kFadingLightPlace:
        self->mPlace = ((Matrix*)value)->mRow[3];
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

static s32 FadingLightInit(FadingLight* self, const Vec4* at, s32 color, f32 radius, f32 reach) {
    self->mPlace = *at;
    self->mRadius = radius;
    self->mReach = reach;
    self->mColor = (color & 0xFFFFFF) | 0x80000000;
    self->mFlags = kFadingLightIsOff;
    self->mTime = 0.0f;
    self->mFrames = 0.0f;
    return 0;
}

void* NewFadingLight(const Vec4* at, s32 color, f32 radius, f32 reach) {
    FadingLight* self = ActorNew(6, kActorNoLowMemory, sizeof(FadingLight), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)FadingLightUpdate, (ActorFunc)FadingLightEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (FadingLightInit(self, at, color, radius, reach) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)FadingLightMessage);
    }
    return self;
}
