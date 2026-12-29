#include "Game/PuffJet.h"
#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/Prim.h"
#include "Engine/Texture.h"
#include "Game/SoundPlace.h"
#include "Sdk/MTX.h"

/* White puffs that a place throws out in one direction, steam or the like: each one grows, turns and fades for half a second, then starts
   again, until the time is up. */

enum { kGroups = 2, kInGroup = 16, kPuffs = kGroups * kInGroup, kLife = 32, kSoundFrames = 12 };

typedef struct PuffJet {
    Actor mActor;                   /* 0x000 */
    u8 x30_[4];
    Prim* mPrim;                    /* 0x034 */
    u8 x38_[0x40];
    Vec4 mPlace;                    /* 0x078 */
    Vec4 mDirection;                /* 0x088  length 1 */
    Vec4 mSteps[kPuffs];            /* 0x098  a frame's; w: how large the puff is, 0: it hasn't started */
    s32 mLives[kPuffs];             /* 0x298  frames that are left */
    s32 x318_;                      /* 0x318  0 */
    s32 mAge;                       /* 0x31C */
    u8 x320_[4];
    s32 mSoundTime;                 /* 0x324 */
    s32 mFollows;                   /* 0x328 */
    Vec4* mSource;                  /* 0x32C  or NULL */
    f32 mSpeed;                     /* 0x330 */
    f32 mMoreSpeed;                 /* 0x334  up to so much more */
    s32 x338_;                      /* 0x338  not used here */
    s32 mFrames;                    /* 0x33C  how long puffs start again */
    f32 mSize;                      /* 0x340  of a new puff, up to twice that */
    f32 mGrowth;                    /* 0x344 */
    f32 mMost;                      /* 0x348 */
} PuffJet;
CHECK_SIZEOF(PuffJet, 0x34C);

#define kTurn (2.0f * 3.1415937f)

static void PuffJetUpdate(PuffJet* self) {
    PrimSprite* sprite;
    Vec4* step;
    Vec4* point;
    Vec4* before;
    s32 group, i, ended, count;
    s32* life;
    s32 size, growth, most;

    if (self->mFollows) {
        self->mPlace = *self->mSource;
    }
    size = self->mSize;
    growth = self->mGrowth;
    most = self->mMost;
    PrimUseTexture(self->mPrim, gTextureSet);
    self->mPrim->mBuffer ^= 1;
    step = self->mSteps;
    life = self->mLives;
    ended = 0;
    count = 0;
    point = self->mPrim->mPoints[self->mPrim->mBuffer];
    before = self->mPrim->mPoints[1 - self->mPrim->mBuffer];
    sprite = self->mPrim->mVertices[self->mPrim->mBuffer];
    for (group = 0; group < kGroups; group++) {
        for (i = 0; i < kInGroup; i++) {
            if (step->w == 0.0f) {
                if (count < self->mAge) {
                    step->w = size * Random01() + size;
                    point->x = self->mPlace.x + step->x;
                    point->y = self->mPlace.y + step->y;
                    point->z = self->mPlace.z + step->z;
                    point->w = kTurn * Random01();
                    sprite->a = kLife;
                    *life = kLife;
                }
            } else if (*life < 0) {
                ended++;
                step->w = size * Random01() + size;
                point->x = self->mPlace.x + step->x;
                point->y = self->mPlace.y + step->y;
                point->z = self->mPlace.z + step->z;
                point->w = kTurn * Random01();
                if (self->mAge < self->mFrames) {
                    *life = kLife;
                    sprite->a = kLife;
                } else {
                    *life = kLife - (self->mAge - self->mFrames);
                    if (*life > 0) {
                        sprite->a = *life * 32 / kLife;
                    } else {
                        sprite->a = 0;
                    }
                }
            } else {
                step->w += growth;
                if (step->w > most) {
                    step->w = most;
                }
                point->x = before->x + step->x;
                point->y = before->y + step->y;
                point->z = before->z + step->z;
                if (i % 2 != 0) {
                    point->w = before->w + kTurn / 10.0f * Random01();
                } else {
                    point->w = before->w - kTurn / 10.0f * Random01();
                }
                sprite->a = *life * 32 / kLife;
            }
            sprite->mWidth = step->w * cosf(point->w);
            sprite->mHeight = step->w * sinf(point->w);
            count++;
            point++;
            before++;
            step++;
            sprite++;
            (*life)--;
            life++;
        }
    }
    if (self->mSoundTime++ > kSoundFrames) {
        self->mSoundTime = 0;
        SoundPlayAt(0x22B, &self->mPlace, 0);
    }
    self->mAge++;
    if (ended >= kPuffs - 1) {
        ActorEnd(self);
    }
}

static void PuffJetEnd(PuffJet* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
}

static void PuffJetMakePrim(PuffJet* self, Prim* prim, Texture* texture) {
    PrimSprite* sprite;
    PrimSprite* other;
    s32 group, i;

    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x44;
    sprite = prim->mVertices[0];
    other = prim->mVertices[1];
    for (group = 0; group < kGroups; group++) {
        for (i = 0; i < kInGroup; i++) {
            sprite->u0 = other->u0 = 0;
            sprite->v0 = other->v0 = 0;
            sprite->u1 = other->u1 = 0x1000;
            sprite->v1 = other->v1 = 0x1000;
            sprite->mWidth = other->mWidth = 0;
            sprite->mHeight = other->mHeight = 0;
            sprite->r = other->r = 0xFF;
            sprite->g = other->g = 0xFF;
            sprite->b = other->b = 0xFF;
            sprite->a = other->a = 0;
            sprite++;
            other++;
        }
    }
}

/* The puffs' speeds are made before New... sets mSpeed: they come out as whatever ActorNew left there (0, a guess). */
static s32 PuffJetInit(PuffJet* self) {
    Prim* prim;
    s32 group, i;
    Vec4* step;
    Vec4* point;
    Vec4* other;
    Texture* texture;
    s32* life;

    self->mSoundTime = 0;
    texture = TextureFind(0x98909E);
    prim = self->mPrim = PrimNew(kPrimSpritesTurned | kPrimTextured | kPrimFog | kPrimBlended, kGroups, kInGroup, 0);
    if (prim == NULL) {
        return -1;
    }
    PuffJetMakePrim(self, prim, texture);
    point = self->mPrim->mPoints[0];
    other = self->mPrim->mPoints[1];
    step = self->mSteps;
    life = self->mLives;
    for (group = 0; group < kGroups; group++) {
        for (i = 0; i < kInGroup; i++) {
            *point = self->mPlace;
            *other = *point;
            point->w = other->w = kTurn * Random01();
            PSVEC4Scale(&self->mDirection, step, -(self->mMoreSpeed * Random01() + self->mSpeed));
            step->w = 0.0f;
            *life = kLife;
            point++;
            other++;
            life++;
            step++;
        }
    }
    self->x318_ = self->mAge = 0;
    return 0;
}

void* NewUsualPuffJet(Vec4* at, Vec4* direction) {
    return NewPuffJet(at, direction, 0, 0x80, 480, 60.0f, 20.0f, 50.0f, 12.0f, 800.0f);
}

void* NewPuffJet(Vec4* at, Vec4* direction, s32 follows, s32 r6, s32 frames, f32 speed, f32 moreSpeed, f32 size, f32 growth, f32 most) {
    PuffJet* self = ActorNew(6, kActorNoLowMemory, sizeof(PuffJet), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)PuffJetUpdate, (ActorFunc)PuffJetEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mPlace = *at;
        VecNormalize(direction, &self->mDirection);
        if (PuffJetInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
        self->mFollows = follows;
        if (follows) {
            self->mSource = at;
        } else {
            self->mSource = NULL;
        }
        self->mSpeed = speed;
        self->mMoreSpeed = moreSpeed;
        self->x338_ = r6;
        self->mFrames = frames;
        self->mSize = size;
        self->mGrowth = growth;
        self->mMost = most;
    }
    return self;
}
