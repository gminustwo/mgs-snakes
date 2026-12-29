#include "Engine/Actor.h"
#include "Engine/Vector.h"
#include "Game/CurveTools.h"
#include "Game/PuffCloud.h"
#include "Game/PuffTrails.h"

/* A cutscene's effect: smoke that something leaves behind as it moves, clouds of puffs one after the other. Its owner tells it by messages
   what to do. The way between two frames is made a curve, to spread the clouds on it, but all of them begin at its end: a mistake of the
   game's. */

enum { kPlaces = 4 };               /* the last ones, the newest first */

enum {
    kTrailShow = 0,
    kTrailHide = 1,
    kTrailColor = 2,                /* r, g, b, a: up to 128 */
    kTrailSize = 3,                 /* these three in percent */
    kTrailSpeed = 4,
    kTrailFrames = 5,
    kTrailStop = 6,                 /* no more; the clouds get message 3 */
    kTrailPlace = 0x8000            /* a matrix */
};

typedef struct SmokePuffTrail {
    Actor mActor;                   /* 0x000 */
    Matrix mAt;                     /* 0x030 */
    s32 mTime;                      /* 0x070 */
    s32 mIsOn;                      /* 0x074 */
    u32 mColor;                     /* 0x078  r is the lowest byte */
    f32 mSize;                      /* 0x07C */
    f32 mX[kPlaces], mY[kPlaces], mZ[kPlaces];              /* 0x080 */
    f32 mSteps[kPlaces], mSums[kPlaces];                    /* 0x0B0  for CurveMake */
    f32 mPart[kPlaces];             /* 0x0D0 */
    f32 mBendX[kPlaces], mBendY[kPlaces], mBendZ[kPlaces];  /* 0x0E0 */
    Vec4 mPlace;                    /* 0x110 */
    Vec4 mPlaceBefore;              /* 0x120 */
    f32 mSpeed;                     /* 0x130 */
    f32 mFrames;                    /* 0x134 */
    PuffCloudKind mCloud;           /* 0x138 */
} SmokePuffTrail;
CHECK_SIZEOF(SmokePuffTrail, 0x190);

#define SET_COLOR(color, r, g, b, a)    \
    color = 0;                          \
    color += (r) & 0xFF;                \
    color += (g) << 8 & 0xFF00;         \
    color += (b) << 16 & 0xFF0000;      \
    color += (a) << 24

#define CLAMP_BYTE(x)       \
    if (x > 255) {          \
        x = 255;            \
    } else if (x < 0) {     \
        x = 0;              \
    }

static void SmokePuffTrailUpdate(SmokePuffTrail* self) {
    Vec4 points[10];
    f32 step, part, away;
    s32 count, i;

    self->mPlace.x = self->mAt.mRow[3].x;
    self->mPlace.y = self->mAt.mRow[3].y;
    self->mPlace.z = self->mAt.mRow[3].z;
    if (self->mIsOn != 0) {
        self->mTime++;
        away = VectorDistance(&self->mPlace, &self->mPlaceBefore);
        count = 1.0f + away / 50.0f;
        if (count > 10) {
            count = 10;
        } else if (count < 1) {
            count = 1;
        }
        self->mX[0] = self->mPlace.x;       /* all three into the same: another mistake */
        self->mX[0] = self->mPlace.y;
        self->mX[0] = self->mPlace.z;
        for (i = kPlaces - 1; i > 0; i--) {
            self->mX[i] = self->mX[i - 1];
            self->mY[i] = self->mY[i - 1];
            self->mZ[i] = self->mZ[i - 1];
        }
        CurveMake(kPlaces, self->mX, self->mY, self->mZ, self->mBendX, self->mBendY, self->mBendZ, self->mPart, self->mSteps, self->mSums);
        part = 0.0f;
        step = 1.0f / ((f32)count - 1.0f);
        for (i = 0; i < count; i++) {
            CurvePointAt(count, self->mPart, self->mX, self->mY, self->mZ, self->mBendX, self->mBendY, self->mBendZ, &points[i].x,
                &points[i].y, &points[i].z, part);
            part += step;
        }
        for (i = 0; i < count; i++) {
            void* cloud = NewPuffCloud(&self->mAt, &self->mCloud);

            ActorLink(self, cloud);
        }
    } else {
        self->mTime = 0;
    }
    VectorCopy(&self->mPlaceBefore, &self->mPlace);
}

static void SmokePuffTrailEnd(SmokePuffTrail* self) {
    self->mTime = 0;
}

static void SmokePuffTrailSetCloud(SmokePuffTrail* self) {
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

static void SmokePuffTrailInit(SmokePuffTrail* self, Matrix* at) {
    s32 i;

    self->mAt = *at;
    self->mTime = 0;
    self->mIsOn = 0;
    SET_COLOR(self->mColor, 0x40, 0x40, 0x40, 0x40);
    self->mSize = 1.0f;
    self->mSpeed = 1.0f;
    self->mFrames = 1.0f;
    self->mPlace.x = self->mAt.mRow[3].x;
    self->mPlace.y = self->mAt.mRow[3].y;
    self->mPlace.z = self->mAt.mRow[3].z;
    VectorCopy(&self->mPlaceBefore, &self->mPlace);
    for (i = 0; i < kPlaces; i++) {
        self->mX[i] = self->mPlace.x;
        self->mY[i] = self->mPlace.y;
        self->mZ[i] = self->mPlace.z;
    }
    SmokePuffTrailSetCloud(self);
}

static s32 SmokePuffTrailMessage(SmokePuffTrail* self, s32 message, s32* words) {
    s32 r, g, b, a;

    switch (message) {
    case kTrailPlace:
        self->mAt = *(Matrix*)words;
        break;
    case kTrailShow:
        self->mIsOn = 1;
        break;
    case kTrailHide:
        self->mIsOn = 0;
        break;
    case kTrailColor:
        r = words[1];
        g = words[2];
        b = words[3];
        a = words[4] * 2;
        CLAMP_BYTE(r)
        CLAMP_BYTE(g)
        CLAMP_BYTE(b)
        CLAMP_BYTE(a)
        SET_COLOR(self->mColor, r, g, b, a);
        SmokePuffTrailSetCloud(self);
        break;
    case kTrailSize:
        if (words[1] < 0) {
            words[1] = 0;
        }
        self->mSize = (f32)words[1] / 100.0f;
        SmokePuffTrailSetCloud(self);
        break;
    case kTrailSpeed:
        self->mSpeed = (f32)words[1] / 100.0f;
        SmokePuffTrailSetCloud(self);
        break;
    case kTrailFrames:
        self->mFrames = (f32)words[1] / 100.0f;
        SmokePuffTrailSetCloud(self);
        break;
    case kTrailStop:
        ActorSendToChildren(self, 3, (s32)words);
        self->mIsOn = 0;
        /* and what everybody does */
    default:
        return ActorDefaultMessage(self, message, (s32)words);
    }
    return 0;
}

void* NewSmokePuffTrail(Matrix* at) {
    SmokePuffTrail* self;

    if (at == NULL) {
        return NULL;
    }
    self = ActorNew(8, kActorNoLowMemory, sizeof(SmokePuffTrail), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SmokePuffTrailUpdate, (ActorFunc)SmokePuffTrailEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        SmokePuffTrailInit(self, at);
        ActorSetMessage(self, (ActorMessageFunc)SmokePuffTrailMessage);
    }
    return self;
}
