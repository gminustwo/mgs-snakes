#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Matrix.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Prim.h"
#include "Engine/System.h"
#include "Game/BodyFlames.h"
#include "Game/PairMath.h"
#include "Game/PairSine.h"
#include "Runtime/Stdio.h"
#include "Runtime/String.h"

/* Game/BodyFlames.h. The sprites are a ring: the next one takes the place of the oldest. */

#ifndef __MWERKS__
#define fmaf __builtin_fmaf
#endif

enum { kPictures = 30 };            /* of the flame, one after the other: eight in a row, four rows */

enum { kFlamesNone, kFlamesSpread, kFlamesBurn, kFlamesStop };

enum { kFlamesHidden = 1 };         /* mFlags */

typedef struct FlameKind {
    f32 mRedLow, mRedHigh;          /* 0x00  between which the numbers are */
    f32 mGreenLow, mGreenHigh;      /* 0x08 */
    f32 mBlueLow, mBlueHigh;        /* 0x10 */
    f32 mAlphaLow, mAlphaHigh;      /* 0x18 */
    f32 mWidthLow, mWidthHigh;      /* 0x20 */
    f32 mHeightLow, mHeightHigh;    /* 0x28 */
    f32 mRate;                      /* 0x30  new ones a frame */
    f32 mLife;                      /* 0x34 */
    s32 mGroups;                    /* 0x38  the prim's pieces */
} FlameKind;
CHECK_SIZEOF(FlameKind, 0x3C);

typedef struct BodyFlames {
    Actor mActor;                   /* 0x00 */
    Prim* mPrim;                    /* 0x30 */
    Body* mBody;                    /* 0x34 */
    s32 mNext;                      /* 0x38  the oldest sprite */
    f32 mDue;                       /* 0x3C  sprites that should be made */
    s32 mPhase;                     /* 0x40 */
    s32 mFlags;                     /* 0x44 */
    f32 mReach;                     /* 0x48  how far from part 2 it burns */
    f32 mSpeed;                     /* 0x4C  how fast that grows */
    FlameKind mKind;                /* 0x50 */
    f32* mPictures;                 /* 0x8C  which picture each sprite of a group shows */
} BodyFlames;
CHECK_SIZEOF(BodyFlames, 0x90);

/* how many sprites a group has */
#define GROUP_SIZE(self) \
    (((self)->mKind.mGroups + (s32)((self)->mKind.mRate * (self)->mKind.mLife / 6.0f) - 1) / (self)->mKind.mGroups)

#define BETWEEN(low, high) ((low) + ((high) - (low)) * PairRandom01())

/* how far apart two points are */
static f32 PointsDistance(const register Vec4* a, const register Vec4* b) {
#ifdef __MWERKS__
    register f32 half = 0.5f, three = 3.0f;

    asm {
        psq_l f1, 0(a), 0, 0
        psq_l f2, 0(b), 0, 0
        psq_l f0, 8(a), 1, 0
        ps_sub f1, f1, f2
        psq_l f2, 8(b), 1, 0
        ps_sub f0, f0, f2
        ps_mul f1, f1, f1
        ps_sum0 f1, f1, f1, f1
        ps_madd f1, f0, f0, f1
        frsqrte f0, f1
        fmuls f2, f0, f0
        fmuls f0, f0, half
        fnmsubs f2, f1, f2, three
        fmuls f0, f0, f2
        fmuls f1, f1, f0
    }
#else
    f32 x = a->x - b->x, y = a->y - b->y, z = a->z - b->z;
    f32 square = fmaf(z, z, x * x + y * y);
    f32 root = __builtin_ppc_frsqrte(square);
    f32 part = -fmaf(square, root * root, -3.0f);

    return square * (root * 0.5f * part);
#endif
}

/* The limbs: from one part of the body to another. */
typedef struct Limb {
    s32 mFrom, mTo;
} Limb;

enum { kLimbs = 20 };

static const Limb kLimbParts[kLimbs] = {
    {12, 11}, {11, 2}, {2, 3}, {3, 4}, {4, 5}, {5, 6}, {2, 7}, {7, 8}, {8, 9}, {9, 10},
    {2, 1}, {1, 0}, {0, 13}, {13, 14}, {14, 15}, {15, 16}, {0, 17}, {17, 18}, {18, 19}, {19, 20}
};

static f32 sShares[kLimbs];         /* of all limbs' length: each limb's and those before it */

/* Each limb gets a share of the flames as large as it is long. */
static void MakeShares(ObjectPart* parts) {
    f32 lengths[kLimbs];
    f32 sum = 0.0f;
    s32 i;

    for (i = 0; i < kLimbs; i++) {
        lengths[i] = PointsDistance(&parts[kLimbParts[i].mFrom].mMatrix.mRow[3], &parts[kLimbParts[i].mTo].mMatrix.mRow[3]);
        sum += lengths[i];
    }
    for (i = 0; i < kLimbs; i++) {
        sShares[i] = lengths[i] / sum;
    }
    for (i = 1; i < kLimbs; i++) {
        sShares[i] += sShares[i - 1];
    }
}

/* the limb whose share a number from 0 to 1 is in */
static s32 FindShare(s32 low, s32 high, f32 at) {
    s32 middle;

    if (low == high) {
        return low;
    }
    middle = (low + high) / 2;
    if (sShares[middle] < at) {
        return high - middle <= 1 ? high : FindShare(middle, high, at);
    }
    return FindShare(low, middle, at);
}

static s32 RandomLimb(void) {
    return FindShare(0, kLimbs - 1, PairRandom01());
}

static void PointBetween(register Vec4* to, const register Vec4* from, const register Vec4* goal, register f32 part);

static void BodyFlamesUpdate(BodyFlames* self) {
    ObjectPart* parts = self->mBody->mObject->mParts;
    Prim* prim = self->mPrim;
    Matrix matrix;
    Vec4 away;
    Vec4* place;
    Vec4* point;
    PrimSprite* sprite;
    s32 limb, i, count, fresh, age, row, column;
    f32 picture, alpha;

    if ((self->mFlags & kFlamesHidden) || self->mPhase == kFlamesNone) {
        if (prim != NULL) {
            prim->mFlags |= kPrimHidden;
        }
        return;
    }
    prim->mBuffer ^= 1;
    prim->mFlags &= ~kPrimHidden;
    /* a bit nearer to the camera than the body */
    matrix = kIdentity;
    place = &matrix.mRow[3];
    PairSubtract(place, &gChannels[0].mCamera.mRow[3], &parts[0].mMatrix.mRow[3]);
    VecNormalize(place, place);
    PairScale(place, place, 180.0f);
    matrix.mRow[3].w = 1.0f;
    PairTranspose(&prim->mMatrix, &matrix);
    memcpy(prim->mPoints[prim->mBuffer], prim->mPoints[1 - prim->mBuffer], self->mKind.mGroups * sizeof(Vec4) * GROUP_SIZE(self));

    self->mDue += self->mKind.mRate * lbl_7F47E5D0;
    while (1.0f <= self->mDue) {
        limb = RandomLimb();
        point = &prim->mPoints[prim->mBuffer][self->mNext];
        PointBetween(point, &parts[kLimbParts[limb].mFrom].mMatrix.mRow[3], &parts[kLimbParts[limb].mTo].mMatrix.mRow[3], PairRandom01());
        if (limb >= 10 && limb <= 12) {
            PairRandomOnBall(&away, 300.0f);
        } else {
            PairRandomOnBall(&away, 60.0f);
        }
        PairAdd(point, point, &away);
        self->mDue -= 1.0f;
        if (self->mKind.mGroups * GROUP_SIZE(self) <= ++self->mNext) {
            self->mNext = 0;
        }
        if (self->mPhase == kFlamesStop) {
            memset(point, -1, sizeof(Vec4));        /* no number: it isn't seen */
        }
    }

    sprite = prim->mVertices[prim->mBuffer];
    for (i = 0; i < GROUP_SIZE(self); i++) {
        sprite->r = (s32)BETWEEN(self->mKind.mRedLow, self->mKind.mRedHigh);
        sprite->g = (s32)BETWEEN(self->mKind.mGreenLow, self->mKind.mGreenHigh);
        sprite->b = (s32)BETWEEN(self->mKind.mBlueLow, self->mKind.mBlueHigh);
        sprite->a = (s32)BETWEEN(self->mKind.mAlphaLow, self->mKind.mAlphaHigh);
        sprite->mWidth = (s32)BETWEEN(self->mKind.mWidthLow, self->mKind.mWidthHigh);
        sprite->mHeight = (s32)BETWEEN(self->mKind.mHeightLow, self->mKind.mHeightHigh);
        picture = self->mPictures[i];
        row = picture / 8.0f;
        column = picture - row * 8;
        sprite->u0 = (s32)(4096.0f * (column / 8.0f));
        sprite->v0 = (s32)(4096.0f * (row / 4.0f));
        sprite->u1 = (s32)(4096.0f * ((column + 1) / 8.0f));
        sprite->v1 = (s32)(4096.0f * ((row + 1) / 4.0f));
        self->mPictures[i] += lbl_7F47E5D0 * BETWEEN(1.0f, 1.3f);
        if (30.0f <= self->mPictures[i]) {
            self->mPictures[i] -= 30.0f;
        }
        sprite++;
    }
    for (i = 1; i < self->mKind.mGroups; i++) {
        memcpy(sprite, prim->mVertices[prim->mBuffer], GROUP_SIZE(self) * sizeof(PrimSprite));
        sprite += GROUP_SIZE(self);
    }

    /* they come and go slowly, and rise */
    point = prim->mPoints[prim->mBuffer];
    sprite = prim->mVertices[prim->mBuffer];
    for (i = 0; i < self->mKind.mGroups * GROUP_SIZE(self); i++) {
        count = self->mKind.mGroups * GROUP_SIZE(self);
        fresh = 0.7f * count;
        age = i - self->mNext;
        if (i < self->mNext) {
            age = i + count - self->mNext;
        }
        if (age < fresh) {
            alpha = (f32)age / (f32)fresh;
        } else {
            alpha = 1.0f - (f32)(age - fresh) / (f32)(count - fresh);
        }
        if (self->mPhase == kFlamesSpread) {
            if (self->mReach < PointsDistance(point, &parts[2].mMatrix.mRow[3])) {
                alpha = 0.0f;
            }
        }
        sprite->a = (s32)(sprite->a * alpha);
        point->y += lbl_7F47E5D0 * BETWEEN(10.0f, 30.0f);
        sprite++;
        point++;
    }
    if (self->mPhase == kFlamesSpread) {
        self->mReach += self->mSpeed;
        if (2000.0f < self->mReach) {
            self->mPhase = kFlamesBurn;
        }
    }
}

/* so far from one point to another; the same as fn_7F1156C8 */
#ifdef __MWERKS__
static asm void PointBetween(register Vec4* to, const register Vec4* from, const register Vec4* goal, register f32 part) {
    nofralloc
    fmr f4, part
    psq_l f0, 0(from), 0, 0
    psq_l f1, 8(from), 0, 0
    psq_l f2, 0(goal), 0, 0
    ps_merge00 f4, f4, f4
    psq_l f3, 8(goal), 0, 0
    ps_nmsub f0, f0, f4, f0
    ps_nmsub f1, f1, f4, f1
    ps_madd f0, f2, f4, f0
    ps_madd f1, f3, f4, f1
    psq_st f0, 0(to), 0, 0
    psq_st f1, 8(to), 0, 0
    blr
}
#else
static void PointBetween(Vec4* to, const Vec4* from, const Vec4* goal, f32 part) {
    Vec4 v;

    v.x = fmaf(goal->x, part, -fmaf(from->x, part, -from->x));
    v.y = fmaf(goal->y, part, -fmaf(from->y, part, -from->y));
    v.z = fmaf(goal->z, part, -fmaf(from->z, part, -from->z));
    v.w = fmaf(goal->w, part, -fmaf(from->w, part, -from->w));
    *to = v;
}
#endif

static void BodyFlamesEnd(BodyFlames* self) {
    if (self->mPictures != NULL) {
        free(self->mPictures);
    }
    if (self->mPrim != NULL) {
        PrimDelete(self->mPrim);
    }
}

/* value: a list of numbers, the first isn't looked at */
static s32 BodyFlamesMessage(BodyFlames* self, s32 message, s32 value) {
    s32* words = (s32*)value;

    switch (message) {
    case kBodyFlamesSpread:
        self->mSpeed = 10000.0f / words[1];
        self->mPhase = kFlamesSpread;
        self->mFlags &= ~kFlamesHidden;
        break;
    case kBodyFlamesHide:
        self->mFlags |= kFlamesHidden;
        break;
    case kBodyFlamesShow:
        self->mFlags &= ~kFlamesHidden;
        break;
    case kBodyFlamesStop:
        self->mPhase = kFlamesStop;
        break;
    case kBodyFlamesColor:
        self->mKind.mRedLow = words[1];
        self->mKind.mGreenLow = words[2];
        self->mKind.mBlueLow = words[3];
        self->mKind.mAlphaLow = words[4] * 2;
        self->mKind.mRedHigh = words[5];
        self->mKind.mGreenHigh = words[6];
        self->mKind.mBlueHigh = words[7];
        self->mKind.mAlphaHigh = words[8] * 2;
        if (255.0f < self->mKind.mAlphaLow) {
            self->mKind.mAlphaLow = 255.0f;
        }
        if (255.0f < self->mKind.mAlphaHigh) {
            self->mKind.mAlphaHigh = 255.0f;
        }
        break;
    case kBodyFlamesSize:
        self->mKind.mWidthLow = words[1];
        self->mKind.mHeightLow = words[2];
        self->mKind.mWidthHigh = words[3];
        self->mKind.mHeightHigh = words[4];
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

static const FlameKind kFlames = {160.0f, 220.0f, 90.0f, 100.0f, 16.0f, 16.0f, 48.0f, 96.0f, 250.0f, 280.0f, 300.0f, 380.0f, 6.0f, 100.0f, 6};

static s32 BodyFlamesInit(BodyFlames* self, Body* body) {
    Texture* texture;
    Prim* prim;
    s32 i;

    self->mBody = body;
    self->mNext = 0;
    self->mDue = 0.0f;
    self->mPhase = kFlamesNone;
    self->mFlags = kFlamesHidden;
    self->mReach = 0.0f;
    memcpy(&self->mKind, &kFlames, sizeof(FlameKind));
    self->mPictures = NULL;
    texture = TextureFind(0xF7C767);
    prim = PrimNew(kPrimTextured | kPrimBlended | kPrimSprites, self->mKind.mGroups, GROUP_SIZE(self), 0);
    self->mPrim = prim;
    if (texture == NULL || prim == NULL) {
        return -1;
    }
    prim->mFlags |= 0xE000;
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    memset(prim->mPoints[0], -1, self->mKind.mGroups * sizeof(Vec4) * GROUP_SIZE(self));
    memset(prim->mPoints[1], -1, self->mKind.mGroups * sizeof(Vec4) * GROUP_SIZE(self));
    memset(prim->mVertices[0], 0, self->mKind.mGroups * sizeof(PrimSprite) * GROUP_SIZE(self));
    memset(prim->mVertices[1], 0, self->mKind.mGroups * sizeof(PrimSprite) * GROUP_SIZE(self));
    self->mPictures = malloc(GROUP_SIZE(self) * sizeof(f32));
    if (self->mPictures == NULL) {
        return -1;
    }
    for (i = 0; i < GROUP_SIZE(self); i++) {
        self->mPictures[i] = 30.0f * PairRandom01();
    }
    MakeShares(body->mObject->mParts);
    return 0;
}

void* NewBodyFlames(Body* body, f32 rate, f32 life) {
    BodyFlames* self = ActorNew(8, kActorNoLowMemory, sizeof(BodyFlames), 0);

    self->mKind.mRate = rate;       /* the game's mistake: before it looks whether there is an actor, */
    self->mKind.mLife = life;
    self->mKind.mGroups = rate;     /* and BodyFlamesInit sets them all again */
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)BodyFlamesUpdate, (ActorFunc)BodyFlamesEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (BodyFlamesInit(self, body) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)BodyFlamesMessage);
    }
    return self;
}
