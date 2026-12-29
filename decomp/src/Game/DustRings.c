#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Math.h"
#include "Engine/Matrix.h"
#include "Engine/Prim.h"
#include "Engine/Scratchpad.h"
#include "Engine/System.h"
#include "Engine/Transform.h"
#include "Game/AxisTurn.h"
#include "Game/Control.h"
#include "Game/DustRings.h"
#include "Runtime/String.h"

enum { kRings = 32, kPuffs = 8 };

/* 0 to n - 1; rand gives 15 bits */
#define RANDOM(n) ((u32)(rand() * (n)) >> 15)

/* Eight puffs around a place. */
typedef struct DustRing {
    s32 mLife;                      /* 0x00  frames, 0: free */
    s32 mSize;                      /* 0x04  of its puffs, up to 10 at least */
    s32 mGrowth;                    /* 0x08  a frame, less and less */
    s32 mRadius;                    /* 0x0C */
    f32 mTurn[2];                   /* 0x10  the puffs' width and height: a sine and a cosine */
    u8 x18_[8];
    Matrix mMatrix;                 /* 0x20 */
} DustRing;
CHECK_SIZEOF(DustRing, 0x60);

typedef struct DustRings {
    Actor mActor;                   /* 0x000 */
    s32 mMap;                       /* 0x030 */
    u8 x34_[4];
    Prim* mPrim;                    /* 0x038 */
    s32 mU0, mV0, mU1, mV1;         /* 0x03C  the picture's corners */
    DustRing mRings[kRings];        /* 0x04C */
    Vec4 mCircle[kPuffs];           /* 0xC4C */
    Vec4 mSnakeBefore;              /* 0xCCC */
    u8 r, g, b, a;                  /* 0xCDC */
    s32 mFlags;                     /* 0xCE0  kNoNewRings */
    u8 xce4_[4];
    f32 mScale;                     /* 0xCE8 */
} DustRings;
CHECK_OFFSETOF(DustRings, mCircle, 0xC4C);
CHECK_SIZEOF(DustRings, 0xCEC);

enum { kNoNewRings = 0x10 };

typedef struct DustTrail {
    Actor mActor;                   /* 0x00 */
    Vec4 mLast;                     /* 0x30  the newest ring's place */
    Matrix mMatrix;                 /* 0x40 */
    Vec4 mPlace;                    /* 0x80  mMatrix's a frame ago */
} DustTrail;
CHECK_SIZEOF(DustTrail, 0x90);

static DustRings* sRings;           /* the only one */

static DustRing* DustRingFree(DustRings* self) {
    DustRing* ring = self->mRings;
    s32 i;

    for (i = 0; i < kRings; i++) {
        if (ring->mLife == 0) {
            return ring;
        }
        ring++;
    }
    return NULL;
}

/* distance: how far its owner went */
static void DustRingAdd(const Matrix* at, f32 distance) {
    DustRings* self = sRings;
    DustRing* ring;

    if (self == NULL) {
        return;
    }
    ring = DustRingFree(self);
    if (ring == NULL) {
        return;
    }
    ring->mMatrix = *at;
    ring->mRadius = 250.0f * self->mScale;
    ring->mLife = 32;
    ring->mSize = 100;
    ring->mGrowth = distance / 2.0f;
    if (ring->mGrowth > 50) {
        ring->mGrowth = 50;
    }
    AngleToCircle(ring->mTurn, TurnToRadians(RANDOM(4096)));
}

static void DustRingMove(DustRings* self, DustRing* ring, Vec4* points, PrimSprite* sprites) {
    f32 size = ring->mSize * 2;
    Matrix at;
    s32 i;

    at = ring->mMatrix;
    PSVEC4Scale(&at.mRow[0], &at.mRow[0], ring->mRadius);
    PSVEC4Scale(&at.mRow[1], &at.mRow[1], ring->mRadius);
    PSVEC4Scale(&at.mRow[2], &at.mRow[2], ring->mRadius);
    at.mRow[3].y += 0.5f * size;
    at.mRow[3].w = 1.0f;
    TransformSet(&at);
    TransformPoints(self->mCircle, points, kPuffs);
    sprites->u0 = self->mU0;
    sprites->v0 = self->mV0;
    sprites->u1 = self->mU1;
    sprites->v1 = self->mV1;
    sprites->r = self->r;
    sprites->g = self->g;
    sprites->b = self->b;
    sprites->a = self->a;
    sprites->mWidth = self->mScale * (ring->mTurn[0] * size);
    sprites->mHeight = self->mScale * (ring->mTurn[1] * size);
    for (i = 0; i < kPuffs; i++) {
        sprites[i] = *sprites;
    }
    ring->mRadius += 30.0f * self->mScale;
    ring->mLife--;
    ring->mSize += ring->mGrowth;
    ring->mGrowth += -5.0f;
    if (ring->mSize < 10) {
        ring->mSize = 10;
    }
}

static void DustRingsUpdate(DustRings* self) {
    Vec4* points;
    PrimSprite* sprites;
    u8* pad = (u8*)gScratchpad;
    s32 i;
    DustRing* ring;
    PrimPiece* piece;
    Vec4* toPoints;
    void* toSprites;
    Prim* prim;
    Vec4 way;
    f32 distance;

    gCurrentMap = self->mMap;
    fn_7F2D2EE0();
    prim = self->mPrim;
    points = (Vec4*)pad;
    sprites = (PrimSprite*)(pad + 0x2000);
    prim->mFlags &= ~0x3000;
    prim->mBuffer ^= 1;
    toPoints = prim->mPoints[prim->mBuffer];
    toSprites = prim->mVertices[prim->mBuffer];
    piece = prim->mPieces[prim->mBuffer];
    ring = self->mRings;
    for (i = 0; i < kRings; i++) {
        if (ring->mLife != 0) {
            DustRingMove(self, ring, points, sprites);
            piece->mFlags &= ~0x3000;
            piece++;
        } else {
            piece->mFlags |= 0x3000;
            piece++;
        }
        ring++;
        points += kPuffs;
        sprites += kPuffs;
    }
    memcpy(toPoints, pad, kRings * kPuffs * sizeof(Vec4));
    memcpy(toSprites, pad + 0x2000, kRings * kPuffs * sizeof(PrimSprite));
    PSVEC4Subtract(&gSnakePosition, &self->mSnakeBefore, &way);
    way.y = 0.0f;
    distance = SqrtAbs(PSVECDotProduct(&way, &way));
    if (distance > 4.0f) {
        ring = DustRingFree(self);
        if (ring != NULL) {
            MatrixAbout(&ring->mMatrix, 0.0f, 1.0f, 0.0f, TurnToRadians(RANDOM(4096)));
            ring->mMatrix.mRow[3] = gSnakePosition;
            ring->mMatrix.mRow[3].y = 4000.0f;
            ring->mRadius = 250;
            ring->mLife = 32;
            ring->mSize = 100;
            ring->mGrowth = distance / 2.0f;
            if (ring->mGrowth > 50) {
                ring->mGrowth = 50;
            }
            AngleToCircle(ring->mTurn, TurnToRadians(RANDOM(4096)));
        }
    }
    self->mSnakeBefore = gSnakePosition;
}

static void DustRingsEnd(DustRings* self) {
    PrimDelete(self->mPrim);
    sRings = NULL;
}

static s32 DustRingsInit(DustRings* self, u32 textureName) {
    void* texture;
    Prim* prim;
    Vec4* points;
    PrimSprite* sprite;
    PrimPiece* piece;
    DustRing* ring;
    s32 buffer, i, k;

    self->mMap = gCurrentMap;
    self->mScale = 1.0f;
    texture = TextureFind(textureName);
    prim = self->mPrim = PrimNew(0xA0005, kRings, kPuffs, 0);
    if (prim == NULL) {
        return -1;
    }
    PrimSetTexture(prim, texture);
    prim->mFlags &= ~0x3000;
    self->mFlags &= ~kNoNewRings;
    for (buffer = 0; buffer < 2; buffer++) {
        points = prim->mPoints[buffer];
        for (i = 0; i < kRings; i++) {
            for (k = 0; k < kPuffs; k++) {
                points->x = 0.0f;
                points->y = 0.0f;
                points->z = 0.0f;
                points->w = 1.0f;
                points++;
            }
        }
    }
    self->mU0 = 0;
    self->mV0 = 0;
    self->mU1 = 0x1000;
    self->mV1 = 0x1000;
    for (buffer = 0; buffer < 2; buffer++) {
        s32 u0 = self->mU0;
        s32 v0 = self->mV0;
        s32 u1 = self->mU1;
        s32 v1 = self->mV1;

        sprite = prim->mVertices[buffer];
        for (i = 0; i < kRings; i++) {
            for (k = 0; k < kPuffs; k++) {
                sprite->u0 = u0;
                sprite->v0 = v0;
                sprite->u1 = u1;
                sprite->v1 = v1;
                sprite->r = 0;
                sprite->g = 0;
                sprite->b = 0;
                sprite->a = 0;
                sprite->mWidth = 0;
                sprite->mHeight = 0;
                sprite++;
            }
        }
    }
    for (buffer = 0; buffer < 2; buffer++) {
        piece = prim->mPieces[buffer];
        for (i = 0; i < kRings; i++) {
            piece->mFlags |= 0x3000;
            piece++;
        }
    }
    ring = self->mRings;
    for (i = 0; i < kRings; i++) {
        ring->mLife = 0;
        ring++;
    }
    for (i = 0; i < kPuffs; i++) {
        Vec4 at;

        AngleToCircle(&at.x, TurnToRadians(i * 0x1000 / kPuffs));
        self->mCircle[i].x = at.y;
        self->mCircle[i].y = 0.0f;
        self->mCircle[i].z = at.x;
        self->mCircle[i].w = 1.0f;
    }
    self->mSnakeBefore = gSnakePosition;
    return 0;
}

static void* NewDustRings(u32 texture) {
    DustRings* self;

    if (sRings != NULL) {
        return NULL;
    }
    self = ActorNew(9, 0x2000, sizeof(DustRings), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)DustRingsUpdate, (ActorFunc)DustRingsEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (DustRingsInit(self, texture) < 0) {
            ActorEnd(self);
            return NULL;
        }
        sRings = self;
    }
    return self;
}

static void DustTrailUpdate(DustTrail* self) {
    s32 i;
    Matrix turn;
    Vec4 at, before, now, way;
    f32 distance;
    s32 frames = gFrameTicks + 1;

    before = self->mPlace;
    self->mPlace = self->mMatrix.mRow[3];
    now = self->mPlace;
    for (i = 0; i < frames; i++) {
        fn_7F1156C8(&at, &now, &before, (f32)i / frames);
        PSVEC4Subtract(&at, &self->mLast, &way);
        way.y = 0.0f;
        distance = SqrtAbs(PSVECDotProduct(&way, &way));
        MatrixAbout(&turn, 0.0f, 1.0f, 0.0f, TurnToRadians(RANDOM(4096)));
        turn.mRow[3] = at;
        turn.mRow[3].w = 1.0f;
        if (!(sRings->mFlags & kNoNewRings)) {
            DustRingAdd(&turn, distance);
        }
        self->mLast = at;
    }
}

static void DustTrailEnd(DustTrail* self) {
}

static s32 DustTrailInit(DustTrail* self, const Matrix* at) {
    self->mMatrix = *at;
    self->mPlace = self->mMatrix.mRow[3];
    self->mLast = self->mPlace;
    return 0;
}

static s32 DustTrailMessage(void* actor, s32 message, s32 value) {
    DustTrail* self = actor;

    switch (message) {
    case 0:
        sRings->mPrim->mFlags &= ~0x3000;
        sRings->mFlags &= ~kNoNewRings;
        break;
    case 1:
        sRings->mPrim->mFlags |= 0x3000;
        sRings->mFlags |= kNoNewRings;
        break;
    case 2:
        sRings->mScale = ((s32*)value)[1] / 100.0f;
        break;
    case 0x8000:
        self->mMatrix = *(Matrix*)value;
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* NewDustTrail(const Matrix* at, const s32* color) {
    DustTrail* self;

    if (sRings == NULL) {
        NewDustRings(0x4695E3);
    }
    self = ActorNew(9, 0x2000, sizeof(DustTrail), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)DustTrailUpdate, (ActorFunc)DustTrailEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        sRings->r = color[0];
        sRings->g = color[1];
        sRings->b = color[2];
        sRings->a = color[3] * 2;
        if (sRings->a > 0xFF) {     /* never: it is a byte */
            sRings->a = 0xFF;
        }
        if (DustTrailInit(self, at) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, DustTrailMessage);
    }
    return self;
}
