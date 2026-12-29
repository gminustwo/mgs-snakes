#include "Engine/Actor.h"
#include "Engine/Transform.h"
#include "Game/CloudImpact.h"
#include "Game/CurveTools.h"
#include "Game/FlatSquare.h"
#include "Game/PuffCloud.h"

/* Something hits a wall or the floor: up to four clouds of puffs fly off along the matrix' z (Game/PuffCloud.h), and a dark mark stays, a
   square turned at random. (That it is an impact is a guess.) */

/* 4096 is a full turn, but these make it 4095 */
#define DEGREES(x) (11.375f * (x))

typedef struct CloudImpact {
    Actor mActor;                   /* 0x000 */
    Vec4 mPlace;                    /* 0x030  its w is never set */
    Matrix mAt;                     /* 0x040 */
    s32 mKind;                      /* 0x080  only 0 does anything */
    f32 mTime;                      /* 0x084  counts down; nothing looks at it */
    s32 mIsStarted;                 /* 0x088 */
    u32 mFlashColor;                /* 0x08C  (the names of the four parts are guesses) */
    u32 mMarkColor;                 /* 0x090 */
    u32 mSmokeColor;                /* 0x094 */
    u32 mFireColor;                 /* 0x098 */
    f32 mFlashSize;                 /* 0x09C */
    f32 mMarkSize;                  /* 0x0A0 */
    f32 mSmokeSize;                 /* 0x0A4 */
    f32 mFireSize;                  /* 0x0A8 */
    s32 mFlashCount;                /* 0x0AC */
    s32 mSmokeCount;                /* 0x0B0 */
    s32 mFireCount;                 /* 0x0B4 */
    PuffCloudKind mClouds[4];       /* 0x0B8 */
    void* mMark;                    /* 0x218 */
    s32 mIsAsLong;                  /* 0x21C  1: the sizes don't change how long the clouds live */
} CloudImpact;
CHECK_SIZEOF(CloudImpact, 0x220);

static void CloudImpactUpdate0(CloudImpact* self) {
    if (self->mIsStarted == 0) {
        Matrix at;
        Angles turn;

        self->mIsStarted++;
        at = self->mAt;
        TransformSet(&at);
        turn.x = turn.y = turn.z = 0;
        turn.y += DEGREES(RandomBelow(360));
        turn.x += DEGREES(90.0f);
        TransformTurnYXZ(&turn);
        TransformGet2(&at);
        self->mMark = NewFlatSquare(&at, 0x42, 0xCE5AA1, 0.5f * self->mMarkSize, self->mMarkColor);
        ActorLink(self, self->mMark);
        if (self->mClouds[0].mCount > 0) {
            NewPuffCloud(&self->mAt, &self->mClouds[0]);
        }
        NewPuffCloud(&self->mAt, &self->mClouds[1]);
        if (self->mClouds[3].mCount > 0) {
            NewPuffCloud(&self->mAt, &self->mClouds[3]);
        }
        if (self->mClouds[2].mCount > 0) {
            NewPuffCloud(&self->mAt, &self->mClouds[2]);
        }
    } else if (self->mTime > 0.0f) {
        self->mTime -= 1.0f;
    }
}

static void CloudImpactUpdate(CloudImpact* self) {
    if (self->mKind == 0) {
        CloudImpactUpdate0(self);
    }
}

static void CloudImpactEnd(CloudImpact* self) {
    self->mTime = 0.0f;
}

static void CloudImpactSetClouds(CloudImpact* self) {
    if (self != NULL) {
        self->mClouds[0].mFlags = 5;
        self->mClouds[0].mCount = self->mFlashCount;
        self->mClouds[0].mBlend = 0x44;
        self->mClouds[0].mColor = self->mFlashColor;
        self->mClouds[0].mColor2 = self->mFlashColor;
        self->mClouds[0].mTexture = 0x434BDA;
        self->mClouds[0].mSizeFirst = 10.0f * self->mFlashSize;
        self->mClouds[0].mSizeLast = 300.0f * self->mFlashSize;
        self->mClouds[0].mSpread = 30;
        self->mClouds[0].mSpeedLeast = 50.0f * self->mFlashSize;
        self->mClouds[0].mSpeedMost = 100.0f * self->mFlashSize;
        if (self->mIsAsLong != 0) {
            self->mClouds[0].mFrames = 120.0f;
        } else {
            self->mClouds[0].mFrames = 120.0f * self->mFlashSize;
        }
        self->mClouds[0].mGravity = 0.7f;
        self->mClouds[0].mFadeIn = 0.01f;
        self->mClouds[0].mFadeOut = 0.3f;
        self->mClouds[0].mGrowIn = 0.1f;
        self->mClouds[0].mGrowOut = 1.0f;
        self->mClouds[0].mDrag = 0.98f;
        self->mClouds[0].mWind = 0.1f;
        self->mClouds[1].mFlags = 5;
        self->mClouds[1].mCount = 2;
        self->mClouds[1].mBlend = 0x44;
        self->mClouds[1].mColor = self->mSmokeColor;
        self->mClouds[1].mColor2 = self->mSmokeColor;
        self->mClouds[1].mTexture = 0xF7C767;
        self->mClouds[1].mSizeFirst = 10.0f * self->mSmokeSize;
        self->mClouds[1].mSizeLast = 700.0f * self->mSmokeSize;
        self->mClouds[1].mSpread = 25;
        self->mClouds[1].mSpeedLeast = 10.0f * self->mSmokeSize;
        self->mClouds[1].mSpeedMost = 20.0f * self->mSmokeSize;
        if (self->mIsAsLong != 0) {
            self->mClouds[1].mFrames = 60.0f;
        } else {
            self->mClouds[1].mFrames = 60.0f * self->mSmokeSize;
        }
        self->mClouds[1].mGravity = -0.2f;
        self->mClouds[1].mFadeIn = 0.01f;
        self->mClouds[1].mFadeOut = 0.3f;
        self->mClouds[1].mGrowIn = 0.1f;
        self->mClouds[1].mGrowOut = 1.0f;
        self->mClouds[1].mDrag = 0.98f;
        self->mClouds[1].mWind = 0.1f;
        self->mClouds[3].mFlags = 5;
        self->mClouds[3].mCount = self->mFireCount;
        self->mClouds[3].mBlend = 0x48;
        self->mClouds[3].mColor = self->mFireColor;
        self->mClouds[3].mColor2 = self->mFireColor;
        self->mClouds[3].mTexture = 0x507FDA;
        self->mClouds[3].mSizeFirst = 10.0f * self->mFireSize;
        self->mClouds[3].mSizeLast = 600.0f * self->mFireSize;
        self->mClouds[3].mSpread = 60;
        self->mClouds[3].mSpeedLeast = 70.0f * self->mFireSize;
        self->mClouds[3].mSpeedMost = 170.0f * self->mFireSize;
        if (self->mIsAsLong != 0) {
            self->mClouds[3].mFrames = 15.0f;
        } else {
            self->mClouds[3].mFrames = 15.0f * self->mFireSize;
        }
        self->mClouds[3].mGravity = 0.2f;
        self->mClouds[3].mFadeIn = 0.001f;
        self->mClouds[3].mFadeOut = 0.7f;
        self->mClouds[3].mGrowIn = 1.0f;
        self->mClouds[3].mGrowOut = 1.0f;
        self->mClouds[3].mDrag = 0.8f;
        self->mClouds[3].mWind = 0.1f;
        self->mClouds[2].mFlags = 5;
        self->mClouds[2].mCount = self->mSmokeCount;
        self->mClouds[2].mBlend = 0x44;
        self->mClouds[2].mColor = self->mSmokeColor;
        self->mClouds[2].mColor2 = self->mSmokeColor;
        self->mClouds[2].mTexture = 0xF7C767;
        self->mClouds[2].mSizeFirst = 70.0f * self->mSmokeSize;
        self->mClouds[2].mSizeLast = 500.0f * self->mSmokeSize;
        self->mClouds[2].mSpread = 25;
        self->mClouds[2].mSpeedLeast = 70.0f * self->mSmokeSize;
        self->mClouds[2].mSpeedMost = 200.0f * self->mSmokeSize;
        if (self->mIsAsLong != 0) {
            self->mClouds[2].mFrames = 45.0f;
        } else {
            self->mClouds[2].mFrames = 45.0f * self->mSmokeSize;
        }
        self->mClouds[2].mGravity = -0.2f;
        self->mClouds[2].mFadeIn = 0.01f;
        self->mClouds[2].mFadeOut = 0.3f;
        self->mClouds[2].mGrowIn = 0.1f;
        self->mClouds[2].mGrowOut = 1.0f;
        self->mClouds[2].mDrag = 0.9f;
        self->mClouds[2].mWind = 0.1f;
    }
}

static s32 CloudImpactInit(CloudImpact* self, Matrix* at, u32 flash, u32 mark, u32 smoke, u32 fire, f32 time, s32 kind, f32 flashSize,
    f32 markSize, f32 smokeSize, f32 fireSize, s32 flashCount, s32 smokeCount, s32 fireCount, s32 isAsLong) {
    self->mAt = *at;
    self->mPlace.x = at->mRow[3].x;
    self->mPlace.y = at->mRow[3].y;
    self->mPlace.z = at->mRow[3].z;
    self->mFlashColor = flash;
    self->mMarkColor = mark;
    self->mSmokeColor = smoke;
    self->mFireColor = fire;
    self->mTime = time;
    self->mIsStarted = 0;
    self->mKind = kind;
    self->mFlashSize = flashSize;
    self->mMarkSize = markSize;
    self->mSmokeSize = smokeSize;
    self->mFireSize = fireSize;
    self->mFlashCount = flashCount;
    self->mSmokeCount = smokeCount;
    self->mFireCount = fireCount;
    self->mMark = NULL;
    self->mIsAsLong = isAsLong;
    if (self->mKind == 0) {
        CloudImpactSetClouds(self);
    }
    return 0;
}

/* 0: the mark goes */
static s32 CloudImpactMessage(CloudImpact* self, s32 message, s32* words) {
    switch (message) {
    case 0:
        if (self->mMark != NULL) {
            ActorEnd(self->mMark);
            self->mMark = NULL;
        }
        break;
    default:
        return ActorDefaultMessage(self, message, (s32)words);
    }
    return 0;
}

void* NewCloudImpact(Matrix* at, u32 flash, u32 mark, u32 smoke, u32 fire, s32 kind, f32 time, f32 flashSize, f32 markSize, f32 smokeSize,
    f32 fireSize, s32 flashCount, s32 smokeCount, s32 fireCount, s32 isAsLong) {
    CloudImpact* self = ActorNew(6, kActorNoLowMemory, sizeof(CloudImpact), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)CloudImpactUpdate, (ActorFunc)CloudImpactEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (CloudImpactInit(self, at, flash, mark, smoke, fire, time, kind, flashSize, markSize, smokeSize, fireSize, flashCount, smokeCount,
                fireCount, isAsLong) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)CloudImpactMessage);
    }
    return self;
}
