#include "Engine/Actor.h"
#include "Game/FireWall.h"
#include "Game/PuffCloud.h"
#include "Game/SceneColor.h"

/* The smoke of a wall of fire (Game/FireWall.c): a cloud of one puff every other frame. */

typedef struct SmokeSpout {
    Actor mActor;                   /* 0x00 */
    Matrix mAt;                     /* 0x30 */
    s32 mTime;                      /* 0x70 */
    s32 mIsOn;                      /* 0x74 */
    f32 mSpeed;                     /* 0x78 */
    f32 mFrames;                    /* 0x7C */
    u32 mColor;                     /* 0x80  r is the lowest byte */
    f32 mSize;                      /* 0x84 */
    PuffCloudKind mCloud;           /* 0x88 */
    s32 mHolds;                     /* 0xE0 */
} SmokeSpout;
CHECK_SIZEOF(SmokeSpout, 0xE8);

static void SmokeSpoutUpdate(SmokeSpout* self) {
    s32 words[4];                   /* never set */

    if (self->mIsOn != 0) {
        self->mTime++;
        if (self->mTime > 1) {
            void* cloud;

            self->mTime = 0;
            cloud = NewPuffCloud(&self->mAt, &self->mCloud);
            ActorLink(self, cloud);
        }
        if (self->mHolds != 0) {
            ActorSendToChildren(self, 1, (s32)words);
        } else {
            ActorSendToChildren(self, 2, (s32)words);
        }
    } else {
        self->mTime = 0;
    }
}

static void SmokeSpoutEnd(SmokeSpout* self) {
    self->mTime = 0;
}

static void SmokeSpoutSetCloud(SmokeSpout* self) {
    if (self != NULL) {
        f32 speed = self->mSpeed;
        f32 least = 15.0f * speed;

        self->mCloud.mFlags = 1;
        self->mCloud.mCount = 1;
        self->mCloud.mBlend = 0x44;
        self->mCloud.mColor = self->mColor;
        self->mCloud.mColor2 = self->mColor;
        self->mCloud.mTexture = 0xF7C767;
        self->mCloud.mSizeFirst = 250.0f * self->mSize;
        self->mCloud.mSizeLast = 600.0f * self->mSize;
        self->mCloud.mSpread = 20;
        self->mCloud.mSpeedLeast = least;
        self->mCloud.mSpeedMost = 35.0f * speed + least;
        self->mCloud.mFrames = 45.0f * self->mFrames;
        self->mCloud.mGravity = 0.0f;
        self->mCloud.mFadeIn = 0.001f;
        self->mCloud.mFadeOut = 0.3f;
        self->mCloud.mGrowIn = 1.0f;
        self->mCloud.mGrowOut = 1.0f;
        self->mCloud.mDrag = 0.98f;
        self->mCloud.mWind = 0.1f;
    }
}

static void SmokeSpoutInit(SmokeSpout* self, Matrix* at) {
    self->mAt = *at;
    self->mTime = 0;
    self->mIsOn = 0;
    self->mSpeed = 1.0f;
    self->mFrames = 1.0f;
    SCENE_COLOR_SET(self->mColor, 0x40, 0x40, 0x40, 0x40);
    self->mSize = 1.0f;
    self->mHolds = 0;
    SmokeSpoutSetCloud(self);
}

static s32 SmokeSpoutMessage(SmokeSpout* self, s32 message, s32* words) {
    switch (message) {
    case kSpoutMatrix:
        self->mAt = *(Matrix*)words;
        break;
    case kSpoutOn:
        self->mIsOn = 1;
        break;
    case kSpoutOff:
        self->mIsOn = 0;
        break;
    case kSpoutColor:
        SCENE_COLOR_READ(self->mColor, words)
        SmokeSpoutSetCloud(self);
        break;
    case kSpoutSize:
        if (words[1] < 0) {
            words[1] = 0;
        }
        self->mSize = (f32)words[1] / 100.0f;
        SmokeSpoutSetCloud(self);
        break;
    case kSpoutSpeed:
        self->mSpeed = (f32)words[1] / 100.0f;
        SmokeSpoutSetCloud(self);
        break;
    case kSpoutFrames:
        self->mFrames = (f32)words[1] / 100.0f;
        SmokeSpoutSetCloud(self);
        break;
    case kSpoutGoal: {
        s32 goal[5];

        goal[0] = 0;
        goal[1] = words[1];
        goal[2] = words[2];
        goal[3] = words[3];
        goal[4] = 100;
        ActorSendToChildren(self, 0, (s32)goal);
        break;
    }
    case kSpoutHold:
        self->mHolds = 1;
        break;
    case kSpoutLetGo:
        self->mHolds = 0;
        break;
    default:
        return ActorDefaultMessage(self, message, (s32)words);
    }
    return 0;
}

void* NewSmokeSpout(Matrix* at) {
    SmokeSpout* self;

    if (at == NULL) {
        return NULL;
    }
    self = ActorNew(8, kActorNoLowMemory, sizeof(SmokeSpout), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SmokeSpoutUpdate, (ActorFunc)SmokeSpoutEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        SmokeSpoutInit(self, at);
        ActorSetMessage(self, (ActorMessageFunc)SmokeSpoutMessage);
    }
    return self;
}
