#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Matrix.h"
#include "Engine/Prim.h"
#include "Engine/System.h"
#include "Game/PairMath.h"
#include "Game/PairSine.h"
#include "Game/Wisp.h"
#include "Runtime/String.h"

/* Game/Wisp.h. It moves as a worm does: the sprites draw apart, which pushes the front on, then close up again, which pulls the end after it.
   Where the front would leave the disc it turns until it points back to the middle. */

#define PI PAIR_PI

#ifndef __MWERKS__
#define fmaf __builtin_fmaf
#endif

enum { kSprites = 13 };

enum { kWispRests, kWispStretches, kWispShrinks };

enum {                              /* mFlags */
    kWispTurnsLeft = 1,             /* a guess: or right */
    kWispTurnsRight = 2,
    kWispTurned = 4,                /* it has turned and isn't back inside yet */
    kWispHidden = 8
};

/* One sprite of the string, in parts of its size. */
typedef struct WispShape {
    f32 mWidth, mHeight;            /* 0x00 */
    f32 mNear, mFar;                /* 0x08  from the one before, closed up and stretched */
    f32 mRise;                      /* 0x10  off the disc when it is stretched */
    s32 mKind;                      /* 0x14  which of two colors */
} WispShape;
CHECK_SIZEOF(WispShape, 0x18);

typedef struct WispPoint {
    Vec4 mPlace;                    /* 0x00 */
    PrimSprite mSprite;             /* 0x10 */
} WispPoint;
CHECK_SIZEOF(WispPoint, 0x20);

typedef struct Wisp {
    Actor mActor;                   /* 0x00 */
    Prim* mPrim;                    /* 0x30 */
    Matrix mMatrix;                 /* 0x34 */
    f32 mRadius;                    /* 0x74  of the disc */
    f32 mSize;                      /* 0x78 */
    f32 mShortest;                  /* 0x7C  how long it is, closed up */
    f32 mLength;                    /* 0x80  now */
    Vec4 mWay;                      /* 0x84 */
    Vec4 mPlace;                    /* 0x94  of its end, on the disc */
    s32 mPhase;                     /* 0xA4 */
    f32 mTime;                      /* 0xA8 */
    f32 mPhaseTime;                 /* 0xAC  how long the phase takes */
    s32 mFlags;                     /* 0xB0 */
    f32 mAngle;                     /* 0xB4  of mWay */
    WispPoint mPoints[kSprites];    /* 0xB8 */
} Wisp;
CHECK_SIZEOF(Wisp, 0x258);

/* how long a vector is */
static f32 VecSize(const register Vec4* v) {
#ifdef __MWERKS__
    register f32 root, z, part;
    register f32 half = 0.5f, three = 3.0f;
    register f32 xy;

    asm {
        psq_l xy, 0(v), 0, 0
        ps_mul xy, xy, xy
        psq_l z, 8(v), 1, 0
        ps_madd z, z, z, xy
        ps_sum0 z, z, z, xy
        frsqrte root, z
        fmuls part, root, root
        fmuls root, root, half
        fnmsubs part, z, part, three
        fmuls root, root, part
        fmuls root, root, z
    }
    return root;
#else
    f32 square = fmaf(v->z, v->z, v->x * v->x) + v->y * v->y;
    f32 root = __builtin_ppc_frsqrte(square);
    f32 part = -fmaf(square, root * root, -3.0f);

    return root * 0.5f * part * square;
#endif
}

/* the cosine of the angle between two vectors */
static f32 VecCosine(const register Vec4* a, const register Vec4* b) {
#ifdef __MWERKS__
    register f32 half = 0.5f, three = 3.0f;

    asm {
        psq_l f1, 0(a), 0, 0
        psq_l f2, 0(b), 0, 0
        ps_mul f4, f1, f1
        lfs f0, 8(a)
        ps_mul f5, f2, f2
        lfs f3, 8(b)
        ps_mul f1, f1, f2
        ps_madd f6, f0, f0, f4
        ps_madd f7, f3, f3, f5
        ps_madd f0, f0, f3, f1
        ps_sum0 f6, f6, f6, f4
        ps_sum0 f7, f7, f7, f5
        ps_sum0 f1, f0, f0, f1
        fmuls f4, f6, f7
        frsqrte f2, f4
        fmuls f3, f2, f2
        fmuls f5, f2, half
        fnmsubs f3, f3, f4, three
        fmul f2, f3, f5
        fmul f1, f1, f2
    }
#else
    f32 squareA = fmaf(a->z, a->z, a->x * a->x) + a->y * a->y;
    f32 squareB = fmaf(b->z, b->z, b->x * b->x) + b->y * b->y;
    f32 both = fmaf(a->z, b->z, a->x * b->x) + a->y * b->y;
    f32 square = squareA * squareB;
    f32 root = __builtin_ppc_frsqrte(square);
    f32 part = -fmaf(root * root, square, -3.0f);

    return both * ((f64)part * (root * 0.5f));
#endif
}

static const WispShape kShapes[kSprites] = {
    {0.1f, 0.1f, 0.0f, 0.0f, 0.0f, 0},
    {0.1f, 0.15f, 0.05f, 0.03f, 0.01f, 1},
    {0.13f, 0.15f, 0.05f, 0.03f, 0.01f, 0},
    {0.13f, 0.17f, 0.07f, 0.04f, 0.015f, 1},
    {0.15f, 0.2f, 0.06f, 0.04f, 0.02f, 0},
    {0.16f, 0.22f, 0.08f, 0.05f, 0.04f, 1},
    {0.2f, 0.27f, 0.09f, 0.05f, 0.07f, 0},
    {0.22f, 0.31f, 0.1f, 0.06f, 0.1f, 1},
    {0.24f, 0.35f, 0.11f, 0.06f, 0.09f, 0},
    {0.21f, 0.32f, 0.09f, 0.05f, 0.06f, 0},
    {0.18f, 0.26f, 0.08f, 0.04f, 0.03f, 0},
    {0.13f, 0.15f, 0.08f, 0.03f, 0.02f, 0},
    {0.09f, 0.09f, 0.05f, 0.02f, 0.0f, 0}
};

static void WispUpdate(Wisp* self) {
    s32 i;
    f32 part = self->mTime / self->mPhaseTime;
    Vec4* points;
    PrimSprite* sprites;
    const WispShape* shape = kShapes;
    Vec4 v;
    WispPoint* point;
    Prim* prim = self->mPrim;
    f32 cosine;
    f32 length = 0.0f;

    if (self->mFlags & kWispHidden) {
        prim->mFlags |= kPrimHidden;
        return;
    }
    prim->mFlags &= ~kPrimHidden;
    prim->mBuffer ^= 1;
    points = prim->mPoints[prim->mBuffer];
    sprites = prim->mVertices[prim->mBuffer];
    self->mTime += 5.0f * lbl_7F47E5D0;
    switch (self->mPhase) {
    case kWispRests:
        if (self->mPhaseTime <= self->mTime) {
            self->mTime = 0.0f;
            self->mPhaseTime = 210.0f + 150.0f * PairRandom01();
            self->mPhase = kWispStretches;
        }
        break;
    case kWispStretches:
        point = self->mPoints;
        for (i = 0; i < kSprites; i++) {
            length += self->mSize * (shape->mNear + part * (shape->mFar - shape->mNear));
            PairScale(&v, &self->mWay, length);
            PairAdd(&point->mPlace, &self->mPlace, &v);
            point->mPlace.z = part * (self->mSize * shape->mRise);
            point++;
            shape++;
        }
        PairScale(&v, &self->mWay, self->mLength - length);
        PairAdd(&self->mPlace, &self->mPlace, &v);
        self->mLength = length;
        if (self->mPhaseTime <= self->mTime) {
            self->mTime = 0.0f;
            self->mPhase = kWispShrinks;
        }
        break;
    case kWispShrinks:
        point = self->mPoints;
        for (i = 0; i < kSprites; i++) {
            length += self->mSize * (shape->mFar + part * (shape->mNear - shape->mFar));
            PairScale(&v, &self->mWay, length);
            PairAdd(&point->mPlace, &self->mPlace, &v);
            point->mPlace.z = (1.0f - part) * (self->mSize * shape->mRise);
            point++;
            shape++;
        }
        if (self->mPhaseTime <= self->mTime) {
            self->mTime = 0.0f;
            self->mPhaseTime = 30.0f + 470.0f * PairRandom01();
            self->mLength = self->mShortest;
            self->mPhase = kWispRests;
        }
        break;
    }
    PairScale(&v, &self->mWay, self->mShortest);
    PairAdd(&v, &v, &self->mPlace);
    if (self->mRadius < VecSize(&v)) {
        if (!(self->mFlags & (kWispTurnsLeft | kWispTurnsRight | kWispTurned))) {
            v.x = sinf(0.008f + self->mAngle);
            v.y = cosf(0.008f + self->mAngle);
            v.z = 0.0f;
            cosine = PSVECDotProduct(&v, &self->mPlace);
            if (PSVECDotProduct(&self->mWay, &self->mPlace) < cosine) {
                self->mFlags |= kWispTurnsLeft;
            } else {
                self->mFlags |= kWispTurnsRight;
            }
        }
    } else if (self->mFlags & kWispTurned) {
        self->mFlags &= ~kWispTurned;
    }
    if ((self->mFlags & (kWispTurnsLeft | kWispTurnsRight)) && self->mPhase != kWispRests) {
        if (self->mFlags & kWispTurnsLeft) {
            self->mAngle += 0.008f * lbl_7F47E5D0;
            if (PI < self->mAngle) {
                self->mAngle -= 2.0f * PI;
            }
        } else {
            self->mAngle -= 0.008f * lbl_7F47E5D0;
            if (self->mAngle < -PI) {
                self->mAngle += 2.0f * PI;
            }
        }
        self->mWay.x = sinf(self->mAngle);
        self->mWay.y = cosf(self->mAngle);
        if (VecCosine(&self->mWay, &self->mPlace) < -0.95f) {
            self->mFlags &= ~(kWispTurnsLeft | kWispTurnsRight);
            self->mFlags |= kWispTurned;
        }
    }
    /* the farthest sprite is drawn first */
    PairApply(&v, &self->mMatrix, &self->mWay);
    if (PSVECDotProduct(&gChannels[0].mCamera.mRow[2], &v) < 0.0f) {
        point = &self->mPoints[kSprites - 1];
        for (i = 0; i < kSprites; i++) {
            *points = point->mPlace;
            memcpy(sprites, &point->mSprite, sizeof(PrimSprite));
            points++;
            sprites++;
            point--;
        }
    } else {
        point = self->mPoints;
        for (i = 0; i < kSprites; i++) {
            *points = point->mPlace;
            memcpy(sprites, &point->mSprite, sizeof(PrimSprite));
            points++;
            sprites++;
            point++;
        }
    }
}

static void WispEnd(Wisp* self) {
    if (self->mPrim != NULL) {
        PrimDelete(self->mPrim);
    }
}

/* value: a list of numbers, the first isn't looked at; or a matrix (0x8000) */
static s32 WispMessage(Wisp* self, s32 message, s32 value) {
    WispPoint* point;
    const WispShape* shape;
    s32 i;

    shape = kShapes;
    point = self->mPoints;
    switch (message) {
    case kWispHide:
        self->mFlags |= kWispHidden;
        break;
    case kWispShow:
        self->mFlags &= ~kWispHidden;
        break;
    case kWispColor1:
        for (i = 0; i < kSprites; i++) {
            if (shape->mKind == 0) {
                point->mSprite.r = ((s32*)value)[1];
                point->mSprite.g = ((s32*)value)[2];
                point->mSprite.b = ((s32*)value)[3];
            }
            point++;
            shape++;
        }
        break;
    case kWispColor2:
        for (i = 0; i < kSprites; i++) {
            if (shape->mKind == 1) {
                point->mSprite.r = ((s32*)value)[1];
                point->mSprite.g = ((s32*)value)[2];
                point->mSprite.b = ((s32*)value)[3];
            }
            point++;
            shape++;
        }
        break;
    case kWispPlace:
        self->mMatrix = *(Matrix*)value;
        PairTranspose(&self->mPrim->mMatrix, (Matrix*)value);
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

static s32 WispInit(Wisp* self, const Matrix* at, f32 radius, f32 size) {
    s32 i;
    f32 length = 0.0f;
    Texture* texture;
    Prim* prim;
    WispPoint* point = self->mPoints;
    const WispShape* shape = kShapes;

    self->mMatrix = *at;
    self->mRadius = radius;
    self->mSize = size;
    self->mAngle = PI * PairRandomBothWays();
    self->mPlace.x = size * sinf(self->mAngle);
    self->mPlace.y = size * cosf(self->mAngle);
    self->mPlace.z = 0.0f;
    self->mPlace.w = 1.0f;
    self->mAngle = PI * PairRandomBothWays();
    self->mWay.x = sinf(self->mAngle);
    self->mWay.y = cosf(self->mAngle);
    self->mWay.z = 0.0f;
    self->mWay.w = 0.0f;
    self->mPhase = kWispRests;
    self->mTime = 0.0f;
    self->mPhaseTime = 30.0f + 470.0f * PairRandom01();
    self->mFlags = 0;
    texture = TextureFind(0x3DC04C);
    prim = self->mPrim = PrimNew(kPrimTextured | kPrimBlended | kPrimSprites, 1, kSprites, 0);
    if (texture == NULL || prim == NULL) {
        return -1;
    }
    prim->mFlags |= 0xE000;
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x44;
    PairTranspose(&prim->mMatrix, at);
    for (i = 0; i < kSprites; i++) {
        PairRandomOnBall(&point->mPlace, radius);       /* of no use: it is set again below */
        point->mPlace.z = 0.0f;
        point->mPlace.w = 1.0f;
        length += size * shape->mNear;
        PairScale(&point->mPlace, &self->mWay, length);
        PairAdd(&point->mPlace, &point->mPlace, &self->mPlace);
        point->mSprite.mWidth = size * shape->mWidth;
        point->mSprite.mHeight = size * shape->mHeight;
        point->mSprite.u0 = 0;
        point->mSprite.v0 = 0;
        point->mSprite.u1 = 0x1000;
        point->mSprite.v1 = 0x1000;
        if (shape->mKind == 1) {
            point->mSprite.r = 0x60;
            point->mSprite.g = 0x58;
            point->mSprite.b = 0x40;
            point->mSprite.a = 0xFF;
        } else {
            point->mSprite.r = 0x60;
            point->mSprite.g = 0x60;
            point->mSprite.b = 0x40;
            point->mSprite.a = 0xFF;
        }
        point++;
        shape++;
    }
    self->mShortest = self->mLength = length;
    memset(prim->mPoints[0], 0, kSprites * sizeof(Vec4));
    memset(prim->mVertices[0], 0, kSprites * sizeof(PrimSprite));
    memset(prim->mPoints[1], 0, kSprites * sizeof(Vec4));
    memset(prim->mVertices[1], 0, kSprites * sizeof(PrimSprite));
    return 0;
}

void* NewWisp(const Matrix* at, f32 radius, f32 size) {
    Wisp* self = ActorNew(6, kActorNoLowMemory, sizeof(Wisp), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)WispUpdate, (ActorFunc)WispEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (WispInit(self, at, radius, size) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)WispMessage);
    }
    return self;
}
