#include "Engine/Actor.h"
#include "Engine/Memory.h"
#include "Engine/Prim.h"
#include "Engine/Transform.h"
#include "Game/EffectMath.h"
#include "Game/ScenePuffs.h"

/* A few pictures that lie flat around a matrix and grow while they fade: an effect of the cutscenes. */

typedef struct FlatRing {
    Vec4 mCorners[4];               /* 0x00 */
    Vec4 mWays[4];                  /* 0x40  from the middle to the corners, 1 long */
    f32 mSize;                      /* 0x80 */
    Vec4 mPlace;                    /* 0x84 */
    s32 mLeft;                      /* 0x94  goes down by 5 a frame */
    s32 mLife;                      /* 0x98 */
    f32 mFirstSize;                 /* 0x9C */
    f32 mLastSize;                  /* 0xA0 */
    struct FlatRing* mNext;         /* 0xA4 */
} FlatRing;
CHECK_SIZEOF(FlatRing, 0xA8);

typedef struct FlatRings {
    Actor mActor;                   /* 0x00 */
    FlatRing* mRings;               /* 0x30 */
    FlatRing* mUsed;                /* 0x34 */
    FlatRing* mFree;                /* 0x38 */
    Prim* mPrim;                    /* 0x3C */
    u8 x40_[4];
    Matrix mAt;                     /* 0x44 */
    s16 mWait;                      /* 0x84  not below 0: new ones this frame */
    s16 mCount;                     /* 0x86  how many at once, up to 5 */
    s16 mStrips;                    /* 0x88 */
    s16 mStripPoints;               /* 0x8A  128 */
    f32 mFirstSize;                 /* 0x8C */
    f32 mLastSize;                  /* 0x90 */
    s16 mLife;                      /* 0x94 */
    s32 mColor;                     /* 0x98 */
    u8 mIsOn;                       /* 0x9C */
} FlatRings;
CHECK_SIZEOF(FlatRings, 0xA0);

#define DEGREES(x) (3.1415927f * (x) / 180.0f)

/* for each of them: the way it lies in, how far off (in sizes), and how large it gets */
static f32 sTurns[5] = {DEGREES(0.0f), DEGREES(70.0f), DEGREES(270.0f), DEGREES(70.0f), DEGREES(270.0f)};
static f32 sDistances[5] = {0.0f, 1.0f, 1.0f, 2.0f, 2.0f};
static f32 sSizes[5] = {1.0f, 1.0f, 1.0f, 0.5f, 0.5f};

static void FlatRingsMove(FlatRings* self) {
    FlatRing* ring = self->mUsed;
    FlatRing* before = NULL;
    s32 count = 0;
    PrimVertex* vertex = NULL;
    Vec4* point = NULL;
    FlatRing* next;
    s32 r, g, b, a;
    s32 i;
    f32 part;

    if (ring != NULL) {
        self->mPrim->mBuffer ^= 1;
        point = self->mPrim->mPoints[self->mPrim->mBuffer];
        vertex = self->mPrim->mVertices[self->mPrim->mBuffer];
    }
    while (ring != NULL) {
        part = (f32)(ring->mLife - ring->mLeft) / ring->mLife;
        next = ring->mNext;
        r = self->mColor & 0xFF;
        g = self->mColor >> 8 & 0xFF;
        b = self->mColor >> 16 & 0xFF;
        a = (u32)self->mColor >> 24;
        if (self->mIsOn == 1) {
            if (ring->mLeft > 0) {
                Vec4 ways[4];

                ring->mSize = ring->mFirstSize + part * (ring->mLastSize - ring->mFirstSize);
                EffectScale(&ways[0], &ring->mWays[0], ring->mSize);
                EffectScale(&ways[1], &ring->mWays[1], ring->mSize);
                EffectScale(&ways[2], &ring->mWays[2], ring->mSize);
                EffectScale(&ways[3], &ring->mWays[3], ring->mSize);
                EffectAdd(&ring->mCorners[0], &ring->mPlace, &ways[0]);
                EffectAdd(&ring->mCorners[1], &ring->mPlace, &ways[1]);
                EffectAdd(&ring->mCorners[2], &ring->mPlace, &ways[2]);
                EffectAdd(&ring->mCorners[3], &ring->mPlace, &ways[3]);
            }
            for (i = 0; i < 4; i++) {
                *point++ = ring->mCorners[i];
                vertex->r = r;
                vertex->g = g;
                vertex->b = b;
                vertex->a = a;
                vertex++;
            }
        } else {
            for (i = 0; i < 4; i++) {
                *point++ = lbl_7F493220;
                vertex->r = 0;
                vertex->g = 0;
                vertex->b = 0;
                vertex->a = 0;
                vertex++;
            }
        }
        ring->mLeft -= 5.0f * EffectSpeed();
        if (ring->mLeft < 0) {
            ring->mLeft = 0;
        }
        if (self->mIsOn == 0) {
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
        count++;
    }
    if (count != 0) {
        for (; count < self->mStrips * self->mStripPoints / 4; count++) {
            for (i = 0; i < 4; i++) {
                vertex->r = 0;
                vertex->g = 0;
                vertex->b = 0;
                vertex->a = 0;
                vertex++;
                *point++ = lbl_7F493220;
            }
        }
        self->mPrim->mHidden &= ~kPrimHidden;
    } else {
        self->mPrim->mHidden |= kPrimHidden;
    }
}

static void FlatRingsStart(FlatRings* self) {
    Vec4 corners[4];
    Matrix turn;
    Vec4 at;
    s32 i;
    FlatRing* ring;
    f32 size, angle, distance;

    for (i = 0; i < self->mCount; i++) {
        ring = self->mFree;
        if (ring == NULL) {
            break;
        }
        self->mFree = ring->mNext;
        ring->mNext = self->mUsed;
        self->mUsed = ring;
        size = self->mFirstSize;
        /* these are written over again below */
        corners[0].x = -size;
        corners[0].y = 0.0f;
        corners[0].z = -size;
        corners[0].w = 1.0f;
        corners[1].x = size;
        corners[1].y = 0.0f;
        corners[1].z = -size;
        corners[1].w = 1.0f;
        corners[2].x = -size;
        corners[2].y = 0.0f;
        corners[2].z = size;
        corners[2].w = 1.0f;
        corners[3].x = size;
        corners[3].y = 0.0f;
        corners[3].z = size;
        corners[3].w = 1.0f;
        at = self->mAt.mRow[3];
        angle = sTurns[i];
        distance = size * sDistances[i];
        at.x = distance * sinf(angle);
        at.y = 0.0f;
        at.z = distance * cosf(angle);
        at.w = 1.0f;
        TransformSet(&self->mAt);
        TransformPoints(&at, &ring->mPlace, 1);
        corners[0].x = -1.0f;
        corners[0].y = 0.0f;
        corners[0].z = -1.0f;
        corners[0].w = 1.0f;
        corners[1].x = 1.0f;
        corners[1].y = 0.0f;
        corners[1].z = -1.0f;
        corners[1].w = 1.0f;
        corners[2].x = -1.0f;
        corners[2].y = 0.0f;
        corners[2].z = 1.0f;
        corners[2].w = 1.0f;
        corners[3].x = 1.0f;
        corners[3].y = 0.0f;
        corners[3].z = 1.0f;
        corners[3].w = 1.0f;
        EffectDirection(&ring->mWays[0], &corners[0]);
        EffectDirection(&ring->mWays[1], &corners[1]);
        EffectDirection(&ring->mWays[2], &corners[2]);
        EffectDirection(&ring->mWays[3], &corners[3]);
        turn = self->mAt;
        turn.mRow[3] = lbl_7F493220;
        TransformSet(&turn);
        TransformPoints(ring->mWays, ring->mWays, 4);
        ring->mLeft = ring->mLife = self->mLife;
        ring->mFirstSize = self->mFirstSize;
        ring->mLastSize = self->mLastSize * sSizes[i];
    }
}

static void FlatRingsUpdate(FlatRings* self) {
    if (self->mWait < 0) {
        self->mWait = -1;
    } else {
        FlatRingsStart(self);
    }
    self->mWait -= 5;
    FlatRingsMove(self);
}

static void FlatRingsEnd(FlatRings* self) {
    if (self->mPrim != NULL) {
        self->mPrim = fn_7F1C6BB4(self->mPrim);
    }
    if (self->mRings != NULL) {
        MemoryFreeLater(self->mRings);
    }
}

static void FlatRingsLink(FlatRing* ring, s32 count) {
    s32 i;

    for (i = 0; i < count - 1; i++) {
        ring->mNext = ring + 1;
        ring++;
    }
    ring->mNext = NULL;
}

#define CORNER(n, tu, tv, flags)                          \
    vertices1[n].u = vertices0[n].u = tu;                 \
    vertices1[n].v = vertices0[n].v = tv;                 \
    vertices1[n].q = vertices0[n].q = 0x1000;             \
    vertices1[n].mFlags = vertices0[n].mFlags = flags;    \
    vertices1[n].r = vertices0[n].r = 0;                  \
    vertices1[n].g = vertices0[n].g = 0;                  \
    vertices1[n].b = vertices0[n].b = 0;                  \
    vertices1[n].a = vertices0[n].a = 0x24

/* Only the first 1 of 128 points is set: the rest is filled before it is drawn. */
static void FlatRingsMakePrim(Prim* prim, Texture* texture, s32 count) {
    s32 i, k;
    Vec4* points0 = prim->mPoints[0];
    Vec4* points1 = prim->mPoints[1];
    PrimVertex* vertices0 = prim->mVertices[0];
    PrimVertex* vertices1 = prim->mVertices[1];

    for (i = 0; i < count / 128; i++) {
        for (k = 0; k < 32; k++) {
            CORNER(0, 0, 0, 0x8FFF);
            CORNER(1, 0x1000, 0, 0x8FFF);
            CORNER(2, 0, 0x1000, 0xFFF);
            CORNER(3, 0x1000, 0x1000, 0xFFF);
            vertices0 += 4;
            vertices1 += 4;
        }
        *points0++ = lbl_7F493220;
        *points1++ = lbl_7F493220;
    }
}

static s32 FlatRingsInit(FlatRings* self) {
    Texture* texture;
    Prim* prim;

    texture = TextureFind(0x36D73B);
    if (self->mStrips * self->mStripPoints < 2) {
        return -1;
    }
    self->mRings = GV_AllocMemory(self->mStrips * sizeof(FlatRing) * (self->mStripPoints / 4));
    if (self->mRings == NULL) {
        return -1;
    }
    FlatRingsLink(self->mRings, self->mStrips * (self->mStripPoints / 4));
    self->mUsed = NULL;
    self->mFree = self->mRings;
    prim = self->mPrim = PrimNew(0x10000 | kPrimBlended | kPrimTextured | kPrimStrip, self->mStrips, self->mStripPoints, 0);
    if (prim == NULL) {
        return -1;
    }
    prim->mHidden |= 0x3000;
    prim->mHidden |= 0xE000;
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x42;
    FlatRingsMakePrim(prim, texture, self->mStrips * self->mStripPoints);
    return 0;
}

/* value: a list of numbers, the first is the message again; or a matrix (0x8000) */
static s32 FlatRingsMessage(FlatRings* self, s32 message, s32 value) {
    s32* words = (s32*)value;
    FlatRing* ring;
    FlatRing* next;
    s32 i;
    f32 part;

    switch (message) {
    case 0:
        self->mCount = words[1];
        self->mFirstSize = words[2] / 100.0f;
        self->mLastSize = words[3] / 100.0f;
        self->mLife = words[4];
        self->mWait = 1;
        self->mIsOn = 1;
        break;
    case 1:
        self->mIsOn = 0;
        break;
    case 2:
        self->mLastSize = words[1] / 100.0f;
        self->mLife = words[2];
        if (self->mIsOn == 1) {
            ring = self->mUsed;
            i = 0;
            while (ring != NULL) {
                next = ring->mNext;
                part = (f32)(ring->mLife - ring->mLeft) / ring->mLife;
                ring->mLeft = ring->mLife = self->mLife;
                ring->mFirstSize = ring->mSize = self->mFirstSize + part * (ring->mLastSize - self->mFirstSize);
                ring->mLastSize = self->mLastSize * sSizes[i++];
                ring = next;
            }
        }
        break;
    case 0x8000:
        self->mAt = *(Matrix*)value;
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* NewFlatRings(Matrix* at, s32 count, s32 color) {
    FlatRings* self = ActorNew(9, kActorNoLowMemory, sizeof(FlatRings), 0);

    if (self != NULL) {
        self->mWait = -1;
        self->mStrips = (count + 127) / 128;
        self->mStripPoints = 128;
        self->mAt = *at;
        self->mColor = color;
        self->mIsOn = 0;
        ActorSetFuncs(self, (ActorFunc)FlatRingsUpdate, (ActorFunc)FlatRingsEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (FlatRingsInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)FlatRingsMessage);
    }
    return self;
}
