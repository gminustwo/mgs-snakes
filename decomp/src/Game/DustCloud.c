#include "Game/DustCloud.h"
#include "Game/PuffCloud.h"

/* A burst of dust: three clouds of puffs that begin together. */

typedef struct DustCloud {
    Actor mActor;                   /* 0x000 */
    Vec4 mPlace;                    /* 0x030  that of mMatrix; its w isn't set */
    Matrix mMatrix;                 /* 0x040  the clouds keep its address */
    s32 mKind;                      /* 0x080  0: the one there is */
    f32 mTime;                      /* 0x084  frames; nothing happens at 0 */
    s32 mHasBegun;                  /* 0x088 */
    s32 mColor;                     /* 0x08C  of the first cloud */
    s32 mColor2;                    /* 0x090  of the others */
    f32 mSize;                      /* 0x094  factors: of the first cloud */
    f32 mSize2;                     /* 0x098  of the others */
    f32 mSpeed;                     /* 0x09C */
    f32 mSpeed2;                    /* 0x0A0 */
    f32 xa4_;                       /* 0x0A4  PuffCloudKind.mWind of all */
    f32 xa8_;                       /* 0x0A8  mGravity of the first */
    s32 mCount;                     /* 0x0AC */
    s32 mCount2;                    /* 0x0B0 */
    PuffCloudKind mFirst;           /* 0x0B8 */
    PuffCloudKind mLow;             /* 0x110 */
    PuffCloudKind mFar;             /* 0x168 */
} DustCloud;
CHECK_OFFSETOF(DustCloud, mFirst, 0xB8);
CHECK_SIZEOF(DustCloud, 0x1C0);

#define kSmokeTexture 0xF7C767      /* "smoke_msk" */

static void DustCloudStep(DustCloud* self) {
    if (self->mHasBegun == 0) {
        self->mHasBegun++;
        if (self->mFirst.mCount > 0) {
            NewPuffCloud(&self->mMatrix, &self->mFirst);
        }
        NewPuffCloud(&self->mMatrix, &self->mLow);
        if (self->mFar.mCount > 0) {
            NewPuffCloud(&self->mMatrix, &self->mFar);
        }
    } else if (self->mTime > 0.0f) {
        self->mTime -= 1.0f;
    }
}

static void DustCloudUpdate(DustCloud* self) {
    if (self->mKind == 0) {
        DustCloudStep(self);
    }
}

static void DustCloudEnd(DustCloud* self) {
    self->mTime = 0.0f;
}

static void DustCloudSetKinds(DustCloud* self) {
    if (self != NULL) {
        self->mFirst.mFlags = 5;
        self->mFirst.mCount = self->mCount;
        self->mFirst.mBlend = 0x44;
        self->mFirst.mColor = self->mColor;
        self->mFirst.mColor2 = self->mColor;
        self->mFirst.mTexture = 0x434BDA;
        self->mFirst.mSizeFirst = 10.0f * self->mSize;
        self->mFirst.mSizeLast = 300.0f * self->mSize;
        self->mFirst.mSpread = 30;
        self->mFirst.mSpeedLeast = 50.0f * self->mSpeed;
        self->mFirst.mSpeedMost = 100.0f * self->mSpeed;
        self->mFirst.mFrames = 120.0f * self->mSpeed;
        self->mFirst.mGravity = self->xa8_;
        self->mFirst.mFadeIn = 0.01f;
        self->mFirst.mFadeOut = 0.3f;
        self->mFirst.mGrowIn = 0.1f;
        self->mFirst.mGrowOut = 1.0f;
        self->mFirst.mDrag = 0.98f;
        self->mFirst.mWind = self->xa4_;

        self->mLow.mFlags = 5;
        self->mLow.mCount = 2;
        self->mLow.mBlend = 0x44;
        self->mLow.mColor = self->mColor2;
        self->mLow.mColor2 = self->mColor2;
        self->mLow.mTexture = kSmokeTexture;
        self->mLow.mSizeFirst = 10.0f * self->mSize2;
        self->mLow.mSizeLast = 700.0f * self->mSize2;
        self->mLow.mSpread = 25;
        self->mLow.mSpeedLeast = 10.0f * self->mSpeed2;
        self->mLow.mSpeedMost = 20.0f * self->mSpeed2;
        self->mLow.mFrames = 60.0f * self->mSpeed2;
        self->mLow.mGravity = -0.2f;
        self->mLow.mFadeIn = 0.01f;
        self->mLow.mFadeOut = 0.3f;
        self->mLow.mGrowIn = 0.1f;
        self->mLow.mGrowOut = 1.0f;
        self->mLow.mDrag = 0.98f;
        self->mLow.mWind = self->xa4_;

        self->mFar.mFlags = 5;
        self->mFar.mCount = self->mCount2;
        self->mFar.mBlend = 0x44;
        self->mFar.mColor = self->mColor2;
        self->mFar.mColor2 = self->mColor2;
        self->mFar.mTexture = kSmokeTexture;
        self->mFar.mSizeFirst = 70.0f * self->mSize2;
        self->mFar.mSizeLast = 500.0f * self->mSize2;
        self->mFar.mSpread = 25;
        self->mFar.mSpeedLeast = 70.0f * self->mSpeed2;
        self->mFar.mSpeedMost = 200.0f * self->mSpeed2;
        self->mFar.mFrames = 45.0f * self->mSpeed2;
        self->mFar.mGravity = -0.2f;
        self->mFar.mFadeIn = 0.01f;
        self->mFar.mFadeOut = 0.3f;
        self->mFar.mGrowIn = 0.1f;
        self->mFar.mGrowOut = 1.0f;
        self->mFar.mDrag = 0.9f;
        self->mFar.mWind = self->xa4_;
    }
}

static s32 DustCloudInit(DustCloud* self, const Matrix* at, s32 color, s32 color2, s32 kind, f32 time, f32 size, f32 size2,
                         f32 speed, f32 speed2, s32 count, s32 count2, f32 xa4, f32 xa8) {
    self->mMatrix = *at;
    self->mPlace.x = at->mRow[3].x;
    self->mPlace.y = at->mRow[3].y;
    self->mPlace.z = at->mRow[3].z;
    self->mColor = color;
    self->mColor2 = color2;
    self->mTime = time;
    self->mHasBegun = 0;
    self->mKind = kind;
    self->mSize = size;
    self->mSize2 = size2;
    self->mSpeed = speed;
    self->mSpeed2 = speed2;
    self->mCount = count;
    self->mCount2 = count2;
    self->xa4_ = xa4;
    self->xa8_ = xa8;
    if (self->mKind == 0) {
        DustCloudSetKinds(self);
    }
    return 0;
}

static s32 DustCloudMessage(void* self, s32 message, s32 value) {
    return ActorDefaultMessage(self, message, value);
}

void* NewDustCloud(const Matrix* at, s32 color, s32 color2, s32 kind, f32 time, f32 size, f32 size2, f32 speed, f32 speed2,
                   s32 count, s32 count2, f32 xa4, f32 xa8) {
    DustCloud* self = ActorNew(6, kActorNoLowMemory, sizeof(DustCloud), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)DustCloudUpdate, (ActorFunc)DustCloudEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (DustCloudInit(self, at, color, color2, kind, time, size, size2, speed, speed2, count, count2, xa4, xa8) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, DustCloudMessage);
    }
    return self;
}
