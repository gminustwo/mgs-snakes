#include "Game/SmokeTrail.h"
#include "Engine/Actor.h"
#include "Engine/Prim.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/EffectTools.h"
#include "Game/Map.h"
#include "Game/SmokePlume.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* The smoke behind a piece that an explosion throws away: every frame one puff at its place. They grow, darken, fade, and drift with the
   wind. */

enum { kGroups = 4, kInGroup = 16, kPuffs = kGroups * kInGroup };

typedef struct SmokeTrail {
    Actor mActor;                   /* 0x000 */
    Prim* mPrim;                    /* 0x030 */
    s32 mNext;                      /* 0x034  the puff that is made next */
    s32 mGrowth;                    /* 0x038  a frame's */
    f32 mSize;                      /* 0x03C  of a new puff */
    f32 mSpread;                    /* 0x040 */
    f32 mTurns[kPuffs];             /* 0x044  0 to 1: how a puff is turned, and how much the wind moves it */
    Vec4 mPlace;                    /* 0x144 */
    Vec4 mVelocity;                 /* 0x154 */
    Angles mWindAngles;             /* 0x164  follow the stage's */
    Vec4 mWind;                     /* 0x16C  before it is turned: 0, strength, 0 */
    u8 x17c_[0x10];
    s32 mFade;                      /* 0x18C  taken from a puff's alpha every fourth frame */
    s32 mTime;                      /* 0x190  frames that it still smokes */
    s32 mGrounds;                   /* 0x194 */
} SmokeTrail;
CHECK_SIZEOF(SmokeTrail, 0x198);

#define kTurn (2.0f * 3.1415937f)


static void SmokeTrailUpdate(SmokeTrail* self) {
    f32* nextTurn;
    Vec4* nextPoint;
    PrimSprite* next;
    s32 buffer, i;
    f32 value;
    Vec4 wind;
    PrimSprite* sprite;
    PrimSprite* spriteBefore;
    s32 gone;
    f32* turn;
    Vec4* point;
    Vec4* before;

    self->mPrim->mBuffer ^= 1;
    buffer = self->mPrim->mBuffer;
    self->mWind.z = self->mWind.x = 0.0f;
    value = lbl_80575900;
    if (value < 10.0f) {
        value = -10.0f;
    } else if (value > 100.0f) {
        value = -100.0f;
    } else {
        value = -value;
    }
    fn_7F1C6D38(&self->mWind.y, &value, 0.95f);
    fn_7F1C6D5C(&self->mWindAngles, &lbl_7F47ED38, 0.999f);
    TransformMake(&lbl_7F493220, &self->mWindAngles);
    TransformDirections(&self->mWind, &wind, 1);
    wind.y = 0.0f;
    point = self->mPrim->mPoints[buffer];
    before = self->mPrim->mPoints[1 - buffer];
    sprite = self->mPrim->mVertices[buffer];
    spriteBefore = self->mPrim->mVertices[1 - buffer];
    turn = self->mTurns;
    gone = 0;
    for (i = 0; i < kPuffs; i++) {
        point->x = *turn * wind.x + before->x;
        point->y = before->y;
        point->z = *turn * wind.z + before->z;
        if (self->mTime % 4 == 0) {
            sprite->a = spriteBefore->a < self->mFade ? 0 : spriteBefore->a - self->mFade;
        } else {
            sprite->a = spriteBefore->a;
        }
        if (sprite->a == 0) {
            gone++;
            sprite->mWidth = 0;
            sprite->mHeight = 0;
            sprite->r = sprite->g = sprite->b = 0;
        } else {
            sprite->mWidth = spriteBefore->mWidth + self->mGrowth;
            sprite->mHeight = spriteBefore->mHeight + self->mGrowth;
            sprite->b = spriteBefore->b < 0xC6 ? 0xC4 : spriteBefore->b - 2;
            sprite->r = sprite->g = sprite->b;
        }
        turn++;
        point++;
        before++;
        sprite++;
        spriteBefore++;
    }
    if (self->mTime > 0) {
        nextTurn = &self->mTurns[self->mNext];
        nextPoint = &self->mPrim->mPoints[buffer][self->mNext];
        next = &((PrimSprite*)self->mPrim->mVertices[buffer])[self->mNext];
        next->a = 0.5f * (32.0f * (1.0f + Random01()));
        next->r = next->g = next->b = (u32)Random() % 25 + 230;
        *nextTurn = Random01();
        if (Random() & 7) {
            next->mWidth = self->mSize * cosf(kTurn * *nextTurn);
            next->mHeight = self->mSize * sinf(kTurn * *nextTurn);
        } else {
            value = self->mSize * (1.0f + Random01());
            next->mWidth = value * cosf(kTurn * *nextTurn);
            next->mHeight = value * sinf(kTurn * *nextTurn);
        }
        self->mTime--;
        self->mVelocity.x *= 0.995f;
        self->mVelocity.y *= 0.995f;
        self->mVelocity.z *= 0.995f;
        self->mVelocity.y += kGravity * 0.8f;
        fn_7F1C70E8(&self->mPlace, &self->mPlace, &self->mVelocity, 0.9f, self->mSize, self->mGrounds);
        nextPoint->x = self->mSpread * RandomBothWays() + self->mPlace.x;
        nextPoint->y = self->mSpread * RandomBothWays() + self->mPlace.y;
        nextPoint->z = self->mSpread * RandomBothWays() + self->mPlace.z;
    } else if (gone >= kPuffs) {
        ActorEnd(self);
    }
    self->mNext++;
    if (self->mNext >= kPuffs) {
        self->mNext = 0;
    }
}

static void SmokeTrailEnd(SmokeTrail* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
}

static s32 SmokeTrailMakePrim(SmokeTrail* self, Prim* prim, Texture* texture, Vec4* at) {
    Vec4* point;
    PrimSprite* sprite;
    s32 group, i;

    prim->mPriority = 0;
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x44;
    point = prim->mPoints[0];
    sprite = prim->mVertices[0];
    for (group = 0; group < kGroups; group++) {
        for (i = 0; i < kInGroup; i++) {
            *point = *at;
            point++;
            sprite->u0 = 0;
            sprite->v0 = 0;
            sprite->u1 = 0x1000;
            sprite->v1 = 0x1000;
            sprite->mWidth = 0;
            sprite->mHeight = 0;
            sprite->r = sprite->g = sprite->b = 0;
            sprite->a = 0;
            sprite++;
        }
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], kPuffs * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], kPuffs * sizeof(PrimSprite));
    return 1;
}

static s32 SmokeTrailInit(SmokeTrail* self, Vec4* at, Vec4* velocity, s32 frames) {
    Prim* prim;
    Texture* texture;

    self->mGrounds = MapsGrounds(gTextureSet);
    self->mNext = 0;
    self->mTime = frames;
    self->mPlace = *at;
    self->mVelocity = *velocity;
    self->mSize = 4.0f * VecLength(velocity);
    self->mGrowth = 0.003f * self->mSize;
    self->mSpread = 0.25f * self->mSize;
    self->mFade = 1;
    texture = TextureFind(0x9695E3);
    prim = self->mPrim = PrimNew(kPrimSpritesTurned | kPrimTextured | kPrimBlended, kGroups, kInGroup, 0);
    if (prim == NULL) {
        return -1;
    }
    SmokeTrailMakePrim(self, prim, texture, at);
    prim->mFlags |= 0xE000;
    self->mWindAngles.x = -Random() & 0x7FF;
    self->mWindAngles.y = Random() & 0xFFF;
    self->mWindAngles.z = 0;
    fn_7F1C6D5C(&self->mWindAngles, &lbl_7F47ED38, 0.8f);
    return 0;
}

void* NewSmokeTrail(Vec4* at, Vec4* velocity, s32 frames) {
    SmokeTrail* self = ActorNew(6, kActorNoLowMemory, sizeof(SmokeTrail), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SmokeTrailUpdate, (ActorFunc)SmokeTrailEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (SmokeTrailInit(self, at, velocity, frames) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
