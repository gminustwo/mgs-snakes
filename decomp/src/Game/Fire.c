#include "Engine/Actor.h"
#include "Engine/NameHash.h"
#include "Engine/Prim.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Game/Fire.h"
#include "Game/SmokeStream.h"
#include "Game/SoundPlace.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* A fire in a box around a matrix that it follows until it is told to stay. Smoke above it, and once a stream of smoke. */

enum { kFlames = 192, kPuffs = 32, kBurns = 150 };

/* what the owner writes to *mState */
enum { kFireFollows = 1, kFireStays = 2 };

typedef struct Fire {
    Actor mActor;                   /* 0x0000 */
    Prim* mPrim;                    /* 0x0030  the flames */
    Flame mFlames[kFlames];         /* 0x0034 */
    Matrix* mMatrix;                /* 0x1534 */
    Matrix mStayAt;                 /* 0x1538  a copy, for the time when the owner's is gone */
    Vec4 mMax;                      /* 0x1578  the box, seen from there */
    Vec4 mMin;                      /* 0x1588 */
    f32 mSize;                      /* 0x1598 */
    f32 x159c_;                     /* 0x159C  200, not read here */
    u8 x15a0_[4];
    f32 mSpeed;                     /* 0x15A4 */
    s32* mState;                    /* 0x15A8  the owner's */
    s32 mLastState;                 /* 0x15AC */
    s32 mFrames;                    /* 0x15B0  kBurns, not read here */
    s32 mTime;                      /* 0x15B4 */
    Prim* mSmoke;                   /* 0x15B8 */
    Vec4 mPuffs[kPuffs];            /* 0x15BC  their velocities */
    s32 mNextPuff;                  /* 0x17BC */
    Vec4 mMiddle;                   /* 0x17C0 */
    f32 mReach;                     /* 0x17D0  0.5: flames begin anywhere in the box, less: nearer to mMin */
    s32 mSmokeAt;                   /* 0x17D4  when the stream of smoke begins */
    s32 mCrackles;                  /* 0x17D8 */
    s32 mCrackle;                   /* 0x17DC  which of the four */
    s32 mCrackleWait;               /* 0x17E0 */
} Fire;
CHECK_SIZEOF(Fire, 0x17E4);
CHECK_OFFSETOF(Fire, mMax, 0x1578);
CHECK_OFFSETOF(Fire, mPuffs, 0x15BC);

#define PI 3.14159265f
#define PI_GAME 3.1415937f          /* the game has both */
#define COS(x) SinFolded(PI / 2.0f + (x))

/* A place in the box. */
#define BETWEEN(axis, half) \
    part = (half) * RandomBothWays() + (half); \
    at.axis = self->mMax.axis * part + self->mMin.axis * (1.0f - part)

static s32 sCrackles[4] = {0xD1, 0xD2, 0xD3, 0xD4};

/* 0: all flames are out. */
static s32 FireBurn(Fire* self) {
    s32 i;
    Vec4* point;
    Vec4* before;
    PrimSprite* sprite;
    PrimSprite* old;
    Flame* flame;
    s32 fades;
    s32 gone;
    s32 buffer;
    Vec4 at;
    Vec4 low;

    flame = self->mFlames;
    gone = 0;
    self->mPrim->mBuffer ^= 1;
    buffer = self->mPrim->mBuffer;
    point = self->mPrim->mPoints[buffer];
    before = self->mPrim->mPoints[1 - buffer];
    sprite = self->mPrim->mVertices[buffer];
    old = self->mPrim->mVertices[1 - buffer];
    fades = self->mTime % 4 == 0;
    if (self->mLastState == kFireFollows) {
        if (*self->mState == kFireStays) {
            self->mStayAt = *self->mMatrix;
            self->mMatrix = &self->mStayAt;
        }
        self->mLastState = *self->mState;
    }
    for (i = 0; i < kFlames; i++) {
        if (old->a > 0x50) {
            f32 across;

            PSVEC4Add(before, flame, point);
            flame->mVelocity.x = 12.5f * RandomBothWays();
            flame->mVelocity.z = 12.5f * RandomBothWays();
            across = COS(flame->mAngle);
            sprite->mWidth = flame->mSize * across;
            sprite->mHeight = flame->mSize * across;
            flame->mAngle += flame->mTurn;
            if (flame->mAngle > PI_GAME) {
                flame->mAngle -= 2.0f * PI_GAME;
            } else if (flame->mAngle < -PI_GAME) {
                flame->mAngle += 2.0f * PI_GAME;
            }
            if (sprite->a > 0x55) {
                flame->mSize *= 0.985f;
                flame->mVelocity.y += 0.6f * self->mReach;
                sprite->a = old->a;
                if (fades) {
                    sprite->a--;
                }
            } else {
                flame->mSize *= 0.5f;
                flame->mVelocity.y += 0.2f * self->mReach;
                sprite->a = old->a - 1;
            }
        } else if (i > self->mTime - kBurns) {
            f32 part;
            f32 across;

            BETWEEN(x, self->mReach);
            BETWEEN(y, self->mReach);
            BETWEEN(z, self->mReach);
            at.w = 1.0f;
            TransformSet(self->mMatrix);
            TransformPoints(&at, point, 1);
            part = 0.5f * RandomBothWays() + 0.5f;
            flame->mSize = self->mSize * (0.5f + part);
            flame->mAngle = PI_GAME / 2.0f;
            flame->mVelocity.x = 5.0f / 6.0f * self->mSpeed * RandomBothWays();
            flame->mVelocity.y = 2.0f / 3.0f * self->mSpeed + self->mSpeed * (1.0f - part);
            flame->mVelocity.z = 5.0f / 6.0f * self->mSpeed * RandomBothWays();
            PSVEC4Scale(flame, flame, 0.5f);
            across = COS(flame->mAngle);
            sprite->mWidth = flame->mSize * across;
            sprite->mHeight = flame->mSize * across;
            sprite->a = (Random() & 0xF) + 0x50;
        } else {
            sprite->mWidth = sprite->mHeight = 0;
            sprite->a = 0;
            gone++;
        }
        point++;
        before++;
        sprite++;
        old++;
        flame++;
    }
    PSVEC4Scale(&self->mMax, &at, self->mReach);
    PSVEC4Scale(&self->mMin, &low, 1.0f - self->mReach);
    PSVEC4Add(&at, &low, &at);
    TransformSet(self->mMatrix);
    TransformPoints(&at, &self->mMiddle, 1);
    if (self->mTime == self->mSmokeAt) {
        NewSmokeStream(&self->mMiddle, 300.0f);
    }
    if (self->mTime > kBurns && self->mSize > 100.0f) {
        if (self->mReach > 0.2f) {
            self->mReach -= 0.0025f;
        }
        self->mSpeed *= 0.99f;
        self->mSize *= 0.99f;
    }
    if (self->mCrackles && self->mReach > 0.4f) {
        if (self->mCrackleWait <= 0) {
            SoundPlayAt(sCrackles[self->mCrackle], &self->mMatrix->mRow[3], 0);
            self->mCrackleWait = (u32)Random() % 10 + 6;
        } else {
            self->mCrackleWait--;
        }
    }
    return gone < kFlames;
}

/* A new puff of smoke somewhere in the box. */
#define PUFF(rise, spread)                                                             \
    newPoint = &self->mSmoke->mPoints[buffer][self->mNextPuff];                        \
    newSprite = &((PrimSprite*)self->mSmoke->mVertices[buffer])[self->mNextPuff];      \
    newVelocity = &self->mPuffs[self->mNextPuff];                                      \
    BETWEEN(x, 0.5f);                                                                  \
    BETWEEN(y, 0.5f);                                                                  \
    BETWEEN(z, 0.5f);                                                                  \
    at.w = 1.0f;                                                                       \
    TransformSet(self->mMatrix);                                                       \
    TransformPoints(&at, newPoint, 1);                                                 \
    newVelocity->y = (spread) * RandomBothWays() + (rise);                             \
    newVelocity->x += 0.2f * newVelocity->y * RandomBothWays();                        \
    newVelocity->z += 0.2f * newVelocity->y * RandomBothWays();                        \
    newSprite->a = (Random() & 0xF) + 0x20

/* 0: all of it is gone. */
static s32 FireSmoke(Fire* self) {
    Vec4* newVelocity;
    PrimSprite* newSprite;
    s32 buffer;
    Vec4* newPoint;
    s32 i;
    Vec4* point;
    Vec4* before;
    PrimSprite* sprite;
    PrimSprite* old;
    Vec4* velocity;
    s32 gone;
    Vec4 at;
    f32 part;

    velocity = self->mPuffs;
    gone = 0;
    self->mSmoke->mBuffer ^= 1;
    buffer = self->mSmoke->mBuffer;
    point = self->mSmoke->mPoints[buffer];
    before = self->mSmoke->mPoints[1 - buffer];
    sprite = self->mSmoke->mVertices[buffer];
    old = self->mSmoke->mVertices[1 - buffer];
    for (i = 0; i < kPuffs; i++) {
        if (old->a != 0) {
            PSVEC4Add(before, velocity, point);
            point->x += 0.5f * velocity->y * RandomBothWays();
            point->z += 0.5f * velocity->y * RandomBothWays();
            velocity->x *= 0.99f;
            velocity->z *= 0.99f;
            sprite->a = old->a - 1;
        } else {
            sprite->a = 0;
            gone++;
        }
        point++;
        before++;
        velocity++;
        sprite++;
        old++;
    }
    if (self->mTime < 180) {
        PUFF(100.0f, 25.0f);
    } else if (self->mTime < 270) {
        if ((u32)Random() % ((self->mTime - 180) / 6 + 2) == 0) {
            PUFF(100.0f, 25.0f);
        }
    }
    if (++self->mNextPuff >= kPuffs) {
        self->mNextPuff = 0;
    }
    if (gone >= kPuffs) {
        return 0;
    }
    return 1;
}

static void FireUpdate(Fire* self) {
    s32 burns = FireBurn(self);
    s32 smokes = FireSmoke(self);

    if (!burns && !smokes) {
        ActorEnd(self);
    } else {
        self->mTime++;
    }
}

static void FireEnd(Fire* self) {
    if (self->mPrim != NULL) {
        self->mPrim = fn_7F1C6BB4(self->mPrim);
    }
    if (self->mSmoke != NULL) {
        self->mSmoke = fn_7F1C6BB4(self->mSmoke);
    }
}

/* The picture as it is, turned by half, upside down or mirrored. */
#define TURN_PICTURE(way)  \
    switch (way) {         \
    case 0:                \
        v1 = u1 = 4096.0f; \
        break;             \
    case 1:                \
        v0 = u0 = 4096.0f; \
        break;             \
    case 2:                \
        v0 = u1 = 4096.0f; \
        break;             \
    case 3:                \
        v1 = u0 = 4096.0f; \
        break;             \
    }                      \
    sprite->u0 = u0;       \
    sprite->v0 = v0;       \
    sprite->u1 = u1;       \
    sprite->v1 = v1

static s32 FireMakeFlames(Fire* self) {
    s32 i;
    Prim* prim;
    PrimSprite* sprite;
    Texture* texture;
    Flame* flame;

    prim = self->mPrim = PrimNew(0xA0005, 12, 16, 0);
    if (prim == NULL) {
        return 0;
    }
    texture = TextureFind(NameHash("blood_2bw_msk"));
    prim->mPriority = 0;
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    sprite = prim->mVertices[0];
    flame = self->mFlames;
    memset(prim->mPoints[0], 0, 0x40);        /* only four of them: the game's mistake */
    memset(prim->mPoints[1], 0, 0x40);
    for (i = 0; i < kFlames; i++) {
        f32 u0, v0, u1, v1;

        v0 = v1 = u0 = u1 = 0.0f;
        TURN_PICTURE(i % 4);
        sprite->r = 0x48;
        sprite->g = (u32)Random() % 24 + 24;
        sprite->b = 0x10;
        sprite->a = (Random() & 0x1F) + 0x20;
        flame->mSize = self->mSize * (0.5f * RandomBothWays() + 1.0f);
        flame->mAngle = 2.0f * PI_GAME * RandomBothWays();
        flame->mTurn = 0.1f * PI_GAME * RandomBothWays();
        sprite->mWidth = flame->mSize * COS(flame->mAngle);
        sprite->mHeight = flame->mSize * SinFolded(flame->mAngle);
        flame->mVelocity.x = 100.0f * RandomBothWays();
        flame->mVelocity.y = 150.0f * RandomBothWays() + 200.0f;
        flame->mVelocity.z = 100.0f * RandomBothWays();
        flame->mVelocity.w = 0.0f;
        sprite++;
        flame++;
    }
    memcpy(prim->mVertices[1], prim->mVertices[0], kFlames * sizeof(PrimSprite));
    prim->mFlags |= 0xE000;
    return 1;
}

static s32 FireMakeSmoke(Fire* self) {
    Prim* prim;
    Texture* texture;
    s32 i;
    Vec4* point;
    PrimSprite* sprite;
    Vec4* velocity;

    prim = self->mSmoke = PrimNew(0xA0004, 2, 16, 0);
    if (prim == NULL) {
        return 0;
    }
    texture = TextureFind(NameHash("bombpowder7_msk"));
    prim->mPriority = 0;
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    point = prim->mPoints[0];
    sprite = prim->mVertices[0];
    velocity = self->mPuffs;
    for (i = 0; i < kPuffs; i++, point++, sprite++, velocity++) {
        f32 u0, v0, u1, v1;

        v0 = v1 = u0 = u1 = 0.0f;
        *point = lbl_7F493220;
        TURN_PICTURE(i % 4);
        sprite->r = 0x80;
        sprite->g = 0x80;
        sprite->b = 0x80;
        sprite->a = 0;
        sprite->mWidth = 300;
        sprite->mHeight = 300;
        *velocity = lbl_7F493220;
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], kPuffs * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], kPuffs * sizeof(PrimSprite));
    prim->mFlags |= 0xE000;
    return 1;
}

static s32 FireInit(Fire* self, Matrix* matrix, Vec4* max, Vec4* min, s32* state, s32 crackles) {
    self->mMatrix = matrix;
    self->mStayAt = *matrix;
    self->mStayAt.mRow[3].w = 1.0f;
    self->mMax = *max;
    self->mMin = *min;
    self->mState = state;
    self->mLastState = *self->mState;
    self->mSize = 300.0f;
    self->x159c_ = 200.0f;
    self->mSpeed = 10.0f;
    self->mReach = 0.5f;
    self->mFrames = kBurns;
    self->mTime = 0;
    self->mSmokeAt = (u32)Random() % 60;
    self->mNextPuff = 0;
    self->mCrackles = crackles;
    self->mCrackle = Random() & 3;
    self->mCrackleWait = 0;
    if (!FireMakeFlames(self)) {
        return -1;
    }
    if (!FireMakeSmoke(self)) {
        return -1;
    }
    return 0;
}

void* NewFire(Matrix* matrix, Vec4* max, Vec4* min, s32* state, s32 crackles) {
    Fire* self = ActorNew(9, kActorNoLowMemory, sizeof(Fire), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)FireUpdate, (ActorFunc)FireEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (FireInit(self, matrix, max, min, state, crackles) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
