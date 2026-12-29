#include "Engine/Actor.h"
#include "Engine/NameHash.h"
#include "Engine/Prim.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Game/Effects.h"
#include "Game/Fire.h"
#include "Game/JeepSnake.h"
#include "Game/RoadFire.h"
#include "Game/SoundPlace.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"
#include "Sound/Voice.h"

/* A fire in a box around a matrix, with smoke above it. In the chase it goes back with the road. Game/Fire.c is nearly the same. */

enum { kFlames = 192, kPuffs = 32 };

typedef struct RoadFire {
    Actor mActor;                   /* 0x0000 */
    Prim* mPrim;                    /* 0x0030  the flames */
    Flame mFlames[kFlames];         /* 0x0034 */
    Matrix mMatrix;                 /* 0x1534 */
    Vec4 mMax;                      /* 0x1574  the box, seen from there */
    Vec4 mMin;                      /* 0x1584 */
    f32 mSize;                      /* 0x1594 */
    f32 x1598_;                     /* 0x1598  200, not read here */
    u8 x159c_[4];
    f32 mSpeed;                     /* 0x15A0 */
    s32 mFrames;                    /* 0x15A4  then it burns down */
    s32 mTime;                      /* 0x15A8 */
    Prim* mSmoke;                   /* 0x15AC */
    Vec4 mPuffs[kPuffs];            /* 0x15B0  their velocities */
    s32 mNextPuff;                  /* 0x17B0 */
    Vec4 mMiddle;                   /* 0x17B4 */
    f32 mReach;                     /* 0x17C4  0.5: flames begin anywhere in the box, less: nearer to mMin */
    s32 x17c8_;                     /* 0x17C8  random, 0 to 59; not read here */
    s32 mVoice;                     /* 0x17CC */
} RoadFire;
CHECK_SIZEOF(RoadFire, 0x17D0);
CHECK_OFFSETOF(RoadFire, mMatrix, 0x1534);
CHECK_OFFSETOF(RoadFire, mPuffs, 0x15B0);

#define PI 3.14159265f
#define PI_GAME 3.1415937f          /* the game has both */
#define COS(x) SinFolded(PI / 2.0f + (x))

/* A place in the box. */
#define BETWEEN(axis, half) \
    part = (half) * RandomBothWays() + (half); \
    at.axis = self->mMax.axis * part + self->mMin.axis * (1.0f - part)

/* 0: all flames are out. */
static s32 RoadFireBurn(RoadFire* self) {
    Angles* step;
    PrimSprite* sprite;
    PrimSprite* old;
    s32 i;
    Vec4* point;
    Vec4* before;
    Flame* flame;
    s32 fades;
    s32 gone;
    s32 buffer;
    Vec4 at;
    Vec4 low;

    if (JeepSnakeIsThere()) {
        step = JeepRoadStep();
    } else {
        step = NULL;
    }
    flame = self->mFlames;
    gone = 0;
    self->mPrim->mBuffer ^= 1;
    buffer = self->mPrim->mBuffer;
    point = self->mPrim->mPoints[buffer];
    before = self->mPrim->mPoints[1 - buffer];
    sprite = self->mPrim->mVertices[buffer];
    old = self->mPrim->mVertices[1 - buffer];
    fades = self->mTime % 4 == 0;
    for (i = 0; i < kFlames; i++) {
        if (old->a > 0x50) {
            f32 across;

            PSVEC4Add(before, flame, point);
            if (step != NULL) {
                point->x += step->x;
                point->y += step->y;
                point->z += step->z;
            }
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
                flame->mVelocity.y += 2.0f * (0.3f * self->mReach);
                if (fades) {
                    sprite->a = old->a - 1;
                } else {
                    sprite->a = old->a;
                }
            } else {
                flame->mSize *= 0.5f;
                flame->mVelocity.y += 2.0f * (0.1f * self->mReach);
                sprite->a = old->a - 1;
            }
        } else if (i > self->mTime - self->mFrames) {
            f32 part;
            f32 across;

            BETWEEN(x, self->mReach);
            BETWEEN(y, self->mReach);
            BETWEEN(z, self->mReach);
            at.w = 1.0f;
            TransformSet(&self->mMatrix);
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
    TransformSet(&self->mMatrix);
    TransformPoints(&at, &self->mMiddle, 1);
    if (self->mTime > self->mFrames && self->mSize > 100.0f) {
        if (self->mReach > 0.25f) {
            self->mReach -= 0.002f;
        }
        self->mSpeed *= 0.99f;
        self->mSize *= 0.99f;
    }
    return gone < kFlames;
}

static f32 sPuffRise = 50.0f;
static f32 sPuffRiseSpread = 12.5f;

/* A new puff of smoke somewhere in the box. */
#define PUFF(rise, spread)                                                             \
    newPoint = &self->mSmoke->mPoints[buffer][self->mNextPuff];                        \
    newSprite = &((PrimSprite*)self->mSmoke->mVertices[buffer])[self->mNextPuff];      \
    newVelocity = &self->mPuffs[self->mNextPuff];                                      \
    BETWEEN(x, 0.5f);                                                                  \
    BETWEEN(y, 0.5f);                                                                  \
    BETWEEN(z, 0.5f);                                                                  \
    at.w = 1.0f;                                                                       \
    TransformSet(&self->mMatrix);                                                      \
    TransformPoints(&at, newPoint, 1);                                                 \
    newVelocity->y = (spread) * RandomBothWays() + (rise);                             \
    newVelocity->x += 0.2f * newVelocity->y * RandomBothWays();                        \
    newVelocity->z += 0.2f * newVelocity->y * RandomBothWays();                        \
    newSprite->a = (Random() & 0xF) + 0x20

/* 0: all of it is gone. */
static s32 RoadFireSmoke(RoadFire* self) {
    Vec4* newVelocity;
    Vec4* newPoint;
    PrimSprite* newSprite;
    Angles* step;
    s32 buffer;
    PrimSprite* sprite;
    PrimSprite* old;
    s32 i;
    Vec4* point;
    Vec4* before;
    Vec4* velocity;
    s32 gone;
    Vec4 at;
    f32 part;

    if (JeepSnakeIsThere()) {
        step = JeepRoadStep();
    } else {
        step = NULL;
    }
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
            if (step != NULL) {
                point->x += step->x;
                point->y += step->y;
                point->z += step->z;
            }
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
        if (self->mTime % 2 != 0) {
            PUFF(sPuffRise, sPuffRiseSpread);
        }
    } else if (self->mTime < self->mFrames + 120) {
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

static s32 sPassed = 1;             /* what happens to a fire that has gone by. 0: skips some time, 1: burns down, 2: likewise, later */

static void RoadFireUpdate(RoadFire* self) {
    s32 burns, smokes;

    if (JeepSnakeIsThere()) {
        Angles* step = JeepRoadStep();

        self->mMatrix.mRow[3].x += step->x;
        self->mMatrix.mRow[3].y += step->y;
        self->mMatrix.mRow[3].z += step->z;
        if (self->mMatrix.mRow[3].z > 4000.0f) {
            if (sPassed == 0) {
                self->mTime = self->mFrames * 2;
            } else if (sPassed == 1) {
                self->mFrames = 0;
            } else if (sPassed == 2) {
                self->mFrames = self->mTime;
            }
        }
    }
    burns = RoadFireBurn(self);
    smokes = RoadFireSmoke(self);
    if (!burns && !smokes) {
        ActorEnd(self);
    } else {
        self->mTime++;
    }
    if (fn_80051BB0(self->mVoice, 0, 0)) {
        fn_7F176740(self->mVoice, 0, &self->mMatrix.mRow[3], 3, 100);
    } else {
        self->mVoice = SoundStartAt(0x86D, &self->mMatrix.mRow[3], 1, 0x2C, 0);
    }
}

static void RoadFireEnd(RoadFire* self) {
    if (self->mPrim != NULL) {
        self->mPrim = fn_7F1C6BB4(self->mPrim);
    }
    if (self->mSmoke != NULL) {
        self->mSmoke = fn_7F1C6BB4(self->mSmoke);
    }
    if (fn_80051BB0(self->mVoice, 0, 0)) {
        fn_80050B54(self->mVoice, 5);
        self->mVoice = 0;
    }
}

/* The picture as it is, turned by half, upside down or mirrored. */
#define TURN_PICTURE(sprite, way) \
    switch (way) {                \
    case 0:                       \
        sprite->u0 = 0;           \
        sprite->v0 = 0;           \
        sprite->u1 = 0x1000;      \
        sprite->v1 = 0x1000;      \
        break;                    \
    case 1:                       \
        sprite->u0 = 0x1000;      \
        sprite->v0 = 0x1000;      \
        sprite->u1 = 0;           \
        sprite->v1 = 0;           \
        break;                    \
    case 2:                       \
        sprite->u0 = 0;           \
        sprite->v0 = 0x1000;      \
        sprite->u1 = 0x1000;      \
        sprite->v1 = 0;           \
        break;                    \
    case 3:                       \
        sprite->u0 = 0x1000;      \
        sprite->v0 = 0;           \
        sprite->u1 = 0;           \
        sprite->v1 = 0x1000;      \
        break;                    \
    }

static s32 RoadFireMakeFlames(RoadFire* self) {
    PrimSprite* sprite;
    s32 i;
    Prim* prim;
    Texture* texture;
    Vec4* point;
    Flame* flame;

    prim = self->mPrim = PrimNew(0xA0005, 12, 16, 0);
    if (prim == NULL) {
        return 0;
    }
    texture = TextureFind(NameHash("blood_2bw_msk"));
    prim->mPriority = 0;
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    point = prim->mPoints[0];
    sprite = prim->mVertices[0];
    flame = self->mFlames;
    for (i = 0; i < kFlames; i++) {
        *point = lbl_7F493220;
        TURN_PICTURE(sprite, Random() & 3)
        sprite->r = 0x48;
        sprite->g = (u32)Random() % 24 + 24;
        sprite->b = 0x10;
        sprite->a = (Random() & 0x1F) + 0x20;
        flame->mSize = self->mSize * (0.5f * RandomBothWays() + 1.0f);
        flame->mAngle = 2.0f * PI_GAME * RandomBothWays();
        flame->mTurn = 0.1f * PI_GAME * RandomBothWays();
        sprite->mWidth = flame->mSize * COS(flame->mAngle);
        sprite->mHeight = flame->mSize * SinFolded(flame->mAngle);
        flame->mVelocity = lbl_7F493220;
        flame->mVelocity.x = 100.0f * RandomBothWays();
        flame->mVelocity.y = 150.0f * RandomBothWays() + 200.0f;
        flame->mVelocity.z = 100.0f * RandomBothWays();
        point++;
        sprite++;
        flame++;
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], kFlames * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], kFlames * sizeof(PrimSprite));
    prim->mFlags |= 0xE000;
    return 1;
}

static s32 RoadFireMakeSmoke(RoadFire* self) {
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
    for (i = 0; i < kPuffs; i++) {
        *point = lbl_7F493220;
        TURN_PICTURE(sprite, i % 4)
        sprite->r = 0x80;
        sprite->g = 0x80;
        sprite->b = 0x80;
        sprite->a = 0;
        sprite->mWidth = self->mSize;
        sprite->mHeight = self->mSize;
        *velocity = lbl_7F493220;
        point++;
        sprite++;
        velocity++;
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], kPuffs * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], kPuffs * sizeof(PrimSprite));
    prim->mFlags |= 0xE000;
    return 1;
}

static s32 RoadFireInit(RoadFire* self, Matrix* matrix, s32 frames) {
    s32 scale = 1;

    self->mMatrix = *matrix;
    if (JeepSnakeIsThere() && JeepSnakeScale()->x == 1.0f) {
        scale = 2;
    }
    self->mMax.x = 250.0f * scale;
    self->mMax.y = 0.0f;
    self->mMax.z = 250.0f * scale;
    self->mMin.x = -250.0f * scale;
    self->mMin.y = 0.0f;
    self->mMin.z = -250.0f * scale;
    self->mSize = 300.0f * scale;
    self->x1598_ = 200.0f * scale;
    self->mSpeed = 10.0f * scale;
    self->mReach = 0.5f;
    self->mFrames = frames;
    self->mTime = 0;
    self->x17c8_ = (u32)Random() % 60;
    self->mNextPuff = 0;
    self->mVoice = 0;
    if (!RoadFireMakeFlames(self)) {
        return -1;
    }
    if (!RoadFireMakeSmoke(self)) {
        return -1;
    }
    return 0;
}

void* NewRoadFire(Matrix* matrix) {
    RoadFire* self = ActorNew(9, kActorNoLowMemory, sizeof(RoadFire), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)RoadFireUpdate, (ActorFunc)RoadFireEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (RoadFireInit(self, matrix, 150) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

void* NewRoadFireFor(Matrix* matrix, s32 frames) {
    RoadFire* self = ActorNew(9, kActorNoLowMemory, sizeof(RoadFire), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)RoadFireUpdate, (ActorFunc)RoadFireEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (RoadFireInit(self, matrix, frames) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
