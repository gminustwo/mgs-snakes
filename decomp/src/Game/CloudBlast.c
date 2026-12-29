#include "Engine/Actor.h"
#include "Game/CloudBlast.h"
#include "Game/PuffCloud.h"

/* An explosion made of clouds of puffs (Game/PuffCloud.h): some for the first frames, then a last kind. */

typedef struct CloudBlast {
    Actor mActor;                   /* 0x000 */
    Vec4 mPlace;                    /* 0x030  its w is never set */
    Matrix mAt;                     /* 0x040 */
    s32 mKind;                      /* 0x080 */
    f32 mTime;                      /* 0x084 */
    u32 mColors[3];                 /* 0x088 */
    PuffCloudKind mClouds[7];       /* 0x098 */
} CloudBlast;
CHECK_SIZEOF(CloudBlast, 0x300);

static void CloudBlastUpdate0(CloudBlast* self) {
    self->mTime += 1.0f;
    if (self->mTime < 10.0f) {
        NewPuffCloud(&self->mAt, &self->mClouds[0]);
        NewPuffCloud(&self->mAt, &self->mClouds[1]);
        NewPuffCloud(&self->mAt, &self->mClouds[2]);
    } else {
        NewPuffCloud(&self->mAt, &self->mClouds[3]);
        if (self->mTime > 30.0f) {
            ActorEnd(self);
        }
    }
}

static void CloudBlastUpdate1(CloudBlast* self) {
    self->mTime += 1.0f;
    if (self->mTime < 2.0f) {
        NewPuffCloud(&self->mAt, &self->mClouds[0]);
        NewPuffCloud(&self->mAt, &self->mClouds[1]);
        NewPuffCloud(&self->mAt, &self->mClouds[2]);
        NewPuffCloud(&self->mAt, &self->mClouds[3]);
        NewPuffCloud(&self->mAt, &self->mClouds[4]);
        NewPuffCloud(&self->mAt, &self->mClouds[5]);
    } else {
        NewPuffCloud(&self->mAt, &self->mClouds[6]);
        if (self->mTime > 10.0f) {
            ActorEnd(self);
        }
    }
}

static void CloudBlastUpdate2(CloudBlast* self) {
    self->mTime += 1.0f;
    if (self->mTime <= 10.0f) {
        NewPuffCloud(&self->mAt, &self->mClouds[0]);
        NewPuffCloud(&self->mAt, &self->mClouds[1]);
        NewPuffCloud(&self->mAt, &self->mClouds[2]);
    } else if (self->mTime <= 30.0f) {
        NewPuffCloud(&self->mAt, &self->mClouds[3]);
    } else {
        ActorEnd(self);
    }
}

static void CloudBlastUpdate3(CloudBlast* self) {
    self->mTime += 1.0f;
    if (self->mTime <= 10.0f) {
        NewPuffCloud(&self->mAt, &self->mClouds[0]);
        NewPuffCloud(&self->mAt, &self->mClouds[1]);
        NewPuffCloud(&self->mAt, &self->mClouds[2]);
    } else if (self->mTime <= 20.0f) {
        NewPuffCloud(&self->mAt, &self->mClouds[3]);
    } else {
        ActorEnd(self);
    }
}

static void CloudBlastSet0(CloudBlast* self) {
    if (self != NULL) {
        self->mClouds[0].mFlags = 5;
        self->mClouds[0].mCount = 2;
        self->mClouds[0].mBlend = 0x48;
        self->mClouds[0].mColor = self->mColors[0];
        self->mClouds[0].mColor2 = self->mColors[0];
        self->mClouds[0].mTexture = 0xCA773D;
        self->mClouds[0].mSizeFirst = 500.0f;
        self->mClouds[0].mSizeLast = 1000.0f;
        self->mClouds[0].mSpread = 90;
        self->mClouds[0].mSpeedLeast = 50.0f;
        self->mClouds[0].mSpeedMost = 100.0f;
        self->mClouds[0].mFrames = 20.0f;
        self->mClouds[0].mGravity = 0.0f;
        self->mClouds[0].mFadeIn = 0.001f;
        self->mClouds[0].mFadeOut = 0.3f;
        self->mClouds[0].mGrowIn = 0.2f;
        self->mClouds[0].mGrowOut = 1.0f;
        self->mClouds[0].mDrag = 0.98f;
        self->mClouds[0].mWind = 0.1f;
        self->mClouds[1].mFlags = 5;
        self->mClouds[1].mCount = 4;
        self->mClouds[1].mBlend = 0x48;
        self->mClouds[1].mColor = self->mColors[1];
        self->mClouds[1].mColor2 = self->mColors[1];
        self->mClouds[1].mTexture = 0x507FDA;
        self->mClouds[1].mSizeFirst = 1000.0f;
        self->mClouds[1].mSizeLast = 2000.0f;
        self->mClouds[1].mSpread = 90;
        self->mClouds[1].mSpeedLeast = 30.0f;
        self->mClouds[1].mSpeedMost = 70.0f;
        self->mClouds[1].mFrames = 40.0f;
        self->mClouds[1].mGravity = 0.4f;
        self->mClouds[1].mFadeIn = 0.001f;
        self->mClouds[1].mFadeOut = 0.3f;
        self->mClouds[1].mGrowIn = 1.0f;
        self->mClouds[1].mGrowOut = 1.0f;
        self->mClouds[1].mDrag = 0.98f;
        self->mClouds[1].mWind = 0.1f;
        self->mClouds[2].mFlags = 5;
        self->mClouds[2].mCount = 16;
        self->mClouds[2].mBlend = 0x44;
        self->mClouds[2].mColor = self->mColors[2];
        self->mClouds[2].mColor2 = self->mColors[2];
        self->mClouds[2].mTexture = 0xF7C767;
        self->mClouds[2].mSizeFirst = 100.0f;
        self->mClouds[2].mSizeLast = 2000.0f;
        self->mClouds[2].mSpread = 90;
        self->mClouds[2].mSpeedLeast = 10.0f;
        self->mClouds[2].mSpeedMost = 300.0f;
        self->mClouds[2].mFrames = 15.0f;
        self->mClouds[2].mGravity = 0.0f;
        self->mClouds[2].mFadeIn = 0.01f;
        self->mClouds[2].mFadeOut = 0.3f;
        self->mClouds[2].mGrowIn = 0.5f;
        self->mClouds[2].mGrowOut = 1.0f;
        self->mClouds[2].mDrag = 0.98f;
        self->mClouds[2].mWind = 0.1f;
        self->mClouds[3].mFlags = 5;
        self->mClouds[3].mCount = 4;
        self->mClouds[3].mBlend = 0x44;
        self->mClouds[3].mColor = self->mColors[2];
        self->mClouds[3].mColor2 = self->mColors[2];
        self->mClouds[3].mTexture = 0xF7C767;
        self->mClouds[3].mSizeFirst = 100.0f;
        self->mClouds[3].mSizeLast = 2000.0f;
        self->mClouds[3].mSpread = 90;
        self->mClouds[3].mSpeedLeast = 100.0f;
        self->mClouds[3].mSpeedMost = 200.0f;
        self->mClouds[3].mFrames = 60.0f;
        self->mClouds[3].mGravity = 0.0f;
        self->mClouds[3].mFadeIn = 0.01f;
        self->mClouds[3].mFadeOut = 0.3f;
        self->mClouds[3].mGrowIn = 0.5f;
        self->mClouds[3].mGrowOut = 0.6f;
        self->mClouds[3].mDrag = 0.98f;
        self->mClouds[3].mWind = 0.1f;
    }
}

static void CloudBlastSet1(CloudBlast* self, f32 size, f32 speed) {
    if (self != NULL) {
        self->mClouds[0].mFlags = 5;
        self->mClouds[0].mCount = 8;
        self->mClouds[0].mBlend = 0x48;
        self->mClouds[0].mColor = self->mColors[0];
        self->mClouds[0].mColor2 = self->mColors[0];
        self->mClouds[0].mTexture = 0xCA773D;
        self->mClouds[0].mSizeFirst = 100.0f * size;
        self->mClouds[0].mSizeLast = 1000.0f * size;
        self->mClouds[0].mSpread = 90;
        self->mClouds[0].mSpeedLeast = 200.0f * speed;
        self->mClouds[0].mSpeedMost = 300.0f * speed;
        self->mClouds[0].mFrames = 5.0f;
        self->mClouds[0].mGravity = 0.0f;
        self->mClouds[0].mFadeIn = 0.0f;
        self->mClouds[0].mFadeOut = 0.0f;
        self->mClouds[0].mGrowIn = 0.2f;
        self->mClouds[0].mGrowOut = 0.8f;
        self->mClouds[0].mDrag = 0.98f;
        self->mClouds[0].mWind = 0.1f;
        self->mClouds[1].mFlags = 5;
        self->mClouds[1].mCount = 2;
        self->mClouds[1].mBlend = 0x48;
        self->mClouds[1].mColor = self->mColors[0];
        self->mClouds[1].mColor2 = self->mColors[0];
        self->mClouds[1].mTexture = 0xCA773D;
        self->mClouds[1].mSizeFirst = 100.0f * size;
        self->mClouds[1].mSizeLast = 1000.0f * size;
        self->mClouds[1].mSpread = 90;
        self->mClouds[1].mSpeedLeast = 50.0f * speed;
        self->mClouds[1].mSpeedMost = 100.0f * speed;
        self->mClouds[1].mFrames = 5.0f;
        self->mClouds[1].mGravity = 0.0f;
        self->mClouds[1].mFadeIn = 0.0f;
        self->mClouds[1].mFadeOut = 0.0f;
        self->mClouds[1].mGrowIn = 0.2f;
        self->mClouds[1].mGrowOut = 0.8f;
        self->mClouds[1].mDrag = 0.98f;
        self->mClouds[1].mWind = 0.1f;
        self->mClouds[2].mFlags = 5;
        self->mClouds[2].mCount = 2;
        self->mClouds[2].mBlend = 0x44;
        self->mClouds[2].mColor = self->mColors[2];
        self->mClouds[2].mColor2 = self->mColors[2];
        self->mClouds[2].mTexture = 0xF7C767;
        self->mClouds[2].mSizeFirst = 100.0f * size;
        self->mClouds[2].mSizeLast = 1000.0f * size;
        self->mClouds[2].mSpread = 90;
        self->mClouds[2].mSpeedLeast = 200.0f * speed;
        self->mClouds[2].mSpeedMost = 300.0f * speed;
        self->mClouds[2].mFrames = 5.0f;
        self->mClouds[2].mGravity = 0.0f;
        self->mClouds[2].mFadeIn = 0.0f;
        self->mClouds[2].mFadeOut = 0.3f;
        self->mClouds[2].mGrowIn = 0.2f;
        self->mClouds[2].mGrowOut = 1.0f;
        self->mClouds[2].mDrag = 0.98f;
        self->mClouds[2].mWind = 0.1f;
        self->mClouds[3].mFlags = 5;
        self->mClouds[3].mCount = 2;
        self->mClouds[3].mBlend = 0x44;
        self->mClouds[3].mColor = self->mColors[2];
        self->mClouds[3].mColor2 = self->mColors[2];
        self->mClouds[3].mTexture = 0xF7C767;
        self->mClouds[3].mSizeFirst = 100.0f * size;
        self->mClouds[3].mSizeLast = 1000.0f * size;
        self->mClouds[3].mSpread = 90;
        self->mClouds[3].mSpeedLeast = 10.0f * speed;
        self->mClouds[3].mSpeedMost = 15.0f * speed;
        self->mClouds[3].mFrames = 30.0f;
        self->mClouds[3].mGravity = 0.0f;
        self->mClouds[3].mFadeIn = 0.0f;
        self->mClouds[3].mFadeOut = 0.3f;
        self->mClouds[3].mGrowIn = 0.01f;
        self->mClouds[3].mGrowOut = 1.0f;
        self->mClouds[3].mDrag = 0.98f;
        self->mClouds[3].mWind = 0.1f;
        self->mClouds[4].mFlags = 5;
        self->mClouds[4].mCount = 2;
        self->mClouds[4].mBlend = 0x44;
        self->mClouds[4].mColor = self->mColors[2];
        self->mClouds[4].mColor2 = self->mColors[2];
        self->mClouds[4].mTexture = 0xF7C767;
        self->mClouds[4].mSizeFirst = 100.0f * size;
        self->mClouds[4].mSizeLast = 500.0f * size;
        self->mClouds[4].mSpread = 90;
        self->mClouds[4].mSpeedLeast = 10.0f * speed;
        self->mClouds[4].mSpeedMost = 15.0f * speed;
        self->mClouds[4].mFrames = 120.0f;
        self->mClouds[4].mGravity = 0.0f;
        self->mClouds[4].mFadeIn = 0.0f;
        self->mClouds[4].mFadeOut = 0.3f;
        self->mClouds[4].mGrowIn = 0.01f;
        self->mClouds[4].mGrowOut = 1.0f;
        self->mClouds[4].mDrag = 0.98f;
        self->mClouds[4].mWind = 0.1f;
        self->mClouds[5].mFlags = 5;
        self->mClouds[5].mCount = 64;
        self->mClouds[5].mBlend = 0x44;
        self->mClouds[5].mColor = self->mColors[2];
        self->mClouds[5].mColor2 = self->mColors[2];
        self->mClouds[5].mTexture = 0xF7C767;
        self->mClouds[5].mSizeFirst = 100.0f * size;
        self->mClouds[5].mSizeLast = 1000.0f * size;
        self->mClouds[5].mSpread = 90;
        self->mClouds[5].mSpeedLeast = 70.0f * speed;
        self->mClouds[5].mSpeedMost = 100.0f * speed;
        self->mClouds[5].mFrames = 20.0f;
        self->mClouds[5].mGravity = 0.0f;
        self->mClouds[5].mFadeIn = 0.0f;
        self->mClouds[5].mFadeOut = 0.3f;
        self->mClouds[5].mGrowIn = 0.01f;
        self->mClouds[5].mGrowOut = 1.0f;
        self->mClouds[5].mDrag = 0.98f;
        self->mClouds[5].mWind = 0.1f;
        self->mClouds[6].mFlags = 5;
        self->mClouds[6].mCount = 1;
        self->mClouds[6].mBlend = 0x44;
        self->mClouds[6].mColor = self->mColors[2];
        self->mClouds[6].mColor2 = self->mColors[2];
        self->mClouds[6].mTexture = 0xF7C767;
        self->mClouds[6].mSizeFirst = 100.0f * size;
        self->mClouds[6].mSizeLast = 1000.0f * size;
        self->mClouds[6].mSpread = 90;
        self->mClouds[6].mSpeedLeast = 3.0f * speed;
        self->mClouds[6].mSpeedMost = 7.0f * speed;
        self->mClouds[6].mFrames = 60.0f;
        self->mClouds[6].mGravity = 0.0f;
        self->mClouds[6].mFadeIn = 0.0f;
        self->mClouds[6].mFadeOut = 0.3f;
        self->mClouds[6].mGrowIn = 0.01f;
        self->mClouds[6].mGrowOut = 1.0f;
        self->mClouds[6].mDrag = 0.98f;
        self->mClouds[6].mWind = 0.1f;
    }
}

static void CloudBlastSet2(CloudBlast* self) {
    if (self != NULL) {
        self->mClouds[0].mFlags = 5;
        self->mClouds[0].mCount = 2;
        self->mClouds[0].mBlend = 0x48;
        self->mClouds[0].mColor = self->mColors[0];
        self->mClouds[0].mTexture = 0xCA773D;
        self->mClouds[0].mSizeFirst = 500.0f;
        self->mClouds[0].mSizeLast = 6000.0f;
        self->mClouds[0].mSpread = 90;
        self->mClouds[0].mSpeedLeast = 50.0f;
        self->mClouds[0].mSpeedMost = 100.0f;
        self->mClouds[0].mFrames = 20.0f;
        self->mClouds[0].mGravity = 0.0f;
        self->mClouds[0].mFadeIn = 0.001f;
        self->mClouds[0].mFadeOut = 0.3f;
        self->mClouds[0].mGrowIn = 0.2f;
        self->mClouds[0].mGrowOut = 1.0f;
        self->mClouds[0].mDrag = 0.98f;
        self->mClouds[0].mWind = 0.1f;
        self->mClouds[1].mFlags = 5;
        self->mClouds[1].mCount = 4;
        self->mClouds[1].mBlend = 0x48;
        self->mClouds[1].mColor = self->mColors[1];
        self->mClouds[1].mTexture = 0x507FDA;
        self->mClouds[1].mSizeFirst = 6000.0f;
        self->mClouds[1].mSizeLast = 9000.0f;
        self->mClouds[1].mSpread = 90;
        self->mClouds[1].mSpeedLeast = 30.0f;
        self->mClouds[1].mSpeedMost = 70.0f;
        self->mClouds[1].mFrames = 40.0f;
        self->mClouds[1].mGravity = 0.4f;
        self->mClouds[1].mFadeIn = 0.001f;
        self->mClouds[1].mFadeOut = 0.3f;
        self->mClouds[1].mGrowIn = 1.0f;
        self->mClouds[1].mGrowOut = 1.0f;
        self->mClouds[1].mDrag = 0.98f;
        self->mClouds[1].mWind = 0.1f;
        self->mClouds[2].mFlags = 5;
        self->mClouds[2].mCount = 16;
        self->mClouds[2].mBlend = 0x44;
        self->mClouds[2].mColor = self->mColors[2];
        self->mClouds[2].mTexture = 0xF7C767;
        self->mClouds[2].mSizeFirst = 100.0f;
        self->mClouds[2].mSizeLast = 7000.0f;
        self->mClouds[2].mSpread = 90;
        self->mClouds[2].mSpeedLeast = 10.0f;
        self->mClouds[2].mSpeedMost = 300.0f;
        self->mClouds[2].mFrames = 15.0f;
        self->mClouds[2].mGravity = 0.0f;
        self->mClouds[2].mFadeIn = 0.01f;
        self->mClouds[2].mFadeOut = 0.3f;
        self->mClouds[2].mGrowIn = 0.5f;
        self->mClouds[2].mGrowOut = 1.0f;
        self->mClouds[2].mDrag = 0.98f;
        self->mClouds[2].mWind = 0.1f;
        self->mClouds[3].mFlags = 5;
        self->mClouds[3].mCount = 4;
        self->mClouds[3].mBlend = 0x44;
        self->mClouds[3].mColor = self->mColors[2];
        self->mClouds[3].mTexture = 0xF7C767;
        self->mClouds[3].mSizeFirst = 100.0f;
        self->mClouds[3].mSizeLast = 7000.0f;
        self->mClouds[3].mSpread = 90;
        self->mClouds[3].mSpeedLeast = 100.0f;
        self->mClouds[3].mSpeedMost = 200.0f;
        self->mClouds[3].mFrames = 60.0f;
        self->mClouds[3].mGravity = 0.0f;
        self->mClouds[3].mFadeIn = 0.01f;
        self->mClouds[3].mFadeOut = 0.3f;
        self->mClouds[3].mGrowIn = 0.5f;
        self->mClouds[3].mGrowOut = 0.6f;
        self->mClouds[3].mDrag = 0.98f;
        self->mClouds[3].mWind = 0.1f;
    }
}

static void CloudBlastSet3(CloudBlast* self) {
    if (self != NULL) {
        self->mClouds[0].mFlags = 5;
        self->mClouds[0].mCount = 2;
        self->mClouds[0].mBlend = 0x48;
        self->mClouds[0].mColor = self->mColors[0];
        self->mClouds[0].mTexture = 0xCA773D;
        self->mClouds[0].mSizeFirst = 500.0f;
        self->mClouds[0].mSizeLast = 2000.0f;
        self->mClouds[0].mSpread = 90;
        self->mClouds[0].mSpeedLeast = 50.0f;
        self->mClouds[0].mSpeedMost = 100.0f;
        self->mClouds[0].mFrames = 20.0f;
        self->mClouds[0].mGravity = 0.0f;
        self->mClouds[0].mFadeIn = 0.001f;
        self->mClouds[0].mFadeOut = 0.3f;
        self->mClouds[0].mGrowIn = 0.2f;
        self->mClouds[0].mGrowOut = 1.0f;
        self->mClouds[0].mDrag = 0.98f;
        self->mClouds[0].mWind = 0.1f;
        self->mClouds[1].mFlags = 5;
        self->mClouds[1].mCount = 4;
        self->mClouds[1].mBlend = 0x48;
        self->mClouds[1].mColor = self->mColors[1];
        self->mClouds[1].mTexture = 0x507FDA;
        self->mClouds[1].mSizeFirst = 2000.0f;
        self->mClouds[1].mSizeLast = 3000.0f;
        self->mClouds[1].mSpread = 90;
        self->mClouds[1].mSpeedLeast = 30.0f;
        self->mClouds[1].mSpeedMost = 70.0f;
        self->mClouds[1].mFrames = 40.0f;
        self->mClouds[1].mGravity = 0.4f;
        self->mClouds[1].mFadeIn = 0.001f;
        self->mClouds[1].mFadeOut = 0.3f;
        self->mClouds[1].mGrowIn = 1.0f;
        self->mClouds[1].mGrowOut = 1.0f;
        self->mClouds[1].mDrag = 0.98f;
        self->mClouds[1].mWind = 0.1f;
        self->mClouds[2].mFlags = 5;
        self->mClouds[2].mCount = 16;
        self->mClouds[2].mBlend = 0x44;
        self->mClouds[2].mColor = self->mColors[2];
        self->mClouds[2].mTexture = 0xF7C767;
        self->mClouds[2].mSizeFirst = 100.0f;
        self->mClouds[2].mSizeLast = 3500.0f;
        self->mClouds[2].mSpread = 90;
        self->mClouds[2].mSpeedLeast = 10.0f;
        self->mClouds[2].mSpeedMost = 300.0f;
        self->mClouds[2].mFrames = 15.0f;
        self->mClouds[2].mGravity = 0.0f;
        self->mClouds[2].mFadeIn = 0.01f;
        self->mClouds[2].mFadeOut = 0.3f;
        self->mClouds[2].mGrowIn = 0.5f;
        self->mClouds[2].mGrowOut = 1.0f;
        self->mClouds[2].mDrag = 0.98f;
        self->mClouds[2].mWind = 0.1f;
        self->mClouds[3].mFlags = 5;
        self->mClouds[3].mCount = 4;
        self->mClouds[3].mBlend = 0x44;
        self->mClouds[3].mColor = self->mColors[2];
        self->mClouds[3].mTexture = 0xF7C767;
        self->mClouds[3].mSizeFirst = 100.0f;
        self->mClouds[3].mSizeLast = 3500.0f;
        self->mClouds[3].mSpread = 90;
        self->mClouds[3].mSpeedLeast = 100.0f;
        self->mClouds[3].mSpeedMost = 200.0f;
        self->mClouds[3].mFrames = 60.0f;
        self->mClouds[3].mGravity = 0.0f;
        self->mClouds[3].mFadeIn = 0.01f;
        self->mClouds[3].mFadeOut = 0.3f;
        self->mClouds[3].mGrowIn = 0.5f;
        self->mClouds[3].mGrowOut = 0.6f;
        self->mClouds[3].mDrag = 0.98f;
        self->mClouds[3].mWind = 0.1f;
    }
}

static void CloudBlastUpdate(CloudBlast* self) {
    switch (self->mKind) {
    case 0:
        CloudBlastUpdate0(self);
        break;
    case 1:
        CloudBlastUpdate1(self);
        break;
    case 2:
        CloudBlastUpdate2(self);
        break;
    case 3:
        CloudBlastUpdate3(self);
        break;
    }
}

static void CloudBlastEnd(CloudBlast* self) {
    self->mTime = 0.0f;
}

static s32 CloudBlastInit(CloudBlast* self, Matrix* at, u32 color, u32 color2, u32 color3, s32 kind) {
    self->mAt = *at;
    self->mPlace.x = at->mRow[3].x;
    self->mPlace.y = at->mRow[3].y;
    self->mPlace.z = at->mRow[3].z;
    self->mColors[0] = color;
    self->mColors[1] = color2;
    self->mColors[2] = color3;
    self->mTime = 0.0f;
    self->mKind = kind;
    switch (self->mKind) {
    case 0:
        CloudBlastSet0(self);
        break;
    case 1:
        CloudBlastSet1(self, 1.0f, 1.0f);
        break;
    case 2:
        CloudBlastSet2(self);
        break;
    case 3:
        CloudBlastSet3(self);
        break;
    }
    return 0;
}

void* NewCloudBlast(Matrix* at, u32 color, u32 color2, u32 color3, s32 kind) {
    CloudBlast* self = ActorNew(6, kActorNoLowMemory, sizeof(CloudBlast), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)CloudBlastUpdate, (ActorFunc)CloudBlastEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (CloudBlastInit(self, at, color, color2, color3, kind) < 0) {
            return NULL;
        }
    }
    return self;
}
