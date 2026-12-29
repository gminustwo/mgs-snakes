#include "Engine/Actor.h"
#include "Engine/NameHash.h"
#include "Engine/Prim.h"
#include "Engine/Transform.h"
#include "Game/Body.h"
#include "Game/SmokeBurst.h"
#include "Runtime/String.h"

/* A cloud of smoke ("bombgas1") that bursts out from a place and rises: 128 sprites in eight directions, each on a circle of its own. */

enum { kPuffs = 128, kWays = 8 };

typedef struct SmokeBurst {
    Actor mActor;                   /* 0x0000 */
    Prim* mPrim;                    /* 0x0030 */
    Vec4 mPlace;                    /* 0x0034 */
    f32 mAngle[kPuffs];             /* 0x0044  radians, on the circle that it turns in */
    f32 mTurn[kPuffs];              /* 0x0244 */
    f32 x444_[kPuffs];              /* 0x0444  200, not used here */
    f32 mGreen[kPuffs];             /* 0x0644  what its color goes to */
    f32 mWidth[kPuffs];             /* 0x0844 */
    f32 mHeight[kPuffs];            /* 0x0A44 */
    s32 mWay[kPuffs];               /* 0x0C44 */
    Matrix mWays[kWays];            /* 0x0E44 */
    s32 mTime;                      /* 0x1044  frames */
    Vec4 mStart;                    /* 0x1048 */
    f32 mSize;                      /* 0x1058  1: at the start */
    f32 mRise;                      /* 0x105C  mm a frame */
} SmokeBurst;
CHECK_SIZEOF(SmokeBurst, 0x1060);

#define kPi 3.1415927f
#define kHalfPi 1.5707964f

/* The file has a second set, a little off. */
#define kPi2 3.1415937f
#define kHalfPi2 1.5707968f

void* fn_7F18578C(Body* body, const Vec4* at, s32* state, s32 r6);

/* Not a part of the cloud. */
void* fn_7F176E10(Body* body, const Vec4* at, s32* state, s32 r6) {
    return fn_7F18578C(body, at, state, r6);
}

static void SmokeBurstUpdate(SmokeBurst* self) {
    Vec4* point;
    PrimSprite* sprite;
    PrimSprite* before;
    Vec4 at;
    s32 buffer;
    s32 i;
    f32 size, radius;

    self->mPrim->mBuffer ^= 1;
    buffer = self->mPrim->mBuffer;
    sprite = self->mPrim->mVertices[buffer];
    point = self->mPrim->mPoints[buffer];
    before = self->mPrim->mVertices[1 - buffer];
    for (i = 0; i < kWays; i++) {
        self->mWays[i].mRow[3].y += self->mRise;
    }
    if (self->mSize < 2.5f) {
        self->mSize += 0.1f;
        size = 600.0f + 2400.0f * (self->mSize - 1.0f) / 1.5f;
        radius = 200.0f + 800.0f * (self->mSize - 1.0f) / 1.5f;
        self->mRise *= 0.95f;
    } else {
        self->mSize += 0.02f;
        size = 3000.0f;
        radius = 1000.0f;
        self->mRise *= 0.97f;
    }
    for (i = 0; i < kPuffs; i++) {
        at.x = radius * self->mSize * SinFolded(kHalfPi + self->mAngle[i]);
        at.y = radius * SinFolded(self->mAngle[i]);
        at.z = 0.0f;
        at.w = 0.0f;
        if (at.x < 0.0f) {
            at.x = 0.0f;
        }
        TransformSet(&self->mWays[self->mWay[i]]);
        TransformPoints(&at, point, 1);
        self->mAngle[i] += self->mTurn[i];
        if (self->mAngle[i] < -kHalfPi2) {
            self->mAngle[i] += kPi2;
        }
        sprite->mWidth = size * self->mWidth[i];
        sprite->mHeight = size * self->mHeight[i];
        if (self->mTime > 32) {
            sprite->g = 0.72f * before->g + 0.28f * self->mGreen[i];
            sprite->b = 0.72f * before->b;
            if (before->a > 2) {
                sprite->a = before->a - 2;
            } else {
                sprite->mWidth = 0;
                sprite->mHeight = 0;
                sprite->a = 0;
            }
        } else if (self->mTime > 16) {
            sprite->g = 0.8f * before->g + 0.2f * self->mGreen[i];
            sprite->b = 0.8f * before->b;
        }
        point++;
        sprite++;
        before++;
    }
    if (++self->mTime >= 120) {
        ActorEnd(self);
    }
}

static void SmokeBurstEnd(SmokeBurst* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
}

static s32 SmokeBurstMakePrim(SmokeBurst* self, Vec4* place) {
    Prim* prim;
    Texture* texture;
    Vec4* point;
    PrimSprite* sprite;
    Angles turn;
    s32 i;

    prim = self->mPrim = PrimNew(0xA0005, kPuffs, 1, 0);
    texture = TextureFind(NameHash("bombgas1_alp"));
    prim->mPriority = 0;
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    point = prim->mPoints[0];
    sprite = prim->mVertices[0];
    for (i = 0; i < kWays; i++) {
        turn.x = 0;
        turn.y = i * 0x200;
        turn.z = 0;
        TransformMake(place, &turn);
        TransformGet2(&self->mWays[i]);
    }
    for (i = 0; i < kPuffs; i++) {
        f32 angle;

        *point = *place;
        sprite->u0 = 0;
        sprite->v0 = 0;
        sprite->u1 = 0x1000;
        sprite->v1 = 0x1000;
        angle = 2.0f * kPi2 * RandomBothWays();
        self->mWidth[i] = SinFolded(kHalfPi + angle);
        self->mHeight[i] = SinFolded(angle);
        sprite->mWidth = 600.0f * self->mWidth[i];
        sprite->mHeight = 600.0f * self->mHeight[i];
        sprite->r = (u32)Random() % 18 + 110;
        sprite->g = (u32)Random() % 52 + 32;
        sprite->b = Random() & 0xF;
        sprite->a = 64.0f * (0.25f * RandomBothWays() + 0.75f);
        self->mGreen[i] = 16.0f * RandomBothWays() + 32.0f;
        self->x444_[i] = 200.0f;
        self->mAngle[i] = kPi2 * RandomBothWays() + kHalfPi2;
        self->mTurn[i] = -0.052359894f;
        self->mWay[i] = i % kWays;
        point++;
        sprite++;
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], kPuffs * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], kPuffs * sizeof(PrimSprite));
    prim->mHidden |= 0xE000;
    return 1;
}

static s32 SmokeBurstInit(SmokeBurst* self, Vec4* place) {
    self->mTime = 0;
    self->mStart = *place;
    self->mSize = 1.0f;
    self->mRise = 300.0f;
    self->mPlace = *place;
    SmokeBurstMakePrim(self, place);
    return 0;
}

void* NewSmokeBurst(Vec4* place) {
    SmokeBurst* self = ActorNew(9, kActorNoLowMemory, sizeof(SmokeBurst), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SmokeBurstUpdate, (ActorFunc)SmokeBurstEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (SmokeBurstInit(self, place) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
