#include "Engine/GameState.h"
#include "Engine/Memory.h"
#include "Engine/Transform.h"
#include "Game/EffectMath.h"
#include "Game/ShadePuffs.h"

/* A strip along the ground from a place forward, twice as wide as its size, that takes its color away from the picture: it lights up from
   the near end to the far one and stays until a message ends it. The structs have places that only the puffs of Game/ShadePuffs.c use. */

enum { kStripPoints = 18, kPicture = 0xA3D5C4 };

typedef struct Strip {
    Vec4 mPoints[kStripPoints];     /* 0x000 */
    Vec4 x120_[kStripPoints];       /* 0x120  not used; in Game/ShadePuffs.c the ways of the corners */
    f32 x240_;                      /* 0x240 */
    Vec4 x244_;                     /* 0x244 */
    s32 mLeft;                      /* 0x254 */
    s32 mLife;                      /* 0x258 */
    struct Strip* mNext;            /* 0x25C */
} Strip;
CHECK_SIZEOF(Strip, 0x260);

typedef struct ShadeBeam {
    Actor mActor;                   /* 0x00 */
    Strip* mMemory;                 /* 0x30 */
    Strip* mFirst;                  /* 0x34 */
    Strip* mFree;                   /* 0x38 */
    Prim* mPrim;                    /* 0x3C */
    u8 x40_[4];
    Matrix mMatrix;                 /* 0x44 */
    s16 mNew;                       /* 0x84  while it isn't below 0 new ones are made; 5 less every frame */
    s16 mCount;                     /* 0x86  how many at once: 1 */
    s16 mPieces;                    /* 0x88 */
    s16 mPiecePoints;               /* 0x8A */
    f32 mSize;                      /* 0x8C  half its width */
    f32 mLength;                    /* 0x90 */
    s16 mLife;                      /* 0x94 */
    u32 mColor;                     /* 0x98 */
    s32 r, g, b, a;                 /* 0x9C  what is taken away: the other way round */
    u8 mIsShown;                    /* 0xAC */
    u8 mLightsUp;                   /* 0xAD  1: it has begun */
} ShadeBeam;
CHECK_SIZEOF(ShadeBeam, 0xB0);

/* for each point: its alpha at first and in the end, and when it gets there */
static f32 sFirstAlphas[kStripPoints] = {0.0f};
static f32 sTexture[kStripPoints] = {
    0.0f, 0.0f, 0.4f, 0.4f, 0.5f, 0.5f, 0.6f, 0.6f, 0.7f, 0.7f, 0.8f, 0.8f, 0.9f, 0.9f, 1.0f, 1.0f, 1.0f, 1.0f
};
static f32 sLastAlphas[kStripPoints] = {
    1.0f, 1.0f, 1.0f, 1.0f, 0.9f, 0.9f, 0.75f, 0.75f, 0.6f, 0.6f, 0.5f, 0.5f, 0.4f, 0.4f, 0.3f, 0.3f, 0.2f, 0.2f
};
static f32 sTimes[kStripPoints] = {
    0.05f, 0.05f, 0.15f, 0.15f, 0.3f, 0.3f, 0.45f, 0.45f, 0.6f, 0.6f, 0.75f, 0.75f, 0.9f, 0.9f, 1.0f, 1.0f, 1.0f, 1.0f
};

static void ShadeBeamDraw(ShadeBeam* self) {
    Strip* strip = self->mFirst;
    Strip* before = NULL;
    s32 count = 0;
    PrimVertex* vertex = NULL;
    Vec4* point = NULL;
    Strip* next;
    s32 r, g, b, a;
    s32 i;
    f32 age, part;

    if (strip != NULL) {
        self->mPrim->mBuffer ^= 1;
        point = self->mPrim->mPoints[self->mPrim->mBuffer];
        vertex = self->mPrim->mVertices[self->mPrim->mBuffer];
    }
    while (strip != NULL) {
        next = strip->mNext;
        r = self->r;
        g = self->g;
        b = self->b;
        a = self->a;
        if (self->mIsShown == 1) {
            if (self->mLightsUp == 1) {
                age = (f32)(strip->mLife - strip->mLeft) / (f32)strip->mLife;
                for (i = 0; i < kStripPoints; i++) {
                    part = age / sTimes[i];
                    if (part > 1.0f) {
                        part = 1.0f;
                    }
                    *point++ = strip->mPoints[i];
                    vertex->r = r;
                    vertex->g = g;
                    vertex->b = b;
                    vertex->a = a * (part * (sLastAlphas[i] - sFirstAlphas[i]) + sFirstAlphas[i]);
                    vertex++;
                }
                strip->mLeft -= 5.0f * EffectSpeed();
            } else {
                for (i = 0; i < kStripPoints; i++) {
                    *point++ = strip->mPoints[i];
                    vertex->r = r;
                    vertex->g = g;
                    vertex->b = b;
                    vertex->a = a * sFirstAlphas[i];
                    vertex++;
                }
            }
        } else {
            for (i = 0; i < kStripPoints; i++) {
                *point++ = lbl_7F493220;
                vertex->r = 0;
                vertex->g = 0;
                vertex->b = 0;
                vertex->a = 0;
                vertex++;
            }
        }
        if (strip->mLeft < 0) {
            strip->mLeft = 0;
        }
        if (self->mIsShown == 0) {
            if (before != NULL) {
                before->mNext = next;
            } else {
                self->mFirst = strip->mNext;
            }
            strip->mNext = self->mFree;
            self->mFree = strip;
        } else {
            before = strip;
        }
        strip = next;
        count++;
    }
    if (count != 0) {
        for (; count < self->mPieces * self->mPiecePoints / kStripPoints; count++) {
            for (i = 0; i < kStripPoints; i++) {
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

static void ShadeBeamMakeNew(ShadeBeam* self) {
    s32 i, k;
    Strip* strip;
    s32 side;
    s32 pair;
    f32 part;
    Vec4 points[kStripPoints];

    for (i = 0; i < self->mCount; i++) {
        strip = self->mFree;
        if (strip == NULL) {
            break;
        }
        self->mFree = strip->mNext;
        strip->mNext = self->mFirst;
        self->mFirst = strip;
        points[0].x = -self->mSize;
        points[0].y = 0.0f;
        points[0].z = 0.0f;
        points[0].w = 1.0f;
        points[1].x = self->mSize;
        points[1].y = 0.0f;
        points[1].z = 0.0f;
        points[1].w = 1.0f;
        points[2].x = -self->mSize;
        points[2].y = 0.0f;
        points[2].z = self->mSize;
        points[2].w = 1.0f;
        points[3].x = self->mSize;
        points[3].y = 0.0f;
        points[3].z = self->mSize;
        points[3].w = 1.0f;
        for (k = 4; k < kStripPoints; k++) {
            side = -1;
            pair = k / 2;
            if (k % 2 != 0) {
                side = 1;
            }
            part = pair / 18.0f;
            points[k].x = self->mSize * side;
            points[k].y = 0.0f;
            points[k].z = self->mLength * part + self->mSize;
            points[k].w = 1.0f;
        }
        TransformSet(&self->mMatrix);
        TransformPoints(points, strip->mPoints, kStripPoints);
        strip->mLeft = strip->mLife = self->mLife;
    }
}

static void ShadeBeamUpdate(ShadeBeam* self) {
    if (self->mNew < 0) {
        self->mNew = -1;
    } else {
        ShadeBeamMakeNew(self);
    }
    self->mNew -= 5;
    ShadeBeamDraw(self);
}

static void ShadeBeamEnd(ShadeBeam* self) {
    if (self->mPrim != NULL) {
        self->mPrim = fn_7F1C6BB4(self->mPrim);
    }
    if (self->mMemory != NULL) {
        MemoryFreeLater(self->mMemory);
    }
}

static void ShadeBeamMakeList(Strip* strip, s32 count) {
    s32 i;

    for (i = 0; i < count - 1; i++) {
        strip->mNext = strip + 1;
        strip++;
    }
    strip->mNext = NULL;
}

static void ShadeBeamMakeVertices(Prim* prim, Texture* texture, s32 count) {
    s32 i, k;
    Vec4* point0 = prim->mPoints[0];
    Vec4* point1 = prim->mPoints[1];
    PrimVertex* vertex0 = prim->mVertices[0];
    PrimVertex* vertex1 = prim->mVertices[1];

    count /= kStripPoints;
    for (i = 0; i < count; i++) {
        for (k = 0; k < kStripPoints; k++) {
            vertex1->u = vertex0->u = k % 2 != 0 ? 0 : 0x1000;
            vertex1->v = vertex0->v = 4096.0f * sTexture[k];
            vertex1->q = vertex0->q = 0x1000;
            vertex1->mFlags = vertex0->mFlags = k < 2 ? 0x8FFF : 0xFFF;
            vertex1->r = vertex0->r = 0;
            vertex1->g = vertex0->g = 0;
            vertex1->b = vertex0->b = 0;
            vertex1->a = vertex0->a = 0x24;
            vertex0++;
            vertex1++;
        }
        *point0++ = lbl_7F493220;           /* one point for 18 vertices: a mistake that ShadeBeamDraw hides */
        *point1++ = lbl_7F493220;
    }
}

static s32 ShadeBeamInit(ShadeBeam* self) {
    Prim* prim;
    Texture* texture = TextureFind(kPicture);

    if (self->mPieces * self->mPiecePoints < 2) {
        return -1;
    }
    self->mMemory = GV_AllocMemory(self->mPiecePoints / kStripPoints * (self->mPieces * sizeof(Strip)));
    if (self->mMemory == NULL) {
        return -1;
    }
    ShadeBeamMakeList(self->mMemory, self->mPieces * (self->mPiecePoints / kStripPoints));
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
    ShadeBeamMakeVertices(prim, texture, self->mPieces * self->mPiecePoints);
    return 0;
}

static s32 ShadeBeamMessage(ShadeBeam* self, s32 message, s32* values) {
    switch (message) {
    case kShadeShow:
        self->mCount = 1;
        self->mSize = values[1] / 100.0f;
        self->mLength = values[2] / 100.0f;
        self->mLife = values[3];
        self->mNew = 1;
        self->mIsShown = 1;
        self->mLightsUp = 1;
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

void* NewShadeBeam(Matrix* matrix, s32 points, s32 color) {
    ShadeBeam* self;
    f32 half, most;

    if (gState->mFlags & 8) {
        return NULL;
    }
    self = ActorNew(9, kActorNoLowMemory, sizeof(ShadeBeam), 0);
    if (self != NULL) {
        self->mNew = -1;
        self->mPieces = (points + kStripPoints - 1) / kStripPoints;
        self->mPiecePoints = kStripPoints;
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
        half = 0.1f * most;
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
        self->mLightsUp = 0;
        ActorSetFuncs(self, (ActorFunc)ShadeBeamUpdate, (ActorFunc)ShadeBeamEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (ShadeBeamInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)ShadeBeamMessage);
    }
    return self;
}
