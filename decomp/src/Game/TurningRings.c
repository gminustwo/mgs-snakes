#include "Game/TurningRings.h"
#include "Engine/Actor.h"
#include "Engine/Memory.h"
#include "Engine/Prim.h"
#include "Engine/Texture.h"
#include "Game/EffectMath.h"
#include "Game/Situation.h"

/* Flat pictures that begin around a place, drift outwards while they grow, and fade. Two prims: the second one takes light away
 * (0x42), a little beside the first. Their times count 5 a frame. */

enum { kPiecePoints = 128, kForever = -1000 };

typedef struct TurningRing {
    Vec4 mSteps[4];                 /* 0x00  its corners' */
    Vec4 mCorners[4];               /* 0x40 */
    s32 mAlpha;                     /* 0x80 */
    s32 mFirstAlpha;                /* 0x84 */
    s32 mLife;                      /* 0x88 */
    s32 mWholeLife;                 /* 0x8C */
    struct TurningRing* mNext;      /* 0x90 */
} TurningRing;
CHECK_SIZEOF(TurningRing, 0x94);

typedef struct TurningRings {
    Actor mActor;                   /* 0x00 */
    TurningRing* mMemory;           /* 0x30 */
    TurningRing* mUsed;             /* 0x34 */
    TurningRing* mFree;             /* 0x38 */
    Prim* mLight;                   /* 0x3C */
    Prim* mDark;                    /* 0x40 */
    Matrix mMatrix;                 /* 0x44 */
    s32 mLife;                      /* 0x84 */
    s32 mWholeLife;                 /* 0x88 */
    s16 mAtOnce;                    /* 0x8C */
    s16 mPieces, mPoints;           /* 0x8E */
    u8 x92_[2];
    f32 mFrom, mTo;                 /* 0x94  sizes */
    f32 mSpread;                    /* 0x9C */
    u8 xa0_[8];
    s32 mWaitLeast, mWaitMost;      /* 0xA8 */
    s32 mWait;                      /* 0xB0 */
    f32 mVariety;                   /* 0xB4 */
    f32 mGrowth;                    /* 0xB8 */
    u32 mColor;                     /* 0xBC  0xAABBGGRR */
    u8 mEndsItself;                 /* 0xC0 */
    u8 mIsOnWater;                  /* 0xC1 */
} TurningRings;
CHECK_SIZEOF(TurningRings, 0xC4);

/* over a ring's life */
static f32 sAlphas[21] = {
    0.9f, 0.9f, 0.9f, 0.9f, 0.9f, 0.9f, 0.9f, 1.0f, 1.0f, 1.0f, 1.0f,
    1.0f, 1.0f, 0.9f, 0.9f, 0.8f, 0.7f, 0.6f, 0.5f, 0.4f, 0.0f
};
static f32 sDarkness[21] = {
    0.7f, 0.7f, 0.7f, 0.7f, 0.7f, 0.7f, 0.7f, 0.7f, 0.7f, 0.7f, 0.6f,
    0.6f, 0.6f, 0.6f, 0.6f, 0.6f, 0.6f, 0.6f, 0.6f, 0.6f, 0.0f
};

#define SET_COLOR(vertex, red, green, blue, alpha) \
    (vertex).r = red;                              \
    (vertex).g = green;                            \
    (vertex).b = blue;                             \
    (vertex).a = alpha

static void TurningRingsDraw(TurningRings* self) {
    TurningRing* ring = self->mUsed;
    TurningRing* before = NULL;
    s32 drawn = 0;
    Vec4* point0 = NULL;
    PrimVertex* vertex0 = NULL;
    Vec4* point1 = NULL;
    PrimVertex* vertex1 = NULL;
    s32 k;

    if (ring != NULL) {
        PrimUseTexture(self->mLight, gTextureSet);
        PrimUseTexture(self->mDark, gTextureSet);
        self->mLight->mFlags &= ~0x3000;
        self->mDark->mFlags &= ~0x3000;
        self->mLight->mBuffer ^= 1;
        self->mDark->mBuffer ^= 1;
        point0 = self->mLight->mPoints[self->mLight->mBuffer];
        vertex0 = self->mLight->mVertices[self->mLight->mBuffer];
        point1 = self->mDark->mPoints[self->mLight->mBuffer];
        vertex1 = self->mDark->mVertices[self->mLight->mBuffer];
    }
    while (ring != NULL) {
        TurningRing* next = ring->mNext;
        s32 r = self->mColor & 0xFF;
        s32 g = (self->mColor >> 8) & 0xFF;
        s32 b = (self->mColor >> 16) & 0xFF;
        Vec4 beside, way;
        f32 dark;

        ring->mAlpha = (f32)ring->mFirstAlpha * (f32)ring->mLife / (f32)ring->mWholeLife;
        ring->mCorners[0].x += ring->mSteps[0].x * EffectSpeed();
        ring->mCorners[0].z += ring->mSteps[0].z * EffectSpeed();
        ring->mCorners[1].x += ring->mSteps[1].x * EffectSpeed();
        ring->mCorners[1].z += ring->mSteps[1].z * EffectSpeed();
        ring->mCorners[2].x += ring->mSteps[2].x * EffectSpeed();
        ring->mCorners[2].z += ring->mSteps[2].z * EffectSpeed();
        ring->mCorners[3].x += ring->mSteps[3].x * EffectSpeed();
        ring->mCorners[3].z += ring->mSteps[3].z * EffectSpeed();
        way.x = 0.5f;
        way.y = 0.0f;
        way.z = 0.5f;
        way.w = 1.0f;
        EffectScale(&beside, &way, 5.0f);
        point0[0] = ring->mCorners[0];
        EffectAdd(&point1[0], &point0[0], &beside);
        point0[1] = ring->mCorners[1];
        EffectAdd(&point1[1], &point0[1], &beside);
        point0[2] = ring->mCorners[2];
        EffectAdd(&point1[2], &point0[2], &beside);
        point0[3] = ring->mCorners[3];
        EffectAdd(&point1[3], &point0[3], &beside);
        point0 += 4;
        point1 += 4;
        dark = CurveAt(sDarkness, (f32)(ring->mWholeLife - ring->mLife) / (f32)ring->mWholeLife);
        SET_COLOR(vertex0[0], r, g, b, ring->mAlpha);
        SET_COLOR(vertex1[0], r * dark, g * dark, b * dark, ring->mAlpha);
        SET_COLOR(vertex0[1], 0, 0, 0, 0);
        SET_COLOR(vertex1[1], 0, 0, 0, 0);
        SET_COLOR(vertex0[2], r, g, b, ring->mAlpha);
        SET_COLOR(vertex1[2], r * dark, g * dark, b * dark, ring->mAlpha);
        SET_COLOR(vertex0[3], 0, 0, 0, 0);
        SET_COLOR(vertex1[3], 0, 0, 0, 0);
        vertex0 += 4;
        vertex1 += 4;
        ring->mLife -= 5.0f * EffectSpeed();
        if (ring->mLife <= 0) {
            if (before != NULL) {
                before->mNext = next;
            } else {
                self->mUsed = ring->mNext;
            }
            ring->mNext = self->mFree;
            self->mFree = ring;
        } else {
            before = ring;
        }
        ring = next;
        drawn++;
    }
    if (drawn != 0) {
        for (; drawn < self->mPieces * self->mPoints / 4 * 4; drawn++) {
            for (k = 0; k < 4; k++) {
                SET_COLOR(*vertex0, 0, 0, 0, 0);
                vertex0++;
                SET_COLOR(*vertex1, 0, 0, 0, 0);
                vertex1++;
                *point0++ = lbl_7F493220;
                *point1++ = lbl_7F493220;
            }
        }
        self->mLight->mFlags &= ~0x1000;
        self->mDark->mFlags &= ~0x1000;
    } else {
        self->mLight->mFlags |= 0x1000;
        self->mDark->mFlags |= 0x1000;
        if (self->mLife == -1 && self->mEndsItself == 1) {
            ActorEnd(self);
        }
    }
}

static void TurningRingsAdd(TurningRings* self) {
    Vec4 middle, turned, away, way, across, right, left, half;
    s32 i, least;
    f32 angle, spread, from, size, off;
    TurningRing* ring;

    if (self->mWait == 0) {
        least = self->mWaitLeast;
        self->mWait = (f32)(self->mWaitMost - least) * Random01() + (f32)least;
    } else {
        self->mWait--;
        return;
    }
    angle = 2.0f * 3.1415937f * Random01();
    spread = self->mSpread * Random01();
    middle = self->mMatrix.mRow[3];
    middle.x += spread * sinf(angle);
    middle.z += spread * cosf(angle);
    if (self->mIsOnWater == 1) {
        middle.y = lbl_80556DEC;
    }
    for (i = 0; i < self->mAtOnce; i++) {
        ring = self->mFree;
        if (ring == NULL) {
            return;
        }
        self->mFree = ring->mNext;
        ring->mNext = self->mUsed;
        self->mUsed = ring;
        angle = 2.0f * 3.1415937f * Random01();
        turned.x = sinf(angle);
        turned.y = 0.0f;
        turned.z = cosf(angle);
        away = turned;
        from = self->mFrom;
        size = 0.85f * from + self->mVariety * (from * Random01());
        off = self->mVariety * RandomBothWays();
        way.x = away.x - off * away.z;
        way.y = 0.0f;
        way.z = off * away.x + away.z;
        way.w = 1.0f;
        EffectDirection(&way, &way);
        EffectScale(&way, &way, size);
        across.x = 0.45f * -way.z;
        across.y = 0.0f;
        across.z = 0.45f * way.x;
        across.w = 1.0f;
        right.x = way.x + across.x;
        right.y = 0.0f;
        right.z = way.z + across.z;
        right.w = 1.0f;
        left.x = way.x - across.x;
        left.y = 0.0f;
        left.z = way.z - across.z;
        left.w = 1.0f;
        EffectScale(&ring->mSteps[0], &right, 0.06f);
        EffectScale(&ring->mSteps[1], &right, 0.06f + self->mGrowth);
        EffectScale(&ring->mSteps[2], &left, 0.06f);
        EffectScale(&ring->mSteps[3], &left, 0.06f + self->mGrowth);
        ring->mAlpha = ring->mFirstAlpha = (f32)(s32)(self->mColor >> 24)
            * CurveAt(sAlphas, (f32)((self->mWholeLife - self->mLife) / self->mWholeLife));
        way.x = middle.x;
        way.y = middle.y;
        way.z = middle.z;
        way.w = 1.0f;
        if (self->mIsOnWater == 1) {
            middle.y = lbl_80556DEC;
        }
        half = across;
        EffectScale(&half, &half, 0.25f);
        EffectAdd(&ring->mCorners[0], &way, &half);
        EffectAdd(&ring->mCorners[0], &ring->mCorners[0], &right);
        EffectAdd(&ring->mCorners[1], &way, &half);
        EffectAdd(&ring->mCorners[1], &ring->mCorners[1], &right);
        EffectSubtract(&ring->mCorners[2], &way, &half);
        EffectAdd(&ring->mCorners[2], &ring->mCorners[2], &left);
        EffectSubtract(&ring->mCorners[3], &way, &half);
        EffectAdd(&ring->mCorners[3], &ring->mCorners[3], &left);
        ring->mLife = ring->mWholeLife = 5.0f * ((self->mTo - self->mFrom) / 12.0f);
    }
}

static void TurningRingsUpdate(TurningRings* self) {
    if (self->mLife < 0 && self->mLife != kForever) {
        self->mLife = -1;
    } else {
        TurningRingsAdd(self);
        if (self->mLife != kForever) {
            self->mLife -= 5;
        }
    }
    TurningRingsDraw(self);
}

static void TurningRingsEnd(TurningRings* self) {
    if (self->mLight != NULL) {
        self->mLight = fn_7F1C6BB4(self->mLight);
    }
    if (self->mDark != NULL) {
        self->mDark = fn_7F1C6BB4(self->mDark);
    }
    if (self->mMemory != NULL) {
        MemoryFreeLater(self->mMemory);
    }
}

static void RingsLink(TurningRing* ring, s32 count) {
    s32 i;

    for (i = 0; i < count - 1; i++) {
        ring->mNext = ring + 1;
        ring++;
    }
    ring->mNext = NULL;
}

/* a corner of both copies */
#define VERTEX(n, uu, vv, flags)                   \
    vertex1[n].u = vertex0[n].u = uu;              \
    vertex1[n].v = vertex0[n].v = vv;              \
    vertex1[n].q = vertex0[n].q = 0x1000;          \
    vertex1[n].mFlags = vertex0[n].mFlags = flags; \
    vertex1[n].r = vertex0[n].r = 0;               \
    vertex1[n].g = vertex0[n].g = 0;               \
    vertex1[n].b = vertex0[n].b = 0;               \
    vertex1[n].a = vertex0[n].a = 0x24

static void TurningRingsMakePrim(Prim* prim, Texture* texture, s32 count, s32 isDark) {
    s32 i, k;
    Vec4* point0;
    Vec4* point1;
    PrimVertex* vertex0;
    PrimVertex* vertex1;

    prim->mFlags |= 0x3000;
    prim->mFlags |= 0xE000;
    PrimSetTexture(prim, texture);
    if (isDark == 1) {
        prim->mPriority = -3000;
        prim->mAlpha = 0x42;
    } else {
        prim->mPriority = 3000;
        prim->mAlpha = 0x48;
    }
    prim->mBuffer = 0;
    point0 = prim->mPoints[0];
    point1 = prim->mPoints[1];
    vertex0 = prim->mVertices[0];
    vertex1 = prim->mVertices[1];
    for (i = 0; i < count / kPiecePoints * 4; i++) {
        for (k = 0; k < kPiecePoints / 4; k++) {
            VERTEX(0, 0, 0, 0x8FFF);
            VERTEX(1, 0x1000, 0, 0x8FFF);
            VERTEX(2, 0, 0x1000, 0xFFF);
            VERTEX(3, 0x1000, 0x1000, 0xFFF);
            vertex0 += 4;
            vertex1 += 4;
            point0[0] = lbl_7F493220;
            point1[0] = lbl_7F493220;
            point0[1] = lbl_7F493220;
            point1[1] = lbl_7F493220;
            point0[2] = lbl_7F493220;
            point1[2] = lbl_7F493220;
            point0[3] = lbl_7F493220;
            point1[3] = lbl_7F493220;
            point0 += 4;
            point1 += 4;
        }
    }
}

static s32 TurningRingsInit(TurningRings* self) {
    Texture* texture;
    Prim* prim;

    texture = TextureFind(0xA4C645);
    if (self->mPieces * self->mPoints < 2) {
        return -1;
    }
    self->mMemory = GV_AllocMemory(sizeof(TurningRing) * self->mPieces * (self->mPoints / 4) * 4);
    if (self->mMemory == NULL) {
        return -1;
    }
    RingsLink(self->mMemory, self->mPieces * (self->mPoints / 4) * 4);
    self->mUsed = NULL;
    self->mFree = self->mMemory;
    prim = self->mLight = PrimNew(kPrimBlended | kPrimTextured | 0x10000 | kPrimStrip, self->mPieces * 4, self->mPoints, 0);
    if (prim == NULL) {
        return -1;
    }
    TurningRingsMakePrim(prim, texture, self->mPieces * self->mPoints, 0);
    prim = self->mDark = PrimNew(kPrimBlended | kPrimTextured | 0x10000 | kPrimStrip, self->mPieces * 4, self->mPoints, 0);
    if (prim == NULL) {
        return -1;
    }
    TurningRingsMakePrim(prim, texture, self->mPieces * self->mPoints, 1);
    return 0;
}

static s32 TurningRingsMessage(TurningRings* self, s32 message, s32* words) {
    s32 least;

    switch (message) {
    case 0:
        self->mAtOnce = words[1];
        self->mWholeLife = self->mLife = words[2];
        if (self->mLife <= 0 && self->mLife != kForever) {
            self->mWholeLife = self->mLife = 1;
        }
        self->mFrom = words[3] / 100.0f;
        self->mTo = words[4] / 100.0f + self->mFrom;
        self->mWaitLeast = words[5];
        self->mWaitMost = words[5] < words[6] ? words[6] : words[5];
        self->mVariety = 0.1f;
        self->mGrowth = 0.08f;
        least = self->mWaitLeast;
        self->mWait = (f32)(self->mWaitMost - least) * Random01() + (f32)least;
        break;
    case 0x8000:
        self->mMatrix = *(Matrix*)words;
        break;
    default:
        return ActorDefaultMessage(self, message, (s32)words);
    }
    return 0;
}

void* NewTurningRings(const Matrix* at, s32 count, u32 color, f32 spread) {
    TurningRings* self = ActorNew(9, kActorNoLowMemory, sizeof(TurningRings), 0);

    if (self != NULL) {
        self->mLife = -1;
        self->mWholeLife = -1;
        self->mPieces = (count + kPiecePoints - 1) / kPiecePoints;
        self->mPoints = kPiecePoints;
        self->mMatrix = *at;
        self->mColor = color;
        self->mColor = 0x20607871;
        self->mSpread = spread;
        self->mEndsItself = 0;
        self->mIsOnWater = 0;
        ActorSetFuncs(self, (ActorFunc)TurningRingsUpdate, (ActorFunc)TurningRingsEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (TurningRingsInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)TurningRingsMessage);
    }
    return self;
}
