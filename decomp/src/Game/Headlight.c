#include "Game/Headlight.h"
#include "Engine/Memory.h"
#include "Engine/NameHash.h"
#include "Engine/Prim.h"
#include "Engine/Vector.h"
#include "Game/Camera.h"
#include "Game/EffectMath.h"
#include "Game/HotSpot.h"
#include "Sdk/MTX.h"

/* A lamp seen from outside: a glow that is the stronger the more it shines at the camera, and a trail behind it when it moves. */

enum { kPiecePuffs = 32, kPicture = 0x36D73B, kStaysOn = -1000 };

typedef struct TrailPuff {
    Vec4 mPlace;                    /* 0x00 */
    f32 mSize;                      /* 0x10 */
    u8 x14_[4];
    s32 mAlpha;                     /* 0x18 */
    s32 mLeft;                      /* 0x1C */
    f32 mFacing;                    /* 0x20 */
    s32 mLife;                      /* 0x24 */
    struct TrailPuff* mNext;        /* 0x28 */
} TrailPuff;
CHECK_SIZEOF(TrailPuff, 0x2C);

typedef struct Headlight {
    Actor mActor;                   /* 0x00 */
    TrailPuff* mMemory;             /* 0x30 */
    TrailPuff* mFirst;              /* 0x34 */
    TrailPuff* mFree;               /* 0x38 */
    s32 mCount;                     /* 0x3C  on the list */
    Prim* mTrail;                   /* 0x40 */
    Prim* mGlow;                    /* 0x44 */
    u8 x48_[4];
    Matrix mMatrix;                 /* 0x4C */
    Vec4 mPlace;                    /* 0x8C */
    Vec4 mLastPlace;                /* 0x9C */
    s16 mTime;                      /* 0xAC  below 0: off; 5 less every frame, but not kStaysOn */
    s16 mDensity;                   /* 0xAE  of the trail: puffs per 16 mm */
    s16 mPieces;                    /* 0xB0 */
    s16 mPiecePoints;               /* 0xB2 */
    f32 mSize;                      /* 0xB4 */
    u8 xb8_[4];
    f32 mPuffSize;                  /* 0xBC */
    u32 mColor;                     /* 0xC0 */
    u8 mIsShown;                    /* 0xC4 */
    f32 mFacing;                    /* 0xC8  1: it shines straight at the camera, 0: away from it */
    u8 xcc_[0x10];
    s32 mFadeLeft;                  /* 0xDC */
    s32 mFadeTime;                  /* 0xE0 */
    s32 mFadeTo;                    /* 0xE4 */
    s32 mFadeFrom;                  /* 0xE8 */
    s32 mAlpha;                     /* 0xEC */
    void* mSpot;                    /* 0xF0 */
    f32 mCos;                       /* 0xF4  of the angle between its light and the way to the camera */
    f32 mLastCos;                   /* 0xF8 */
    f32 mTurn;                      /* 0xFC  the glow's: it turns with that angle */
    Texture* mHigh;                 /* 0x100 */
    Texture* mLow;                  /* 0x104 */
    f32 mDistance;                  /* 0x108  from the camera */
    u8 mIsHigh;                     /* 0x10C  always 1 */
    u8 mHasSpot;                    /* 0x10D */
} Headlight;
CHECK_SIZEOF(Headlight, 0x110);

static f32 sSizes[21] = {
    1.0f, 0.9f, 0.8f, 0.7f, 0.625f, 0.55f, 0.475f, 0.45f, 0.425f, 0.4f, 0.375f, 0.35f, 0.325f, 0.3f, 0.275f, 0.25f, 0.225f, 0.2f, 0.175f,
    0.15f, 0.0f
};
static f32 sAlphas[21] = {
    0.8f, 0.9f, 1.0f, 0.7f, 0.425f, 0.375f, 0.425f, 0.4f, 0.375f, 0.35f, 0.325f, 0.3f, 0.275f, 0.25f, 0.225f, 0.2f, 0.175f, 0.15f, 0.125f,
    0.1f, 0.0f
};

static void HeadlightDraw(Headlight* self) {
    TrailPuff* puff = self->mFirst;
    TrailPuff* before = NULL;
    s32 count = 0;
    PrimSprite* vertex = NULL;
    Vec4* point = NULL;
    s32 all = self->mCount;
    s32 left = all;
    s32 full = self->mAlpha;
    TrailPuff* next;
    f32 age, size, alpha;
    f32 shine;
    s32 value, k;

    if (puff != NULL) {
        self->mTrail->mBuffer ^= 1;
        point = self->mTrail->mPoints[self->mTrail->mBuffer];
        vertex = self->mTrail->mVertices[self->mTrail->mBuffer];
    }
    while (puff != NULL) {
        next = puff->mNext;
        age = (f32)(all - left) / (f32)all;
        size = CurveAt(sSizes, age);
        alpha = CurveAt(sAlphas, age + (1.0f - puff->mFacing));
        if (self->mIsShown == 1) {
            if (left <= 0) {
                puff->mAlpha = 0;
            } else {
                puff->mAlpha = full * alpha;
            }
            *point++ = puff->mPlace;
            for (k = 0; k < 1; k++) {       /* a sprite is one point */
                vertex->r = self->mColor;
                vertex->g = self->mColor >> 8;
                vertex->b = self->mColor >> 16;
                vertex->a = puff->mAlpha;
                vertex->mWidth = self->mSize * size;
                vertex->mHeight = self->mSize * size;
                vertex++;
            }
            puff->mLeft -= 5.0f * EffectSpeed();
        } else {
            *point++ = lbl_7F493220;
            vertex->r = 0;
            vertex->g = 0;
            vertex->b = 0;
            vertex->a = 0;
            vertex->mWidth = 0;
            vertex->mHeight = 0;
            vertex++;
            puff->mLeft = -1;
        }
        if (puff->mLeft < 0) {
            if (before != NULL) {
                before->mNext = next;
            } else {
                self->mFirst = puff->mNext;
            }
            puff->mNext = self->mFree;
            self->mFree = puff;
            self->mCount--;
        } else {
            before = puff;
        }
        puff = next;
        count++;
        left--;
    }
    if (count != 0) {
        for (; count < self->mPieces * self->mPiecePoints; count++) {
            vertex->r = 0;
            vertex->g = 0;
            vertex->b = 0;
            vertex->a = 0;
            vertex++;
            *point++ = lbl_7F493220;
        }
        self->mTrail->mFlags &= ~kPrimHidden;
    } else {
        self->mTrail->mFlags |= kPrimHidden;
    }

    self->mGlow->mBuffer ^= 1;
    value = self->mGlow->mBuffer;
    point = self->mGlow->mPoints[value];
    vertex = self->mGlow->mVertices[value];
    if (self->mIsShown == 1 && (self->mTime > 0 || self->mTime == kStaysOn)) {
        shine = 6.0f * (self->mFacing - 0.25f);
        *point = self->mPlace;
        vertex->r = self->mColor;
        vertex->g = self->mColor >> 8;
        vertex->b = self->mColor >> 16;
        if (shine < 0.0f) {
            vertex->a = 0;
            vertex->mWidth = 0;
            vertex->mHeight = 0;
        } else {
            value = self->mAlpha * shine;
            if (value > 255) {
                value = 255;
            }
            vertex->a = value;
            if (self->mIsHigh == 1) {
                size = 2.0f;
            } else {
                size = 2.5f;
            }
            vertex->mWidth = self->mSize * size * cosf(self->mTurn);
            if (self->mIsHigh == 1) {
                size = 2.0f;
            } else {
                size = 2.5f;
            }
            vertex->mHeight = self->mSize * size * sinf(self->mTurn);
        }
        self->mGlow->mFlags &= ~kPrimHidden;
    } else {
        *point = lbl_7F493220;
        vertex->r = 0;
        vertex->g = 0;
        vertex->b = 0;
        vertex->a = 0;
        vertex->mWidth = 0;
        vertex->mHeight = 0;
        self->mGlow->mFlags |= kPrimHidden;
    }
}

static void HeadlightMove(Headlight* self) {
    s32 i, count;
    TrailPuff* puff;
    Camera* camera;
    f32 y, x, z, xx, yy, zz, far;
    f32 cosine, facing;
    Vec4 look;
    Vec4 way;
    Vec4 step;

    if (self->mDensity == 0) {
        return;
    }
    x = self->mPlace.x - self->mLastPlace.x;
    y = self->mPlace.y - self->mLastPlace.y;
    z = self->mPlace.z - self->mLastPlace.z;
    xx = x * x;
    yy = y * y;
    zz = z * z;
    far = sqrtf(xx + yy + zz) / 16.0f;
    count = far * self->mDensity + 1.0f;
    camera = ViewGet(0);
    look.x = camera->mEye.x - camera->mTarget.x;
    look.y = camera->mEye.y - camera->mTarget.y;
    look.z = camera->mEye.z - camera->mTarget.z;
    look.w = 1.0f;
    EffectDirection(&look, &look);
    way = self->mMatrix.mRow[2];
    EffectDirection(&way, &way);
    cosine = PSVECDotProduct(&way, &look);
    if (cosine < 0.0f) {
        facing = (1.0f + cosine) / 2.0f;
    } else {
        facing = cosine / 2.0f + 0.5f;
    }
    self->mFacing = facing;
    self->mLastCos = self->mCos;
    self->mCos = cosine;
    self->mTurn += 1.5707964f * (self->mCos - self->mLastCos);
    self->mDistance = EffectDistance(&camera->mEye, &self->mPlace);
    for (i = 0; i < count; i++) {
        puff = self->mFree;
        if (puff == NULL) {
            break;
        }
        self->mFree = puff->mNext;
        puff->mNext = self->mFirst;
        self->mFirst = puff;
        PSVEC4Subtract(&self->mPlace, &self->mLastPlace, &step);
        PSVEC4Scale(&step, &puff->mPlace, (f32)(i + 1) / (f32)count);
        PSVEC4Add(&puff->mPlace, &self->mLastPlace, &puff->mPlace);
        puff->mSize = self->mPuffSize;
        puff->mAlpha = self->mAlpha;
        puff->mLeft = puff->mLife = 5.0f * (1.0f + puff->mAlpha / puff->mSize);
        puff->mFacing = facing;
        self->mCount++;
    }
}

f32 EffectDistance(Vec4* a, Vec4* b) {
    return VecDistance(a, b);
}

static void HeadlightUpdate(Headlight* self) {
    if (self->mFadeLeft > 0) {
        self->mAlpha = (f32)(self->mFadeTo - self->mFadeFrom) * ((f32)(self->mFadeTime - self->mFadeLeft) / (f32)self->mFadeTime)
                       + (f32)self->mFadeFrom;
        self->mFadeLeft -= 5.0f * EffectSpeed();
    } else {
        self->mFadeLeft = 0;
    }
    if (self->mTime < 0 && self->mTime != kStaysOn) {
        self->mTime = -1;
    } else {
        HeadlightMove(self);
        if (self->mTime != kStaysOn) {
            self->mTime -= 5;
        }
    }
    HeadlightDraw(self);
}

static void HeadlightEnd(Headlight* self) {
    if (self->mTrail != NULL) {
        self->mTrail = fn_7F1C6BB4(self->mTrail);
    }
    if (self->mGlow != NULL) {
        self->mGlow = fn_7F1C6BB4(self->mGlow);
    }
    if (self->mMemory != NULL) {
        MemoryFreeLater(self->mMemory);
    }
    if (self->mSpot != NULL) {
        ActorEnd(self->mSpot);
    }
}

static void HeadlightMakeList(TrailPuff* puff, s32 count) {
    s32 i;

    for (i = 0; i < count - 1; i++) {
        puff->mNext = puff + 1;
        puff++;
    }
    puff->mNext = NULL;
}

static void HeadlightMakeVertices(Prim* prim, Texture* texture, s32 count) {
    s32 i, k;
    Vec4* point0 = prim->mPoints[0];
    Vec4* point1 = prim->mPoints[1];
    PrimSprite* vertex0 = prim->mVertices[0];
    PrimSprite* vertex1 = prim->mVertices[1];

    count /= kPiecePuffs;
    for (i = 0; i < count; i++) {
        for (k = 0; k < kPiecePuffs; k++) {
            vertex0->r = vertex1->r = 0;
            vertex0->g = vertex1->g = 0;
            vertex0->b = vertex1->b = 0;
            vertex0->a = vertex1->a = 0;
            vertex0->u0 = vertex1->u0 = 0;
            vertex0->v0 = vertex1->v0 = 0;
            vertex0->u1 = vertex1->u1 = 0x1000;
            vertex0->v1 = vertex1->v1 = 0x1000;
            vertex0->mWidth = vertex1->mWidth = 0;
            vertex0->mHeight = vertex1->mHeight = 0;
            vertex0++;
            vertex1++;
            *point0++ = lbl_7F493220;
            *point1++ = lbl_7F493220;
        }
    }
}

static s32 HeadlightInit(Headlight* self) {
    Prim* prim;
    Texture* texture;
    Vec4* point0;
    Vec4* point1;
    PrimSprite* vertex0;
    PrimSprite* vertex1;

    self->mSpot = NewHotSpot(&self->mMatrix, self->mPieces * self->mPiecePoints, self->mColor);
    if (self->mSpot == NULL) {
        return -1;
    }
    texture = TextureFind(kPicture);
    if (self->mPieces * self->mPiecePoints < 2) {
        return -1;
    }
    self->mMemory = GV_AllocMemory(self->mPiecePoints * (self->mPieces * sizeof(TrailPuff)));
    if (self->mMemory == NULL) {
        return -1;
    }
    HeadlightMakeList(self->mMemory, self->mPieces * self->mPiecePoints);
    self->mFirst = NULL;
    self->mFree = self->mMemory;
    self->mCount = 0;
    prim = self->mTrail = PrimNew(0x30000 | kPrimBlended | kPrimSprites, self->mPieces, self->mPiecePoints, 0);
    if (prim == NULL) {
        return -1;
    }
    prim->mFlags |= 0x3000;
    prim->mPriority = -10000;
    prim->mFlags |= 0xE000;
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    HeadlightMakeVertices(prim, texture, self->mPieces * self->mPiecePoints);

    self->mHigh = TextureFind(NameHash("headlight00_high_msk"));
    self->mLow = TextureFind(NameHash("headlight00_low_msk"));
    self->mGlow = PrimNew(0x30000 | kPrimBlended | kPrimSpritesTurned, 1, 1, 0);
    if (self->mGlow == NULL) {
        return -1;
    }
    self->mGlow->mFlags |= 0x3000;
    self->mGlow->mPriority = -5000;
    self->mGlow->mFlags |= 0xE000;
    PrimSetTexture(self->mGlow, self->mHigh);
    self->mIsHigh = 1;
    self->mGlow->mAlpha = 0x48;
    point0 = self->mGlow->mPoints[0];
    point1 = self->mGlow->mPoints[1];
    vertex0 = self->mGlow->mVertices[0];
    vertex1 = self->mGlow->mVertices[1];
    vertex0->r = vertex1->r = 0;
    vertex0->g = vertex1->g = 0;
    vertex0->b = vertex1->b = 0;
    vertex0->a = vertex1->a = 0;
    vertex0->u0 = vertex1->u0 = 0;
    vertex0->v0 = vertex1->v0 = 0;
    vertex0->u1 = vertex1->u1 = 0x1000;
    vertex0->v1 = vertex1->v1 = 0x1000;
    vertex0->mWidth = vertex1->mWidth = 0;
    vertex0->mHeight = vertex1->mHeight = 0;
    *point0 = lbl_7F493220;
    *point1 = lbl_7F493220;
    return 0;
}

static s32 HeadlightMessage(Headlight* self, s32 message, s32* values) {
    switch (message) {
    case kHeadlightShow:
        self->mDensity = 1;
        self->mSize = values[1] / 100.0f;
        self->mTime = kStaysOn;
        if (self->mTime <= 0 && self->mTime != kStaysOn) {
            self->mTime = 1;
        }
        self->mPuffSize = values[2] / 100.0f;
        self->mIsShown = 1;
        if (self->mHasSpot == 1) {
            ActorSend(self->mSpot, 0, (s32)values);
        }
        break;
    case kHeadlightHide:
        self->mIsShown = 0;
        ActorSend(self->mSpot, 1, (s32)values);
        break;
    case kHeadlightFade:
        self->mFadeFrom = self->mAlpha;
        self->mFadeTo = values[1];
        self->mFadeTime = self->mFadeLeft = values[2];
        break;
    case kHeadlightSpot:
        self->mHasSpot = values[1];
        ActorSend(self->mSpot, 3, (s32)values);
        break;
    case kHeadlightSpotStops:
        ActorSend(self->mSpot, 4, (s32)values);
        break;
    case kHeadlightPlace:
        self->mMatrix = *(Matrix*)values;
        self->mLastPlace = self->mPlace;
        self->mPlace = self->mMatrix.mRow[3];
        ActorSend(self->mSpot, 0x8000, (s32)values);
        break;
    default:
        return ActorDefaultMessage(self, message, (s32)values);
    }
    return 0;
}

void* NewHeadlight(Matrix* matrix, s32 points, s32 color, s32 hasSpot) {
    Headlight* self = ActorNew(9, kActorNoLowMemory, sizeof(Headlight), 0);

    if (self != NULL) {
        self->mTime = -1;
        self->mPieces = (points + kPiecePuffs - 1) / kPiecePuffs;
        self->mPiecePoints = kPiecePuffs;
        self->mMatrix = *matrix;
        self->mColor = color;
        self->mFadeFrom = self->mFadeTo = self->mAlpha = self->mColor >> 24;
        self->mFadeLeft = 0;
        self->mFadeTime = 0;
        self->mPlace = lbl_7F493220;
        self->mLastPlace = lbl_7F493220;
        self->mIsShown = 0;
        self->mFacing = 0.0f;
        self->mLastCos = 0.0f;
        self->mCos = 0.0f;
        self->mTurn = 0.0f;
        self->mHasSpot = hasSpot;
        ActorSetFuncs(self, (ActorFunc)HeadlightUpdate, (ActorFunc)HeadlightEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (HeadlightInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)HeadlightMessage);
    }
    return self;
}
