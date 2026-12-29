#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/Transform.h"
#include "Game/BlastCloud.h"
#include "Game/Camera.h"
#include "Game/Particles.h"
#include "Game/RayGlow.h"
#include "Runtime/Math.h"

/* A blast: a flash towards the camera, then fire and smoke that fly off from its middle for two seconds. */

#define PI 3.1415927f

enum { kClouds = 7, kPuffs = 200 };

typedef struct Puff {
    u8 mIsUsed;                     /* 0x00 */
    Vec4 mPlace;                    /* 0x04 */
    Vec4 mSize;                     /* 0x14 */
    Vec4 mGrowth;                   /* 0x24  these three are for a frame */
    Vec4 mSpeed;                    /* 0x34 */
    Vec4 mPull;                     /* 0x44 */
    f32 mTime;                      /* 0x54 */
    s32 mLife;                      /* 0x58 */
    u8 r, g, b, a;                  /* 0x5C */
    s32 mCloud;                     /* 0x60  the one it is in, and its number there */
    s32 mNumber;                    /* 0x64 */
} Puff;
CHECK_SIZEOF(Puff, 0x68);

typedef struct BlastCloud {
    Actor mActor;                   /* 0x00 */
    Phases mPhases;                 /* 0x30  0: nothing, 1: it goes off */
    Matrix mPlace;                  /* 0x44 */
    f32 mSize;                      /* 0x84 */
    s32 mFlash;                     /* 0x88  a number in cloud 2, -1: none */
    f32 mDrag;                      /* 0x8C  what is left of a speed after a frame */
    void* mClouds[kClouds];         /* 0x90 */
    Puff mPuffs[kPuffs];            /* 0xAC */
} BlastCloud;
CHECK_SIZEOF(BlastCloud, 0x51EC);

static u8 BlastCloudRun(BlastCloud* self);
static void BlastCloudMovePuffs(BlastCloud* self);
static s32 BlastCloudAddPuff(BlastCloud* self, Vec4* at, Vec4* size, Vec4* growth, Vec4* speed, Vec4* pull, u8 r, u8 g, u8 b, u8 a, s32 cloud,
                             s32 life);

static void BlastCloudUpdate(BlastCloud* self) {
    if (!BlastCloudRun(self)) {
        ActorEnd(self);
    }
}

static void BlastCloudEnd(BlastCloud* self) {
    s32 i;

    for (i = 0; i < kClouds; i++) {
        if (self->mClouds[i] != NULL) {
            SpriteCloudFree(self->mClouds[i]);
        }
    }
}

static u8 BlastCloudRun(BlastCloud* self) {
    PhasesRun(&self->mPhases);
    BlastCloudMovePuffs(self);
    return 1;
}

static void BlastCloudStart(BlastCloud* self) {
    PhasesBegin(&self->mPhases, 1);
}

static void BlastCloudNothing(BlastCloud* self) {
}

static void BlastCloudBegin(void* data) {
    BlastCloud* self = data;
    s32 i;

    BlastCloudNothing(self);
    for (i = 0; i < kClouds; i++) {
        SpriteCloudShow(self->mClouds[i], 1);
    }
}

static u8 BlastCloudFrame(void* data) {
    BlastCloud* self = data;
    Camera* view;
    s32 i, k, frame, isEven;
    f32 time, length, reach;
    Vec4 toView;
    Vec4 at;
    Vec4 size;
    Vec4 growth;
    Vec4 speed;
    Vec4 pull;
    Vec4 way;
    Angles turn;

    time = FrameTime();
    view = ViewGet(0);
    toView.x = view->mEye.x - self->mPlace.mRow[3].x;
    toView.y = view->mEye.y - self->mPlace.mRow[3].y;
    toView.z = view->mEye.z - self->mPlace.mRow[3].z;
    toView.w = 1.0f;
    VecNormalize(&toView, &toView);
    if (PhasesFrames(&self->mPhases) == 0) {
        at.x = 1000.0f * toView.x + self->mPlace.mRow[3].x;
        at.y = 1000.0f * toView.y + self->mPlace.mRow[3].y;
        at.z = 1000.0f * toView.z + self->mPlace.mRow[3].z;
        at.w = 1.0f;
        size.y = size.x = 10000.0f * self->mSize;
        SpriteCloudAdd(self->mClouds[1], &at, &size, 255);
        growth.y = growth.x = 10.0f * self->mSize * time;
        pull.x = 0.0f;
        pull.y = 0.0f;
        pull.z = 0.0f;
        for (i = 0; i < 24; i++) {
            way.x = 0.0f;
            way.y = 0.0f;
            way.z = 1.0f;
            way.w = 1.0f;
            turn.x = Random() & 0xFFF;
            turn.y = Random() & 0xFFF;
            turn.z = 0;
            TransformMake(&lbl_7F493220, &turn);
            TransformPoints(&way, &way, 1);
            at.x = self->mPlace.mRow[3].x;
            at.y = self->mPlace.mRow[3].y;
            at.z = self->mPlace.mRow[3].z;
            size.y = size.x = self->mSize * (300.0f * Random01() + 1100.0f);
            reach = self->mSize * (20.0f * Random01() + 210.0f);
            length = time * reach;
            speed.x = way.x * length;
            speed.y = way.y * length;
            speed.z = way.z * length;
            pull.x = 0.0f;
            pull.y = 0.0f;
            pull.z = 0.0f;
            BlastCloudAddPuff(self, &at, &size, &growth, &speed, &pull, 255, 80, 32, 255, 0, 60);
        }
    }
    if (PhasesFrames(&self->mPhases) == FramesOf(3)) {
        at.x = self->mPlace.mRow[3].x;
        at.y = self->mPlace.mRow[3].y;
        at.z = self->mPlace.mRow[3].z;
        at.w = 1.0f;
        size.y = size.x = 1500.0f * self->mSize;
        self->mFlash = SpriteCloudAdd(self->mClouds[2], &at, &size, 255);
        if (self->mFlash >= 0) {
            growth.y = growth.x = 35.0f * self->mSize * time;
            SpriteCloudSetGrowth(self->mClouds[2], self->mFlash, &growth);
            SpriteCloudSetFade(self->mClouds[2], self->mFlash, -18.0f);
        }
        growth.y = growth.x = 5.0f * self->mSize * time;
        pull.x = 0.0f;
        pull.y = 0.0f;
        pull.z = 0.0f;
        for (i = 0; i < 24; i++) {
            way.x = 0.0f;
            way.y = 0.0f;
            way.z = 1.0f;
            way.w = 1.0f;
            turn.x = (u32)Random() % 796 + 1820;
            turn.y = Random() & 0xFFF;
            turn.z = 0;
            TransformMake(&lbl_7F493220, &turn);
            TransformPoints(&way, &way, 1);
            at.x = self->mPlace.mRow[3].x;
            at.y = self->mPlace.mRow[3].y;
            at.z = self->mPlace.mRow[3].z;
            at.w = 1.0f;
            size.y = size.x = self->mSize * (200.0f * Random01() + 1000.0f);
            reach = self->mSize * (40.0f * Random01() + 110.0f);
            length = time * reach;
            speed.x = way.x * length;
            speed.y = way.y * length;
            speed.z = way.z * length;
            BlastCloudAddPuff(self, &at, &size, &growth, &speed, &pull, 32, 32, 32, 140, i % 2 == 0 ? 3 : 5, 90);
        }
    }
    if (self->mFlash >= 0) {
        if (SpriteCloudHas(self->mClouds[2], self->mFlash)) {
            at.x = 1000.0f * toView.x + self->mPlace.mRow[3].x;
            at.y = 1000.0f * toView.y + self->mPlace.mRow[3].y;
            at.z = 1000.0f * toView.z + self->mPlace.mRow[3].z;
            SpriteCloudMove(self->mClouds[2], self->mFlash, &at);
        } else {
            self->mFlash = -1;
        }
    }
    if (PhasesFrames(&self->mPhases) == FramesOf(6)) {
        growth.y = growth.x = 5.0f * self->mSize * time;
        pull.x = 0.0f;
        pull.y = 0.0f;
        pull.z = 0.0f;
        for (i = 0; i < 20; i++) {
            way.x = 0.0f;
            way.y = 0.0f;
            way.z = 1.0f;
            way.w = 1.0f;
            turn.x = (u32)Random() % 1592 + 2275;
            turn.y = Random() & 0xFFF;
            turn.z = 0;
            TransformMake(&lbl_7F493220, &turn);
            TransformPoints(&way, &way, 1);
            at.x = self->mPlace.mRow[3].x;
            at.y = self->mPlace.mRow[3].y;
            at.z = self->mPlace.mRow[3].z;
            at.w = 1.0f;
            size.y = size.x = self->mSize * (200.0f * Random01() + 700.0f);
            reach = self->mSize * (60.0f * Random01() + 180.0f);
            length = time * reach;
            speed.x = way.x * length;
            speed.y = way.y * length;
            speed.z = way.z * length;
            BlastCloudAddPuff(self, &at, &size, &growth, &speed, &pull, 32, 32, 32, 140, i % 2 == 0 ? 3 : 5, 90);
        }
        for (i = 0; i < 16; i++) {
            way.x = 0.0f;
            way.y = 0.0f;
            way.z = 1.0f;
            way.w = 1.0f;
            turn.x = (u32)Random() % 796 + 1365;
            turn.y = Random() & 0xFFF;
            turn.z = 0;
            TransformMake(&lbl_7F493220, &turn);
            TransformPoints(&way, &way, 1);
            at.x = self->mPlace.mRow[3].x;
            at.y = self->mPlace.mRow[3].y;
            at.z = self->mPlace.mRow[3].z;
            at.w = 1.0f;
            growth.y = growth.x = 0.0f;
            pull.x = 0.0f;
            pull.y = 0.0f;
            pull.z = 0.0f;
            reach = self->mSize * (40.0f * Random01() + 260.0f);
            isEven = i % 2 == 0;
            for (k = 0; k < 4; k++) {
                length = 70.0f + k * (reach - 70.0f) / 3.0f;
                length *= time * (0.2f * Random01() + 0.8f);
                speed.x = way.x * length;
                speed.y = way.y * length;
                speed.z = way.z * length;
                size.y = size.x = self->mSize * (400.0f * Random01() + 800.0f);
                BlastCloudAddPuff(self, &at, &size, &growth, &speed, &pull, 32, 32, 32, 140, isEven ? 3 : 5, 60);
            }
        }
    }
    frame = PhasesFrames(&self->mPhases);
    if (frame >= FramesOf(5) && frame < FramesOf(25) && frame % FramesOf(5) == 0) {
        way.x = 0.0f;
        way.y = 0.0f;
        way.z = 1.0f;
        way.w = 1.0f;
        turn.x = Random() & 0xFFF;
        turn.y = Random() & 0xFFF;
        turn.z = 0;
        TransformMake(&lbl_7F493220, &turn);
        TransformPoints(&way, &way, 1);
        length = self->mSize * (0.0f * Random01() + 0.0f);
        at.x = way.x * length + self->mPlace.mRow[3].x;
        at.y = way.y * length + self->mPlace.mRow[3].y;
        at.z = way.z * length + self->mPlace.mRow[3].z;
        at.w = 1.0f;
        growth.y = growth.x = 5.0f * self->mSize * time;
        for (i = 0; i < 2; i++) {
            size.y = size.x = self->mSize * (500.0f * Random01() + 1300.0f);
            way.x = 0.0f;
            way.y = 0.0f;
            way.z = 1.0f;
            way.w = 1.0f;
            turn.x = Random() & 0xFFF;
            turn.y = Random() & 0xFFF;
            turn.z = 0;
            TransformMake(&lbl_7F493220, &turn);
            TransformPoints(&way, &way, 1);
            reach = self->mSize * (20.0f * Random01() + 140.0f);
            length = time * reach;
            speed.x = way.x * length;
            speed.y = way.y * length;
            speed.z = way.z * length;
            pull.x = 0.0f;
            pull.y = 0.06f * time;
            pull.z = 0.0f;
            BlastCloudAddPuff(self, &at, &size, &growth, &speed, &pull, 255, 80, 32, 255, i % 2 == 0 ? 4 : 6, 60);
        }
    }
    if (PhasesTime(&self->mPhases) >= 119.0f) {
        ActorEnd(self);
        return 0;
    }
    return 1;
}

static void BlastCloudClear(BlastCloud* self) {
    Puff* puff = self->mPuffs;
    s32 i;

    for (i = 0; i < kPuffs; i++) {
        puff->mIsUsed = 0;
        puff->mPlace = lbl_7F493220;
        puff->mSize = lbl_7F493220;
        puff->mGrowth = lbl_7F493220;
        puff->mSpeed = lbl_7F493220;
        puff->mPull = lbl_7F493220;
        puff->mTime = 0.0f;
        puff->mLife = 0;
        puff->r = 255;
        puff->g = 255;
        puff->b = 255;
        puff->a = 255;
        puff->mCloud = 0;
        puff->mNumber = -1;
        puff++;
    }
}

/* 0: all puffs are in use. When its cloud is full, one after the other is filled in vain: they aren't in use then. */
static s32 BlastCloudAddPuff(BlastCloud* self, Vec4* at, Vec4* size, Vec4* growth, Vec4* speed, Vec4* pull, u8 r, u8 g, u8 b, u8 a, s32 cloud,
                             s32 life) {
    Puff* puff = self->mPuffs;
    s32 i;

    for (i = 0; i < kPuffs; i++) {
        if (!puff->mIsUsed) {
            puff->mPlace = *at;
            puff->mSize = *size;
            puff->mGrowth = *growth;
            puff->mSpeed = *speed;
            puff->mPull = *pull;
            puff->mTime = 0.0f;
            puff->mLife = life;
            puff->r = r;
            puff->g = g;
            puff->b = b;
            puff->a = a;
            puff->mCloud = cloud;
            puff->mNumber = SpriteCloudAdd(self->mClouds[puff->mCloud], &puff->mPlace, &puff->mSize, puff->a);
            if (puff->mNumber >= 0) {
                SpriteCloudSetGrowth(self->mClouds[puff->mCloud], puff->mNumber, &puff->mGrowth);
                SpriteCloudSetSpin(self->mClouds[puff->mCloud], puff->mNumber, 4.0f * PI / 180.0f * Random01() - 2.0f * PI / 180.0f);
                SpriteCloudSetColor(self->mClouds[puff->mCloud], puff->mNumber, puff->r, puff->g, puff->b);
                puff->mIsUsed = 1;
                return 1;
            }
        }
        puff++;
    }
    return 0;
}

static void BlastCloudMovePuffs(BlastCloud* self) {
    Puff* puff;
    s32 i;
    u8 alpha;
    f32 time = FrameTime();

    puff = self->mPuffs;
    for (i = 0; i < kPuffs; i++) {
        if (puff->mIsUsed) {
            if (puff->mTime < 22.0f) {
                puff->mSpeed.x *= self->mDrag;
                puff->mSpeed.y *= self->mDrag;
                puff->mSpeed.z *= self->mDrag;
            }
            puff->mPlace.x += puff->mSpeed.x;
            puff->mPlace.y += puff->mSpeed.y;
            puff->mPlace.z += puff->mSpeed.z;
            puff->mSpeed.x += puff->mPull.x;
            puff->mSpeed.y += puff->mPull.y;
            puff->mSpeed.z += puff->mPull.z;
            puff->mSize.x += puff->mGrowth.x;
            puff->mSize.y += puff->mGrowth.y;
            puff->mSize.z += puff->mGrowth.z;
            alpha = puff->a * ((f32)(puff->mLife - 1) - puff->mTime) / (f32)(puff->mLife - 1);
            SpriteCloudMove(self->mClouds[puff->mCloud], puff->mNumber, &puff->mPlace);
            SpriteCloudSetSize(self->mClouds[puff->mCloud], puff->mNumber, &puff->mSize);
            SpriteCloudSetAlpha(self->mClouds[puff->mCloud], puff->mNumber, alpha);
            if (puff->mTime >= (f32)(puff->mLife - 1)) {
                puff->mIsUsed = 0;
                SpriteCloudRemove(self->mClouds[puff->mCloud], puff->mNumber);
                continue;           /* a mistake of the game's: puff stays, and the last ones aren't moved in this frame */
            }
            puff->mTime += time;
        }
        puff++;
    }
}

static PhaseFuncs sPhases[2] = {{NULL, NULL}, {BlastCloudBegin, BlastCloudFrame}};
static CloudSetup sClouds[kClouds] = {{10, 32, 1}, {11, 1, 1}, {12, 1, 1}, {5, 80, 0}, {10, 110, 1}, {5, 80, 0}, {10, 110, 1}};

static s32 BlastCloudInit(BlastCloud* self, const Matrix* at, f32 size) {
    s32 i;
    f32 time = FrameTime();

    self->mPlace = *at;
    self->mSize = size;
    self->mFlash = -1;
    self->mDrag = pow(0.85f, time);
    for (i = 0; i < kClouds; i++) {
        self->mClouds[i] = NULL;
    }
    PhasesInit(&self->mPhases, self, sPhases, 2);
    for (i = 0; i < kClouds; i++) {
        self->mClouds[i] = NewSpriteCloud(sClouds[i].mKind, sClouds[i].mCount, sClouds[i].mBlend);
        if (self->mClouds[i] == NULL) {
            return -1;
        }
        SpriteCloudRun(self->mClouds[i], 1);
        SpriteCloudShow(self->mClouds[i], 0);
    }
    BlastCloudClear(self);
    BlastCloudNothing(self);
    BlastCloudStart(self);
    return 0;
}

void* NewBlastCloud(const Matrix* at, f32 size) {
    BlastCloud* self = ActorNew(6, kActorNoLowMemory, sizeof(BlastCloud), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)BlastCloudUpdate, (ActorFunc)BlastCloudEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (BlastCloudInit(self, at, size) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
