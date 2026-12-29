#include "Game/ShadePuffs.h"
#include "Engine/Memory.h"
#include "Engine/Transform.h"
#include "Game/EffectMath.h"
#include "Engine/GameState.h"

/* Squares that open around a place, flat on its matrix's ground, and take their color away from the picture while they fade. A message
   shows a few, another one ends them. */

enum { kPuffs = 12, kPiecePuffs = 32, kPicture = 0x36D73B };

typedef struct Puff {
    Vec4 mCorners[4];               /* 0x00 */
    Vec4 mWays[4];                  /* 0x40  from the middle to them, 1 long */
    f32 mSize;                      /* 0x80 */
    Vec4 mMiddle;                   /* 0x84 */
    s32 mLeft;                      /* 0x94 */
    s32 mLife;                      /* 0x98 */
    f32 mLastSize;                  /* 0x9C */
    struct Puff* mNext;             /* 0xA0 */
} Puff;
CHECK_SIZEOF(Puff, 0xA4);

typedef struct ShadePuffs {
    Actor mActor;                   /* 0x00 */
    Puff* mMemory;                  /* 0x30 */
    Puff* mFirst;                   /* 0x34 */
    Puff* mFree;                    /* 0x38 */
    Prim* mPrim;                    /* 0x3C */
    u8 x40_[4];
    Matrix mMatrix;                 /* 0x44 */
    s16 mNew;                       /* 0x84  while it isn't below 0 new ones are made; 5 less every frame */
    s16 mCount;                     /* 0x86  how many at once, up to kPuffs */
    s16 mPieces;                    /* 0x88 */
    s16 mPiecePoints;               /* 0x8A */
    f32 mSize;                      /* 0x8C  at first */
    f32 mLastSize;                  /* 0x90 */
    s16 mLife;                      /* 0x94 */
    u32 mColor;                     /* 0x98 */
    s32 r, g, b, a;                 /* 0x9C  what is taken away: the other way round */
    u8 mIsShown;                    /* 0xAC */
} ShadePuffs;
CHECK_SIZEOF(ShadePuffs, 0xB0);

static f32 sAngles[kPuffs] = {
    0.0f, 0.0f, 1.0471976f, 2.0943952f, 3.1415927f, 4.1887903f, 6.2831855f, 0.0f, 0.17453294f, 2.9670596f, 6.1086526f, 3.3161259f
};
static f32 sDistances[kPuffs] = {0.0f, 1.0f, 0.75f, 1.0f, 0.75f, 0.25f, 0.75f, 1.25f, 1.05f, 1.05f, 1.05f, 1.05f};
static f32 sSizes[kPuffs] = {1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.7f, 1.0f, 1.0f, 0.5f, 0.5f, 0.5f, 0.5f};

static void ShadePuffsDraw(ShadePuffs* self) {
    Puff* puff = self->mFirst;
    Puff* before = NULL;
    s32 count = 0;
    PrimVertex* vertex = NULL;
    Vec4* point = NULL;
    Puff* next;
    s32 r, g, b, a;
    s32 i;
    f32 age;
    Vec4 steps[4];

    if (puff != NULL) {
        self->mPrim->mBuffer ^= 1;
        point = self->mPrim->mPoints[self->mPrim->mBuffer];
        vertex = self->mPrim->mVertices[self->mPrim->mBuffer];
    }
    while (puff != NULL) {
        next = puff->mNext;
        age = (f32)(puff->mLife - puff->mLeft) / (f32)puff->mLife;
        r = self->r;
        g = self->g;
        b = self->b;
        a = self->a;
        if (self->mIsShown == 1) {
            if (puff->mLeft > 0) {
                puff->mSize = age * (puff->mLastSize - self->mSize) + self->mSize;
                EffectScale(&steps[0], &puff->mWays[0], puff->mSize);
                EffectScale(&steps[1], &puff->mWays[1], puff->mSize);
                EffectScale(&steps[2], &puff->mWays[2], puff->mSize);
                EffectScale(&steps[3], &puff->mWays[3], puff->mSize);
                EffectAdd(&puff->mCorners[0], &puff->mMiddle, &steps[0]);
                EffectAdd(&puff->mCorners[1], &puff->mMiddle, &steps[1]);
                EffectAdd(&puff->mCorners[2], &puff->mMiddle, &steps[2]);
                EffectAdd(&puff->mCorners[3], &puff->mMiddle, &steps[3]);
            }
            for (i = 0; i < 4; i++) {
                *point++ = puff->mCorners[i];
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
        if (puff->mLeft > 5.0f * EffectSpeed()) {
            puff->mLeft -= 5.0f * EffectSpeed();
        } else {
            puff->mLeft = 0;
        }
        if (self->mIsShown == 0) {
            if (before != NULL) {
                before->mNext = next;
            } else {
                self->mFirst = puff->mNext;
            }
            puff->mNext = self->mFree;
            self->mFree = puff;
        } else {
            before = puff;
        }
        puff = next;
        count++;
    }
    if (count != 0) {
        for (; count < self->mPieces * self->mPiecePoints / 4; count++) {
            for (i = 0; i < 4; i++) {
                vertex->r = 0;
                vertex->g = 0;
                vertex->b = 0;
                vertex->a = 0;
                vertex++;
                *point++ = lbl_7F493220;
            }
        }
        self->mPrim->mFlags &= ~kPrimHidden;
    } else {
        self->mPrim->mFlags |= kPrimHidden;
    }
}

static void ShadePuffsMakeNew(ShadePuffs* self) {
    Vec4 corners[4];
    Matrix matrix;
    Vec4 middle;
    Angles angles;
    s32 i;
    Puff* puff;
    f32 size, angle, distance;

    for (i = 0; i < self->mCount; i++) {
        puff = self->mFree;
        if (puff == NULL) {
            break;
        }
        self->mFree = puff->mNext;
        puff->mNext = self->mFirst;
        self->mFirst = puff;
        size = self->mSize;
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
        middle = self->mMatrix.mRow[3];
        angle = sAngles[i];
        distance = size * sDistances[i];
        middle.x = distance * sinf(angle);
        middle.y = 0.0f;
        middle.z = distance * cosf(angle);
        middle.w = 1.0f;
        TransformSet(&self->mMatrix);
        angles.x = angles.y = angles.z = 0;
        angles.x += 4095.0f / 4.0f;
        TransformTurnYXZ(&angles);
        TransformPoints(&middle, &puff->mMiddle, 1);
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
        EffectDirection(&puff->mWays[0], &corners[0]);
        EffectDirection(&puff->mWays[1], &corners[1]);
        EffectDirection(&puff->mWays[2], &corners[2]);
        EffectDirection(&puff->mWays[3], &corners[3]);
        matrix = self->mMatrix;
        matrix.mRow[3] = lbl_7F493220;
        TransformSet(&matrix);
        angles.x = angles.y = angles.z = 0;
        angles.x += 4095.0f / 4.0f;
        TransformTurnYXZ(&angles);
        TransformPoints(puff->mWays, puff->mWays, 4);
        puff->mLeft = puff->mLife = self->mLife;
        puff->mLastSize = self->mLastSize * sSizes[i];
    }
}

static void ShadePuffsUpdate(ShadePuffs* self) {
    if (self->mNew < 0) {
        self->mNew = -1;
    } else {
        ShadePuffsMakeNew(self);
    }
    self->mNew -= 5;
    ShadePuffsDraw(self);
}

static void ShadePuffsEnd(ShadePuffs* self) {
    if (self->mPrim != NULL) {
        self->mPrim = fn_7F1C6BB4(self->mPrim);
    }
    if (self->mMemory != NULL) {
        MemoryFreeLater(self->mMemory);
    }
}

static void ShadePuffsMakeList(Puff* puff, s32 count) {
    s32 i;

    for (i = 0; i < count - 1; i++) {
        puff->mNext = puff + 1;
        puff++;
    }
    puff->mNext = NULL;
}

static void ShadePuffsMakeVertices(Prim* prim, Texture* texture, s32 count) {
    s32 i, k;
    Vec4* point0 = prim->mPoints[0];
    Vec4* point1 = prim->mPoints[1];
    PrimVertex* vertex0 = prim->mVertices[0];
    PrimVertex* vertex1 = prim->mVertices[1];

    count /= kPiecePuffs * 4;
    for (i = 0; i < count; i++) {
        for (k = 0; k < kPiecePuffs; k++) {
            vertex1[0].u = vertex0[0].u = 0;
            vertex1[0].v = vertex0[0].v = 0;
            vertex1[0].q = vertex0[0].q = 0x1000;
            vertex1[0].mFlags = vertex0[0].mFlags = 0x8FFF;
            vertex1[0].r = vertex0[0].r = 0;
            vertex1[0].g = vertex0[0].g = 0;
            vertex1[0].b = vertex0[0].b = 0;
            vertex1[0].a = vertex0[0].a = 0x24;
            vertex1[1].u = vertex0[1].u = 0x1000;
            vertex1[1].v = vertex0[1].v = 0;
            vertex1[1].q = vertex0[1].q = 0x1000;
            vertex1[1].mFlags = vertex0[1].mFlags = 0x8FFF;
            vertex1[1].r = vertex0[1].r = 0;
            vertex1[1].g = vertex0[1].g = 0;
            vertex1[1].b = vertex0[1].b = 0;
            vertex1[1].a = vertex0[1].a = 0x24;
            vertex1[2].u = vertex0[2].u = 0;
            vertex1[2].v = vertex0[2].v = 0x1000;
            vertex1[2].q = vertex0[2].q = 0x1000;
            vertex1[2].mFlags = vertex0[2].mFlags = 0xFFF;
            vertex1[2].r = vertex0[2].r = 0;
            vertex1[2].g = vertex0[2].g = 0;
            vertex1[2].b = vertex0[2].b = 0;
            vertex1[2].a = vertex0[2].a = 0x24;
            vertex1[3].u = vertex0[3].u = 0x1000;
            vertex1[3].v = vertex0[3].v = 0x1000;
            vertex1[3].q = vertex0[3].q = 0x1000;
            vertex1[3].mFlags = vertex0[3].mFlags = 0xFFF;
            vertex1[3].r = vertex0[3].r = 0;
            vertex1[3].g = vertex0[3].g = 0;
            vertex1[3].b = vertex0[3].b = 0;
            vertex1[3].a = vertex0[3].a = 0x24;
            vertex0 += 4;
            vertex1 += 4;
        }
        *point0++ = lbl_7F493220;           /* one point for 128 vertices: a mistake that ShadePuffsDraw hides */
        *point1++ = lbl_7F493220;
    }
}

static s32 ShadePuffsInit(ShadePuffs* self) {
    Prim* prim;
    Texture* texture = TextureFind(kPicture);

    if (self->mPieces * self->mPiecePoints < 2) {
        return -1;
    }
    self->mMemory = GV_AllocMemory(self->mPiecePoints / 4 * (self->mPieces * sizeof(Puff)));
    if (self->mMemory == NULL) {
        return -1;
    }
    ShadePuffsMakeList(self->mMemory, self->mPieces * (self->mPiecePoints / 4));
    self->mFirst = NULL;
    self->mFree = self->mMemory;
    prim = self->mPrim = PrimNew(0x30000 | kPrimBlended | kPrimStrip, self->mPieces, self->mPiecePoints, 0);
    if (prim == NULL) {
        return -1;
    }
    prim->mFlags |= 0x3000;
    prim->mFlags |= 0xE000;
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x42;
    ShadePuffsMakeVertices(prim, texture, self->mPieces * self->mPiecePoints);
    return 0;
}

static s32 ShadePuffsMessage(ShadePuffs* self, s32 message, s32* values) {
    switch (message) {
    case kShadeShow:
        self->mCount = values[1];
        self->mSize = values[2] / 100.0f;
        self->mLastSize = values[3] / 100.0f;
        self->mLife = values[4];
        self->mNew = 1;
        self->mIsShown = 1;
        break;
    case kShadeHide:
        self->mIsShown = 0;
        break;
    case kShadePlace:
        self->mMatrix = *(Matrix*)values;
        break;
    default:
        return ActorDefaultMessage(self, message, (s32)values);
    }
    return 0;
}

void* NewShadePuffs(Matrix* matrix, s32 count, s32 color) {
    ShadePuffs* self;
    f32 half, most;

    if (gState->mFlags & 8) {
        return NULL;
    }
    self = ActorNew(9, kActorNoLowMemory, sizeof(ShadePuffs), 0);
    if (self != NULL) {
        self->mNew = -1;
        self->mPieces = (count + 127) / 128;
        self->mPiecePoints = 128;
        self->mMatrix = *matrix;
        self->mColor = color;
        self->r = self->mColor & 0xFF;
        most = self->r;
        self->g = self->mColor >> 8 & 0xFF;
        if (most <= self->g) {
            most = self->g;
        }
        self->b = self->mColor >> 16 & 0xFF;
        if (most <= self->b) {
            most = self->b;
        }
        self->a = self->mColor >> 24;
        half = 0.5f * most;
        self->r = half + (most - self->r);
        self->g = half + (most - self->g);
        self->b = half + (most - self->b);
        if ((f32)self->r > 255.0f) {
            self->r = 255;
        }
        if ((f32)self->g > 255.0f) {
            self->g = 255;
        }
        if ((f32)self->b > 255.0f) {
            self->b = 255;
        }
        self->mIsShown = 0;
        ActorSetFuncs(self, (ActorFunc)ShadePuffsUpdate, (ActorFunc)ShadePuffsEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (ShadePuffsInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)ShadePuffsMessage);
    }
    return self;
}
