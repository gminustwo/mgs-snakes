#include "Engine/Actor.h"
#include "Engine/GameState.h"
#include "Engine/Matrix.h"
#include "Engine/NameHash.h"
#include "Engine/Prim.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/BloodPool.h"
#include "Game/Control.h"
#include "Game/DropStream.h"
#include "Game/GameTask.h"
#include "Game/LensBubbles.h"
#include "Game/SmokePlume.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"
#include "Game/Target.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* A stream of drops from a body, a guard who relieves himself (a guess): 1024 drops that fall, splash on the ground or on Snake below, and
   steam. It notices where it hits Snake, who is hurt by it, and when he lies near the puddle. */

enum { kDrops = 1024, kNewDrops = 16, kTargetParts = 11, kPartGroups = 4 };
enum { kBelowParts = 6, kBelowPartsLow = 11 };      /* of sSizes: the part that is another one while Snake has the status 0x4000 */

typedef struct DropStream {
    Actor mActor;                   /* 0x0000 */
    Prim* mDrops;                   /* 0x0030 */
    Prim* mShine;                   /* 0x0034  the same drops, drawn once more in another way */
    Prim* mGlint;                   /* 0x0038  one light on a drop chosen anew each frame */
    Body* mBody;                    /* 0x003C */
    Vec4 mLastPlace;                /* 0x0040  where the part was in the frame before */
    s32 mPart;                      /* 0x0050  the part of the body it comes from */
    Vec4 mVelocity[kDrops];         /* 0x0054 */
    s32 mLanded[kDrops];            /* 0x4054 */
    s32 mNext;                      /* 0x5054  the oldest drop */
    s32 mNewest;                    /* 0x5058  the first of those made last */
    f32 mStrength;                  /* 0x505C */
    Angles mTurn;                   /* 0x5060 */
    Vec4 mLastWay;                  /* 0x5068 */
    Vec4 mDrift;                    /* 0x5078  follows the part's steps */
    s32 mPhase;                     /* 0x5088  of the end: 0, 1, 2 */
    s32 mTime;                      /* 0x508C */
    s32 mIsOff;                     /* 0x5090 */
    s32* mState;                    /* 0x5094  the owner's: 0 off, 1 on, 4 ends */
    s32 mLastState;                 /* 0x5098 */
    s32 mKind;                      /* 0x509C  2: another part, and the ground is at 0 */
    f32 mWobbleTo;                  /* 0x50A0 */
    f32 mWobble;                    /* 0x50A4 */
    s32 mWobbleTime;                /* 0x50A8 */
    s32 mIsNear;                    /* 0x50AC  Snake has been told that he is near the puddle */
    s32 mSteamTime;                 /* 0x50B0 */
    s32 mHitsGround;                /* 0x50B4 */
    SmokePlume* mSteam;             /* 0x50B8 */
    u8 x50bc_[4];
    Target mSnake;                  /* 0x50C0  a box around him */
    Target mParts[kTargetParts];    /* 0x5180  and his parts */
    Target mLine;                   /* 0x59C0  the stream, from mFrom to mTo */
    TargetDamage mDamage;           /* 0x5A80 */
    Vec4 mFrom;                     /* 0x5AA0 */
    s32 mHasFrom;                   /* 0x5AB0 */
    s32 mHasTo;                     /* 0x5AB4 */
    const Vec4* mAt;                /* 0x5AB8  not used here */
    s32 mSoundTime;                 /* 0x5ABC */
    Vec4 mTo;                       /* 0x5AC0 */
    PrimSprite mShineSprites[2][kDrops];    /* 0x5AD0 */
} DropStream;
CHECK_OFFSETOF(DropStream, mTurn, 0x5060);
CHECK_OFFSETOF(DropStream, mSnake, 0x50C0);
CHECK_OFFSETOF(DropStream, mTo, 0x5AC0);
CHECK_SIZEOF(DropStream, 0xDAD0);


static Vec4 sSnakeSize = {500.0f, 1000.0f, 500.0f, 0.0f};
static s32 sPartCounts[kPartGroups] = {1, 5, 1, 4};
static s32 sParts[kTargetParts] = {12, 4, 5, 8, 9, 2, 0, 13, 14, 17, 18};
static Vec4 sOffsets[kTargetParts + 1] = {
    {0.0f, 0.0f, 10.0f},
    {-30.0f, -130.0f, -10.0f}, {0.0f, -130.0f, 0.0f}, {30.0f, -130.0f, -10.0f}, {0.0f, -130.0f, 0.0f}, {0.0f, 100.0f, 0.0f},
    {0.0f, 0.0f, 0.0f},
    {-10.0f, -200.0f, -10.0f}, {20.0f, -250.0f, -20.0f}, {-10.0f, -200.0f, -10.0f}, {-20.0f, -250.0f, -20.0f},
    {0.0f, 190.0f, 300.0f}
};
static Vec4 sSizes[kTargetParts + 1] = {
    {90.0f, 120.0f, 90.0f},
    {45.0f, 150.0f, 65.0f}, {75.0f, 150.0f, 75.0f}, {40.0f, 150.0f, 65.0f}, {75.0f, 150.0f, 75.0f}, {150.0f, 120.0f, 100.0f},
    {120.0f, 160.0f, 80.0f},
    {65.0f, 200.0f, 90.0f}, {60.0f, 260.0f, 60.0f}, {65.0f, 200.0f, 90.0f}, {60.0f, 260.0f, 60.0f},
    {350.0f, 400.0f, 450.0f}
};
static Vec4 sPush = {0.0f, -1.0f, 0.0f, 1.0f};

static void DropStreamPlaceTargets(DropStream* self) {
    Matrix matrix;
    s32 i;
    Target* target;
    s32* part;

    part = sParts;
    target = self->mParts;
    TransformMake(&gSnakeControl->mPosition, &gSnakeControl->mRotation);
    TransformGet2(&matrix);
    TargetSetMatrix(&self->mSnake, &matrix, gCurrentMap);
    for (i = 0; i < kTargetParts; i++, target++, part++) {
        TargetSetMatrix(target, &SnakeActorPtr->mObject->mParts[*part].mMatrix, gCurrentMap);
    }
    if (SnakeStatus(0x4000, 0)) {
        self->mParts[kBelowParts].mSize = sSizes[kBelowPartsLow];
        self->mParts[kBelowParts].mOffset = sOffsets[kBelowPartsLow];
    } else {
        self->mParts[kBelowParts].mSize = sSizes[kBelowParts];
        self->mParts[kBelowParts].mOffset = sOffsets[kBelowParts];
    }
    if (self->mHasFrom && self->mHasTo) {
        TargetSetLine(&self->mLine, &self->mFrom, &self->mTo, gTextureSet);
        TargetAdd(&self->mLine);
    }
}

static void DropStreamUpdate(DropStream* self) {
    Matrix turned;
    Matrix place;
    Vec4 at;
    Vec4 moved;
    Vec4 push;
    Vec4 rings;
    s32 chosen;
    s32 gone;
    s32 i;
    Vec4* point;
    Vec4* before;
    PrimSprite* sprite;
    PrimSprite* old;
    Vec4* velocity;
    PrimSprite* shine;
    Vec4* glint;
    PrimSprite* glintSprite;
    s32 quarter;
    Vec4* hit;
    s32 isWet;
    Vec4* first;
    s32 lands;
    Vec4* points;
    PrimSprite* sprites;
    s32 k;
    Vec4* now;
    s32 buffer;

    PrimUseTexture(self->mDrops, self->mBody->mTextureSet);
    PrimUseTexture(self->mShine, self->mBody->mTextureSet);
    PrimUseTexture(self->mGlint, self->mBody->mTextureSet);
    PSMTX44Copy(&kIdentityMatrix, &self->mShine->mMatrix);
    velocity = self->mVelocity;
    gone = 0;
    self->mShine->mMatrix.mRow[0].w = 10.0f;        /* so in the game; it moves nothing */
    self->mDrops->mBuffer ^= 1;
    self->mShine->mBuffer ^= 1;
    self->mGlint->mBuffer ^= 1;
    buffer = self->mDrops->mBuffer;
    point = self->mDrops->mPoints[buffer];
    before = self->mDrops->mPoints[1 - buffer];
    sprite = self->mDrops->mVertices[buffer];
    old = self->mDrops->mVertices[1 - buffer];
    glint = self->mGlint->mPoints[self->mGlint->mBuffer];
    glintSprite = self->mGlint->mVertices[self->mGlint->mBuffer];
    shine = self->mShine->mVertices[self->mShine->mBuffer];
    chosen = Random() & (kDrops - 1);
    self->mHasFrom = 0;
    hit = NULL;
    first = NULL;
    isWet = 0;
    lands = 0;
    self->mHasTo = 0;
    for (i = 0; i < kTargetParts; i++) {
        if (self->mParts[i].mHit & 1) {
            self->mParts[i].mHit &= ~1LL;
            hit = &self->mLine.x80_;
            isWet = 1;
            gState->x138_ |= 0x200;
        }
    }
    if (self->mLastState == 0 && (*self->mState & 1)) {
        self->mStrength = 20.0f;
        self->mIsOff = 0;
        self->mPhase = 0;
    }
    self->mLastState = *self->mState;
    switch (*self->mState) {
    case 0:
        self->mStrength = 0.0f;
        break;
    case 1:
    case 2:
        if (self->mStrength > 16.0f) {
            self->mStrength *= 0.996f;
        }
        break;
    case 3:
        break;
    case 4:
        switch (self->mPhase) {
        case 0:
            self->mStrength *= 0.8f;
            if (self->mStrength <= 8.0f) {
                self->mStrength = 12.8f;
                self->mPhase = 1;
            }
            break;
        case 1:
            self->mStrength *= 0.7f;
            if (self->mStrength <= 9.0f) {
                self->mStrength = 0.0f;
                self->mPhase = 2;
            }
            break;
        case 2:
            break;
        }
        break;
    }
    if (--self->mWobbleTime == 0) {
        self->mWobbleTo = 0.1f * RandomBothWays();
        self->mWobbleTime = (u32)Random() % 14 + 8;
    }
    self->mWobble = 0.92f * self->mWobble + 0.08f * self->mWobbleTo;
    PSVEC4Scale(&self->mBody->mObject->mParts[self->mPart].mMatrix.mRow[0], &push, self->mWobble);
    quarter = self->mTime % 4;
    if (self->mIsOff) {
        self->mDrops->mFlags |= 0x3000;
        self->mShine->mFlags |= 0x3000;
        self->mGlint->mFlags |= 0x3000;
    } else {
        self->mDrops->mFlags &= ~0x3000;
        self->mShine->mFlags &= ~0x3000;
        self->mGlint->mFlags &= ~0x3000;
        for (i = 0; i < kDrops; i++) {
            PSVEC4Add(before, velocity, point);
            velocity->x *= 0.99f;
            velocity->y -= 1.0f;
            velocity->z *= 0.99f;
            PSVEC4Add(velocity, &push, velocity);
            if (!self->mHasFrom && before->y > 3000.0f && point->y <= 3000.0f) {
                self->mFrom = *point;
                self->mHasFrom = 1;
            }
            if (old->a != 0) {
                if (isWet && !self->mLanded[i] && before->y > hit->y && point->y <= hit->y) {
                    if (!self->mHasTo) {
                        self->mTo = *point;
                        self->mHasTo = 1;
                    }
                    velocity->x = 100.0f * RandomBothWays();
                    velocity->y = 50.0f + 40.0f * RandomBothWays();
                    velocity->z = 100.0f * RandomBothWays();
                    *point = *hit;
                    point->y += velocity->y;
                    sprite->mWidth = sprite->mHeight = (u32)Random() % 30 + 10;
                    sprite->a = (Random() & 7) + 16;
                    self->mLanded[i] = 1;
                } else if ((self->mKind == 2 && !self->mLanded[i] && point->y < 0.0f)
                           || (self->mKind != 2 && !self->mLanded[i] && point->y < 525.0f)) {
                    self->mHitsGround = 1;
                    self->mTo = *point;
                    if (!lands) {
                        first = point;
                        lands = 1;
                    }
                    velocity->x = 8.0f * RandomBothWays();
                    velocity->y = 8.0f * RandomBothWays() + 8.0f;
                    velocity->z = 8.0f * RandomBothWays();
                    point->y += velocity->y;
                    sprite->mWidth = sprite->mHeight = (Random() & 0xF) + 4;
                    sprite->a = (Random() & 7) + 6;
                    self->mLanded[i] = 1;
                } else {
                    if (self->mLanded[i] == 1) {
                        if (old->a != 0) {
                            sprite->a = old->a - 1;
                        } else {
                            sprite->a = 0;
                        }
                    } else {
                        sprite->a = old->a;
                    }
                    if (quarter == 0) {
                        sprite->mWidth = old->mWidth + 1;
                        sprite->mHeight = old->mHeight + 1;
                    } else if (quarter == 1) {
                        sprite->mWidth = old->mWidth;
                        sprite->mHeight = old->mHeight;
                    }
                }
            } else {
                sprite->a = 0;
                gone++;
            }
            if (i == chosen) {
                if (sprite->a != 0 && !self->mLanded[i]) {
                    *glint = *point;
                    glintSprite->a = 0x80;
                } else {
                    glintSprite->a = 0;
                }
            }
            shine->a = sprite->a;
            shine->mWidth = sprite->mWidth;
            shine->mHeight = sprite->mHeight;
            point++;
            before++;
            old++;
            velocity++;
            sprite++;
            shine++;
        }
        points = self->mDrops->mPoints[buffer];
        sprites = self->mDrops->mVertices[buffer];
        self->mTurn.x = (u32)Random() % 40 - 20;
        self->mTurn.y = (u32)Random() % 40 - 20;
        self->mTurn.z = 0;
        if (self->mKind == 2) {
            if (*self->mState & 8) {
                self->mTurn.y = 0x400;
            } else {
                self->mTurn.y = 0xC00;
            }
        }
        TransformSet(&self->mBody->mObject->mParts[self->mPart].mMatrix);
        TransformTurn(&self->mTurn);
        TransformGet2(&turned);
        PSVEC4Subtract(&self->mBody->mObject->mParts[self->mPart].mMatrix.mRow[3], &self->mLastPlace, &moved);
        for (k = 0; k < kNewDrops; k++) {
            f32 speed;

            points[self->mNext] = lbl_7F493220;
            points[self->mNext].x = 5.0f * RandomBothWays();
            points[self->mNext].y = 5.0f * RandomBothWays();
            points[self->mNext].z = 5.0f * RandomBothWays();
            at = self->mBody->mObject->mParts[self->mPart].mMatrix.mRow[3];
            at.y -= 120.0f;
            PSVEC4Scale(&at, &at, (16 - k) / 16.0f);
            PSVEC4Add(&points[self->mNext], &at, &points[self->mNext]);
            PSVEC4Scale(&points[self->mNewest], &at, k / 16.0f);
            PSVEC4Add(&points[self->mNext], &at, &points[self->mNext]);
            self->mVelocity[self->mNext] = lbl_7F493220;
            PSVEC4Scale(&turned.mRow[0], &at, (u32)Random() % 3 ? 0.0f : 0.5f * (RandomBothWays() - 0.5f));
            PSVEC4Add(&self->mVelocity[self->mNext], &at, &self->mVelocity[self->mNext]);
            speed = (u32)Random() % 3 ? -1.0f * k / 16.0f : RandomBothWays() - 0.5f - k / 16.0f;
            at = lbl_7F493220;
            at.y = 1.0f;
            PSVEC4Scale(&at, &at, speed);
            PSVEC4Add(&self->mVelocity[self->mNext], &at, &self->mVelocity[self->mNext]);
            PSVEC4Scale(&turned.mRow[2], &at, self->mStrength * (1.0f - k / 16.0f));
            PSVEC4Add(&self->mVelocity[self->mNext], &at, &self->mVelocity[self->mNext]);
            PSVEC4Scale(&self->mLastWay, &at, self->mStrength * (k / 16.0f));
            PSVEC4Add(&self->mVelocity[self->mNext], &at, &self->mVelocity[self->mNext]);
            self->mDrift.x = 0.2f * self->mDrift.x + 0.8f * moved.x;
            self->mDrift.y = 0.2f * self->mDrift.y + 0.8f * moved.y;
            self->mDrift.z = 0.2f * self->mDrift.z + 0.8f * moved.z;
            PSVEC4Add(&self->mVelocity[self->mNext], &self->mDrift, &self->mVelocity[self->mNext]);
            if (self->mStrength <= 0.0f) {
                sprites[self->mNext].a = 0;
            } else if (self->mStrength < 13.0f) {
                if ((u32)Random() % (s32)(15.0f - self->mStrength) == 0) {
                    sprites[self->mNext].a = 4;
                } else {
                    sprites[self->mNext].a = 0;
                }
            } else {
                sprites[self->mNext].a = 4;
            }
            sprites[self->mNext].mWidth = 20;
            sprites[self->mNext].mHeight = 20;
            self->mLanded[self->mNext] = 0;
            self->mNext++;
        }
        if (self->mNext >= kDrops) {
            self->mNext = 0;
        }
        self->mNewest = self->mNext - kNewDrops;
        if (self->mNewest < 0) {
            self->mNewest += kDrops;
        }
        self->mLastWay = turned.mRow[2];
        if ((*self->mState == 4 || *self->mState == 0) && gone >= kDrops) {
            self->mIsOff = 1;
            *self->mState = 0;
            self->mSteamTime = 30.0f * Random01();
            self->mHitsGround = 0;
        }
        if (isWet) {
            if (self->mTime % 5 != 0) {
                PadMotor2Set(0, 0x7F);
            }
            if (self->mSoundTime == 0) {
                if (SnakeStatus(0x4000, 0)) {
                    SoundPlayAt(0x342, hit, 0);
                } else {
                    SoundPlayAt(0x33C, hit, 0);
                }
                self->mSoundTime = (u32)Random() % 9 + 6;
            } else {
                self->mSoundTime--;
            }
        } else if (lands) {
            if (self->mSoundTime == 0) {
                if (self->mKind == 2) {
                    rings.x = first->x;
                    rings.y = 5.0f;
                    rings.z = first->z;
                    fn_7F1E21D0(&rings, 200, 0, 0, 200.0f);
                } else {
                    SoundPlayAt(0x33F, first, 0);
                }
                self->mSoundTime = (u32)Random() % 9 + 6;
            } else {
                self->mSoundTime--;
            }
        } else {
            self->mSoundTime = 0;
        }
        if ((gSnakeStatus & 0x1030) && (gSnakeStatus & 1) && (SnakeActorPtr->mObject->mFlags & 0x1000)) {
            if (!self->mIsNear) {
                if (first != NULL) {
                    f32 x, z;

                    PSVEC4Subtract(&gSnakePosition, first, &at);
                    x = at.x * at.x;
                    z = at.z * at.z;
                    if (x + z < 2000.0f * 2000.0f) {
                        NewLensBubbles(120);
                        self->mIsNear = 1;
                    }
                }
            } else if (self->mTime % 3 == 0 && first != NULL) {
                f32 x, z;

                PSVEC4Subtract(&gSnakePosition, first, &at);
                x = at.x * at.x;
                z = at.z * at.z;
                if (x + z < 1000.0f * 1000.0f) {
                    NewLensBubbles(120);
                    self->mIsNear = 1;
                }
            }
        } else if (self->mIsNear == 1) {
            self->mIsNear = 0;
        }
        DropStreamPlaceTargets(self);
        if (self->mHitsGround == 1) {
            self->mSteamTime--;
            if (self->mSteamTime <= 0) {
                s32 life, blue, color;

                life = 60.0f * Random01() + 640.0f;
                blue = 30.0f * Random01() + 140.0f;
                color = (s8)(s32)(4.0f * Random01() + 6.0f) << 24 | (blue & 0xFF) << 16 | 0xAAAA;
                PSMTX44Identity(&place);
                place.mRow[3].x = self->mTo.x;
                if (self->mKind == 2) {
                    place.mRow[3].y = self->mTo.y;
                    place.mRow[3].z = self->mTo.z;
                } else {
                    place.mRow[3].y = 140.0f + self->mTo.y;
                    place.mRow[3].z = 40.0f + self->mTo.z + 300.0f * RandomBothWays();
                }
                self->mSteam = NewSmokePlumeSized(&place, life, color, 120, 120, 0, self->mBody->mTextureSet);
                ActorSend(self->mSteam, 0, 0);
                self->mSteamTime = 30.0f * Random01() + 30.0f;
            }
        }
    }
    now = &self->mBody->mObject->mParts[self->mPart].mMatrix.mRow[3];
    self->mLastPlace = *now;
    self->mTime++;
}

static void DropStreamEnd(DropStream* self) {
    if (self->mDrops != NULL) {
        self->mDrops = fn_7F1C6BB4(self->mDrops);
    }
    if (self->mShine != NULL) {
        self->mShine = fn_7F1C6BB4(self->mShine);
    }
    if (self->mGlint != NULL) {
        self->mGlint = fn_7F1C6BB4(self->mGlint);
    }
    TargetEnd(&self->mSnake);
    TargetEnd(&self->mLine);
}

static s32 DropStreamMakePrims(DropStream* self) {
    Prim* drops;
    Prim* shine;
    Prim* glint;
    Texture* texture;
    Vec4* point;
    Vec4* velocity;
    PrimSprite* sprite;
    PrimSprite* shineSprite;
    s32 i;

    drops = self->mDrops;
    shine = self->mShine;
    glint = self->mGlint;
    texture = TextureFind(NameHash("drop01_msk"));
    drops->mPriority = 0;
    PrimSetTexture(drops, texture);
    drops->mAlpha = 0x48;
    PrimSetBuffers(shine, drops->mPoints[0], drops->mPoints[1], self->mShineSprites[0], self->mShineSprites[1]);
    PrimSetTexture(shine, texture);
    shine->mAlpha = 0x42;
    velocity = self->mVelocity;
    point = drops->mPoints[0];
    sprite = drops->mVertices[0];
    shineSprite = self->mShineSprites[0];
    for (i = 0; i < kDrops; i++) {
        *point = lbl_7F493220;
        point++;
        sprite->u0 = 0;
        sprite->v0 = 0;
        sprite->u1 = 0x1000;
        sprite->v1 = 0x1000;
        sprite->r = 0x80;
        sprite->g = 0x80;
        sprite->b = 0x60;
        sprite->a = 0;
        sprite->mWidth = 20;
        sprite->mHeight = 20;
        sprite++;
        *velocity = lbl_7F493220;
        velocity++;
        self->mLanded[i] = 0;
        shineSprite->u0 = 0;
        shineSprite->v0 = 0;
        shineSprite->u1 = 0x1000;
        shineSprite->v1 = 0x1000;
        shineSprite->r = 0x20;
        shineSprite->g = 0x20;
        shineSprite->b = 0x18;
        shineSprite->a = 0;
        shineSprite->mWidth = 20;
        shineSprite->mHeight = 20;
        shineSprite++;
    }
    memcpy(drops->mPoints[1], drops->mPoints[0], kDrops * sizeof(Vec4));
    memcpy(drops->mVertices[1], drops->mVertices[0], kDrops * sizeof(PrimSprite));
    memcpy(self->mShineSprites[1], self->mShineSprites[0], kDrops * sizeof(PrimSprite));
    drops->mFlags |= 0xE000;
    shine->mFlags |= 0xE000;
    glint->mPriority = 0;
    PrimSetTexture(self->mGlint, TextureFind(NameHash("light05_msk")));
    self->mGlint->mAlpha = 0x48;
    point = self->mGlint->mPoints[0];
    sprite = self->mGlint->mVertices[0];
    *point = lbl_7F493220;
    sprite->u0 = 0;
    sprite->v0 = 0;
    sprite->u1 = 0x1000;
    sprite->v1 = 0x1000;
    sprite->r = 0x80;
    sprite->g = 0x80;
    sprite->b = 0x60;
    sprite->a = 0x80;
    sprite->mWidth = 30;
    sprite->mHeight = 30;
    memcpy(glint->mPoints[1], glint->mPoints[0], sizeof(Vec4));
    memcpy(glint->mVertices[1], glint->mVertices[0], sizeof(PrimSprite));
    glint->mFlags |= 0xE000;
    return 1;
}

#define kNameStream 0x21AC1

static void DropStreamInitTargets(DropStream* self) {
    Target* snake;
    s32 k, i;
    Target* target;
    Target* first;
    Target* line;
    s32 n;

    snake = &self->mSnake;
    TargetInit(snake, 0x2444011, 0, 2, &sSnakeSize, &lbl_7F493220);
    TargetSetKind(snake, 0);
    TargetSetName(snake, kNameStream);
    TargetAdd(snake);
    target = self->mParts;
    n = 0;
    for (i = 0; i < kPartGroups; i++) {
        first = target;
        for (k = 0; k < sPartCounts[i]; k++) {
            TargetInit(target, 0x2404011, 0, 2, &sSizes[n], &sOffsets[n]);
            TargetSetKind(target, 0);
            TargetSetName(target, kNameStream);
            target++;
            n++;
        }
        TargetAddParts(snake, first, k, i);
    }
    line = &self->mLine;
    TargetInit(line, 0x1450011, 0, 2, &lbl_7F493220, &lbl_7F493220);
    TargetSetKind(line, 1);
    TargetSetDamage(line, &self->mDamage, 3, 0xFF, 0, 0, &sPush);
    TargetSetName(line, kNameStream);
    TargetSetLine(line, &lbl_7F493220, &lbl_7F493220, gTextureSet);
}

static s32 DropStreamInit(DropStream* self, Body* body, const Vec4* at, s32* state, s32 kind) {
    self->mBody = body;
    self->mState = state;
    self->mKind = kind;
    self->mAt = at;
    self->mNext = 0;
    self->mNewest = 0;
    self->mStrength = 0.0f;
    self->mPhase = 0;
    self->mTime = 0;
    self->mIsOff = 1;
    self->mLastState = 0;
    self->mTurn.x = 0;
    self->mTurn.z = 0;
    self->mTurn.y = 0;
    self->mLastWay = lbl_7F493220;
    self->mPart = 0;
    if (kind == 2) {
        self->mPart = 2;
    }
    self->mWobble = 0.0f;
    self->mWobbleTo = 0.0f;
    self->mWobbleTime = 30;
    self->mSoundTime = 0;
    self->mIsNear = 0;
    self->mDrops = PrimNew(0xB0004, 16, 64, 0);
    if (self->mDrops == NULL) {
        return -1;
    }
    self->mShine = PrimNew(0xB0104, 16, 64, 0);
    if (self->mShine == NULL) {
        return -1;
    }
    self->mGlint = PrimNew(0xB0004, 1, 1, 0);
    if (self->mGlint == NULL) {
        return -1;
    }
    DropStreamMakePrims(self);
    DropStreamInitTargets(self);
    self->mSteamTime = 30.0f * Random01();
    self->mHitsGround = 0;
    return 0;
}

void* fn_7F18578C(Body* body, const Vec4* at, s32* state, s32 kind) {
    DropStream* self = ActorNew(9, kActorNoLowMemory, sizeof(DropStream), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)DropStreamUpdate, (ActorFunc)DropStreamEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (DropStreamInit(self, body, at, state, kind) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
