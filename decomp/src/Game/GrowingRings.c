#include "Game/GrowingRings.h"
#include "Engine/Actor.h"
#include "Engine/Memory.h"
#include "Engine/Prim.h"
#include "Engine/Texture.h"
#include "Game/EffectMath.h"
#include "Sdk/MTX.h"

/* Rings on the water: flat pictures that grow from a point and fade. Two prims: the second one takes light away (0x42) and lies higher
 * the brighter the ring is. Their times count 5 a frame. Game/TurningRings.c is a copy with changes, or the other way round. */

enum { kPiecePoints = 128, kForever = -1000 };

typedef struct GrowingRing {
    Vec4 mWay;                      /* 0x00  the dark copy lies 20 times that beside it; its y is always 0 */
    u8 x10_[0x30];
    Vec4 mCorners[4];               /* 0x40 */
    s32 mAlpha;                     /* 0x80 */
    s32 mFirstAlpha;                /* 0x84 */
    s32 x88_;                       /* 0x88  mAlpha / 16, never read here */
    s32 mLife;                      /* 0x8C */
    s32 mWholeLife;                 /* 0x90 */
    struct GrowingRing* mNext;      /* 0x94 */
} GrowingRing;
CHECK_SIZEOF(GrowingRing, 0x98);

typedef struct GrowingRings {
    Actor mActor;                   /* 0x00 */
    GrowingRing* mMemory;           /* 0x30 */
    GrowingRing* mUsed;             /* 0x34 */
    GrowingRing* mFree;             /* 0x38 */
    Prim* mLight;                   /* 0x3C */
    Prim* mDark;                    /* 0x40 */
    Matrix mMatrix;                 /* 0x44 */
    s32 mLife;                      /* 0x84 */
    s32 mWholeLife;                 /* 0x88 */
    s16 mAtOnce;                    /* 0x8C */
    s16 mPieces, mPoints;           /* 0x8E */
    u8 x92_[2];
    f32 mFrom, mTo;                 /* 0x94  they live as long as from one to the other takes */
    f32 mSpread;                    /* 0x9C */
    u8 xa0_[8];
    s32 mWaitLeast, mWaitMost;      /* 0xA8 */
    s32 mWait;                      /* 0xB0 */
    u32 mColor;                     /* 0xB4  0xAABBGGRR */
    f32 mSpeed;                     /* 0xB8  of the corners */
    u8 mEndsItself;                 /* 0xBC */
} GrowingRings;
CHECK_SIZEOF(GrowingRings, 0xC0);

#define SET_COLOR(vertex, red, green, blue, alpha) \
    (vertex).r = red;                              \
    (vertex).g = green;                            \
    (vertex).b = blue;                             \
    (vertex).a = alpha

static void GrowingRingsDraw(GrowingRings* self) {
    GrowingRing* ring = self->mUsed;
    GrowingRing* before = NULL;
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
        GrowingRing* next = ring->mNext;
        Vec4 beside;

        ring->mAlpha = (f32)ring->mFirstAlpha * (f32)ring->mLife / (f32)ring->mWholeLife;
        ring->x88_ = ring->mAlpha / 16;
        ring->mCorners[0].x -= self->mSpeed;
        ring->mCorners[0].z -= self->mSpeed;
        ring->mCorners[1].x += self->mSpeed;
        ring->mCorners[1].z -= self->mSpeed;
        ring->mCorners[2].x -= self->mSpeed;
        ring->mCorners[2].z += self->mSpeed;
        ring->mCorners[3].x += self->mSpeed;
        ring->mCorners[3].z += self->mSpeed;
        PSVEC4Scale(&ring->mWay, &beside, 20.0f);
        point0[0] = ring->mCorners[0];
        point1[0].x = point0[0].x + beside.x;
        point1[0].y = point0[0].y + beside.y;
        point1[0].z = point0[0].z + beside.z;
        point0[1] = ring->mCorners[1];
        point1[1].x = point0[1].x + beside.x;
        point1[1].y = point0[1].y + beside.y;
        point1[1].z = point0[1].z + beside.z;
        point0[2] = ring->mCorners[2];
        point1[2].x = point0[2].x + beside.x;
        point1[2].y = point0[2].y + beside.y;
        point1[2].z = point0[2].z + beside.z;
        point0[3] = ring->mCorners[3];
        point1[3].x = point0[3].x + beside.x;
        point1[3].y = point0[3].y + beside.y;
        point1[3].z = point0[3].z + beside.z;
        point0 += 4;
        point1 += 4;
        for (k = 0; k < 4; k++) {
            vertex0->r = self->mColor;
            vertex0->g = self->mColor >> 8;
            vertex0->b = self->mColor >> 16;
            vertex0->a = ring->mAlpha;
            vertex0++;
            vertex1->r = (s32)(self->mColor & 0xFF) * ring->mAlpha / 255;
            vertex1->g = (s32)((self->mColor >> 8) & 0xFF) * ring->mAlpha / 255;
            vertex1->b = (s32)((self->mColor >> 16) & 0xFF) * ring->mAlpha / 255;
            vertex1->a = ring->mAlpha;
            vertex1++;
        }
        ring->mLife -= 5;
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

static void GrowingRingsAdd(GrowingRings* self) {
    Vec4 middle, at;
    s32 i, least;
    f32 angle, spread;
    GrowingRing* ring;

    if (self->mWait == 0) {
        least = self->mWaitLeast;
        self->mWait = (f32)(self->mWaitMost - least) * Random01() + (f32)least;
    } else {
        self->mWait--;
        return;
    }
    for (i = 0; i < self->mAtOnce; i++) {
        angle = 2.0f * 3.1415937f * Random01();
        spread = self->mSpread * Random01();
        middle = self->mMatrix.mRow[3];
        middle.x += spread * sinf(angle);
        middle.z += spread * cosf(angle);
        ring = self->mFree;
        if (ring == NULL) {
            return;
        }
        self->mFree = ring->mNext;
        ring->mNext = self->mUsed;
        self->mUsed = ring;
        CurveAt(NULL, (f32)(self->mLife / self->mWholeLife));
        ring->mAlpha = ring->mFirstAlpha = self->mColor >> 24;
        ring->x88_ = ring->mAlpha / 16;
        ring->mWay.x = 0.5f;
        ring->mWay.y = 0.0f;
        ring->mWay.z = 0.5f;
        ring->mWay.w = 1.0f;
        at.x = middle.x;            /* at.w is never set */
        at.y = middle.y;
        at.z = middle.z;
        ring->mCorners[0] = at;
        ring->mCorners[1] = at;
        ring->mCorners[2] = at;
        ring->mCorners[3] = at;
        self->mSpeed = 5.0f;
        ring->mLife = ring->mWholeLife = 5.0f * ((self->mTo - self->mFrom) / self->mSpeed);
    }
}

static void GrowingRingsUpdate(GrowingRings* self) {
    if (self->mLife < 0 && self->mLife != kForever) {
        self->mLife = -1;
    } else {
        GrowingRingsAdd(self);
        if (self->mLife != kForever) {
            self->mLife -= 5;
        }
    }
    GrowingRingsDraw(self);
}

static void GrowingRingsEnd(GrowingRings* self) {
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

static void RingsLink(GrowingRing* ring, s32 count) {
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
    vertex1[n].a = vertex0[n].a = 0x80

static void GrowingRingsMakePrim(Prim* prim, Texture* texture, s32 count, s32 isDark) {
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

static s32 GrowingRingsInit(GrowingRings* self) {
    Texture* texture;
    Prim* prim;

    texture = TextureFind(0x762C57);
    if (self->mPieces * self->mPoints < 2) {
        return -1;
    }
    self->mMemory = GV_AllocMemory(sizeof(GrowingRing) * self->mPieces * (self->mPoints / 4) * 4);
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
    GrowingRingsMakePrim(prim, texture, self->mPieces * self->mPoints, 0);
    prim = self->mDark = PrimNew(kPrimBlended | kPrimTextured | 0x10000 | kPrimStrip, self->mPieces * 4, self->mPoints, 0);
    if (prim == NULL) {
        return -1;
    }
    GrowingRingsMakePrim(prim, texture, self->mPieces * self->mPoints, 1);
    return 0;
}

static s32 GrowingRingsMessage(GrowingRings* self, s32 message, s32* words) {
    s32 least;

    switch (message) {
    case 0:
        self->mAtOnce = words[1];
        self->mWholeLife = self->mLife = words[2];
        if (self->mLife <= 0 && self->mLife != kForever) {
            self->mWholeLife = self->mLife = 1;
        }
        self->mFrom = words[3] / 100.0f;
        self->mTo = words[4] / 100.0f;
        self->mWaitLeast = words[5];
        self->mWaitMost = words[6];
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

void* NewGrowingRings(const Matrix* at, s32 count, f32 spread, u32 color, f32 from, f32 to, s32 atOnce, s32 life, s32 waitLeast,
    s32 waitMost) {
    GrowingRings* self = ActorNew(9, kActorNoLowMemory, sizeof(GrowingRings), 0);
    s32 least;

    if (self != NULL) {
        self->mPieces = (count + kPiecePoints - 1) / kPiecePoints;
        self->mPoints = kPiecePoints;
        self->mMatrix = *at;
        self->mColor = color;
        self->mSpread = spread;
        self->mEndsItself = 1;
        self->mAtOnce = atOnce;
        self->mWholeLife = self->mLife = life;
        if (self->mLife <= 0 && self->mLife != kForever) {
            self->mWholeLife = self->mLife = 1;
        }
        self->mFrom = from;
        self->mTo = to;
        self->mWaitLeast = waitLeast;
        self->mWaitMost = waitMost > waitLeast ? waitMost : waitLeast;
        least = self->mWaitLeast;
        self->mWait = (f32)(self->mWaitMost - least) * Random01() + (f32)least;
        ActorSetFuncs(self, (ActorFunc)GrowingRingsUpdate, (ActorFunc)GrowingRingsEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (GrowingRingsInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)GrowingRingsMessage);
    }
    return self;
}
