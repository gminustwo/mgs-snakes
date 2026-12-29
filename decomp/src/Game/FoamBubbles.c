#include "Engine/Actor.h"
#include "Engine/Prim.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Game/CurveTools.h"
#include "Game/FoamBubbles.h"
#include "Runtime/String.h"

enum { kBubbles = 300 };

#define PLACE_SPREAD 30.0f          /* mm */
#define SPEED 7.0f                  /* mm a frame */

typedef struct FoamBubbles {
    Actor mActor;                   /* 0x0000 */
    Texture* mTexture;              /* 0x0030 */
    Prim* mPrim;                    /* 0x0034 */
    Vec4 mSpeeds[kBubbles];         /* 0x0038  w isn't set */
    f32 mRises[kBubbles];           /* 0x12F8  mm a frame */
    Vec4 mPoints[kBubbles];         /* 0x17A8  w isn't set */
    f32 mWidths[kBubbles];          /* 0x2A68 */
    f32 mHeights[kBubbles];         /* 0x2F18 */
    f32 mAlphas[kBubbles];          /* 0x33C8  1 to 0; 0: free */
    Matrix* mMatrix;                /* 0x3878 */
    Vec4 mOffset;                   /* 0x387C  w isn't set */
    u16 mSwayX[kBubbles];           /* 0x388C  degrees */
    u16 mSwayZ[kBubbles];           /* 0x3AE4 */
    s8 mSwaySpeeds[kBubbles];       /* 0x3D3C */
    f32 mClock;                     /* 0x3E68 */
    f32 mWait;                      /* 0x3E6C  frames from one burst to the next */
    f32 mAlpha;                     /* 0x3E70 */
    f32 mForce;                     /* 0x3E74 */
    f32 mFade;                      /* 0x3E78  of mAlphas, a frame */
    f32 mFadeOld;                   /* 0x3E7C  what those that are seen now began with */
    u32 mColor;                     /* 0x3E80 */
    s32 mIsOn;                      /* 0x3E84 */
    s32 mCount;                     /* 0x3E88  how many there may be */
    s32 mCountOld;                  /* 0x3E8C  mCount before a message changed it, until the surplus is gone */
    s32 mBurst;                     /* 0x3E90  new ones at a time */
    s32 mLeft;                      /* 0x3E94  frames, -1: forever */
    f32 mRise;                      /* 0x3E98 */
} FoamBubbles;
CHECK_SIZEOF(FoamBubbles, 0x3E9C);

/* any way, but the faster the greater the force is */
#define SPEED_MAKE(speed, force)                    \
    (speed) = SPEED * RandomBothWays();             \
    if ((speed) > 0.0f) {                           \
        (speed) += (force) * (SPEED * Random01());  \
    } else {                                        \
        (speed) -= (force) * (SPEED * Random01());  \
    }

static void FoamBubblesUpdate(FoamBubbles* self) {
    Vec4 at;
    PrimSprite* sprite;
    Vec4* point;
    s32 i, buffer, made, count, gone;
    f32 fade;

    self->mPrim->mBuffer ^= 1;
    buffer = self->mPrim->mBuffer;
    TransformSet(self->mMatrix);
    TransformDirections(&self->mOffset, &at, 1);
    at.x += self->mMatrix->mRow[3].x;
    at.y += self->mMatrix->mRow[3].y;
    at.z += self->mMatrix->mRow[3].z;
    self->mClock += 1.0f;
    if (self->mLeft > 0) {
        self->mLeft--;
    } else if (self->mLeft == 0) {
        gone = 1;
        for (i = 0; i < self->mCount; i++) {
            if (self->mAlphas[i] != 0.0f) {
                gone = 0;
            }
        }
        if (gone) {
            ActorEnd(self);
            return;
        }
    }
    if (self->mClock >= self->mWait && self->mLeft == -1 || self->mLeft > 0) {
        self->mClock = 0.0f;
        self->mWait = 1.0f;
        if (self->mIsOn) {
            made = 0;
            for (i = 0; i < self->mCount; i++) {
                if (self->mAlphas[i] == 0.0f) {
                    made++;
                    self->mPoints[i].x = PLACE_SPREAD * RandomBothWays() + at.x;
                    self->mPoints[i].y = PLACE_SPREAD * RandomBothWays() + at.y;
                    self->mPoints[i].z = PLACE_SPREAD * RandomBothWays() + at.z;
                    SPEED_MAKE(self->mSpeeds[i].x, self->mForce)
                    SPEED_MAKE(self->mSpeeds[i].y, self->mForce)
                    SPEED_MAKE(self->mSpeeds[i].z, self->mForce)
                    self->mAlphas[i] = 1.0f;
                }
                if (made >= self->mBurst) {
                    break;
                }
            }
        }
    }
    sprite = self->mPrim->mVertices[buffer];
    point = self->mPrim->mPoints[buffer];
    if (self->mCount != self->mCountOld) {
        fade = self->mFadeOld;
        gone = 1;
        count = kBubbles;
        for (i = self->mCount - 1; i < kBubbles; i++) {
            if (self->mAlphas[i]) {
                gone = 0;
            }
        }
        if (gone) {
            self->mCountOld = self->mCount;
            self->mFadeOld = self->mFade;
            count = self->mCount;
            fade = self->mFade;
        }
    } else {
        count = self->mCount;
        fade = self->mFade;
    }
    for (i = 0; i < count; i++) {
        point->x = self->mPoints[i].x;
        point->y = self->mPoints[i].y;
        point->z = self->mPoints[i].z;
        point++;
        sprite->a = self->mAlpha * self->mAlphas[i];
        sprite->mWidth = self->mWidths[i];
        sprite->mHeight = self->mHeights[i];
        sprite++;
    }
    for (i = 0; i < count; i++) {
        if (self->mAlphas[i] != 0.0f) {
            self->mPoints[i].x += self->mSpeeds[i].x;
            self->mPoints[i].y += self->mSpeeds[i].y;
            self->mPoints[i].z += self->mSpeeds[i].z;
            self->mSwayX[i] += self->mSwaySpeeds[i];
            self->mSwayZ[i] += self->mSwaySpeeds[i];
            self->mPoints[i].x += 10.0f * SinDegrees(&self->mSwayX[i]);
            self->mPoints[i].y += self->mRises[i];
            self->mPoints[i].z += 10.0f * SinDegrees(&self->mSwayZ[i]);
            self->mSpeeds[i].x *= 0.95f;
            self->mSpeeds[i].y *= 0.95f;
            self->mSpeeds[i].z *= 0.95f;
            self->mAlphas[i] -= fade;
            if (self->mAlphas[i] < 0.0f) {
                self->mAlphas[i] = 0.0f;
            }
        }
    }
}

static void FoamBubblesEnd(FoamBubbles* self) {
    self->mPrim = EffectPrimEnd(self->mPrim);
}

static void FoamBubblesInit(FoamBubbles* self, Matrix* matrix, const Vec4* offset, u32 color, f32 force) {
    Vec4 at;
    s32 i;
    f32 angle, size;

    self->mMatrix = matrix;
    self->mOffset.x = offset->x;
    self->mOffset.y = offset->y;
    self->mOffset.z = offset->z;
    self->mClock = 0.0f;
    self->mWait = 1.0f;
    self->mColor = color;
    self->mAlpha = (s32)(self->mColor >> 24);
    self->mIsOn = 0;
    TransformSet(self->mMatrix);
    TransformDirections(&self->mOffset, &at, 1);
    at.x += self->mMatrix->mRow[3].x;
    at.y += self->mMatrix->mRow[3].y;
    at.z += self->mMatrix->mRow[3].z;
    self->mForce = force;
    self->mForce = 1.0f;
    self->mCount = self->mCountOld = 32;
    self->mBurst = 2;
    self->mFade = self->mFadeOld = 1.0f / 60.0f;
    self->mRise = 1.0f;
    for (i = 0; i < kBubbles; i++) {
        self->mPoints[i].x = PLACE_SPREAD * RandomBothWays() + at.x;
        self->mPoints[i].y = PLACE_SPREAD * RandomBothWays() + at.y;
        self->mPoints[i].z = PLACE_SPREAD * RandomBothWays() + at.z;
        SPEED_MAKE(self->mSpeeds[i].x, self->mForce)
        SPEED_MAKE(self->mSpeeds[i].y, self->mForce)
        SPEED_MAKE(self->mSpeeds[i].z, self->mForce)
        self->mAlphas[i] = 0.0f;
        angle = 6.2831874f * Random01();
        size = 2.0f * (5.0f * Random01()) + 5.0f;
        self->mWidths[i] = (s32)(size * cosf(angle));
        self->mHeights[i] = (s32)(size * sinf(angle));
        self->mRises[i] = 5.0f;
        self->mRises[i] += 5.0f * (self->mWidths[i] / size);
        self->mRises[i] *= self->mRise;
        self->mSwayX[i] = RandomDegrees();
        self->mSwayZ[i] = RandomDegrees();
        self->mSwaySpeeds[i] = RandomBelow(16) + 8;
    }
    self->mLeft = -1;
}

static s32 FoamBubblesMakeVertices(Prim* prim, Texture* texture, FoamBubbles* self) {
    Vec4* point;
    PrimSprite* sprite;
    s32 i;

    prim->mPriority = 0;
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    point = prim->mPoints[0];
    sprite = prim->mVertices[0];
    for (i = 0; i < kBubbles; i++) {
        point->x = 0.0f;
        point->y = 0.0f;
        point->z = 0.0f;
        sprite->mWidth = self->mWidths[i];
        sprite->mHeight = self->mHeights[i];
        sprite->u0 = 0;
        sprite->v0 = 0;
        sprite->u1 = 0x1000;
        sprite->v1 = 0x1000;
        sprite->r = self->mColor;
        sprite->g = self->mColor >> 8;
        sprite->b = self->mColor >> 16;
        sprite->a = 0;
        point++;
        sprite++;
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], kBubbles * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], kBubbles * sizeof(PrimSprite));
    return 1;
}

static s32 FoamBubblesMakePrim(FoamBubbles* self) {
    Prim* prim;
    Texture* texture;

    prim = self->mPrim = PrimNew(0xA0005, kBubbles, 1, 0);
    if (prim == NULL) {
        return -1;
    }
    self->mTexture = texture = TextureFind(0x19341);        /* awa */
    if (texture == NULL) {
        return -1;
    }
    FoamBubblesMakeVertices(prim, texture, self);
    prim->mFlags |= 0xE000;
    return 0;
}

static void FoamBubblesSetPicture(FoamBubbles* self, s32 kind);

static s32 FoamBubblesMessage(FoamBubbles* self, s32 message, s32 value) {
    s32* values = (s32*)value;
    f32 frames;

    switch (message) {
        case 0:
            self->mIsOn = 1;
            break;
        case 1:
            self->mIsOn = 0;
            break;
        case 2:
            self->mForce = values[1] / 100.0f;
            self->mCount = values[2];
            if (self->mCount > kBubbles) {
                self->mCount = kBubbles;
            }
            self->mBurst = values[3];
            if (self->mBurst > kBubbles) {
                self->mBurst = kBubbles;
            }
            frames = 60.0f * (values[4] / 300.0f);
            if (frames) {
                self->mFade = 1.0f / frames;
            } else {
                self->mFade = 1.0f;
            }
            break;
        case 3:
            FoamBubblesSetPicture(self, values[1]);
            break;
        case 4:
            self->mRise = values[1] / 100.0f;
            break;
        default:
            return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

/* another picture, and sizes that go with it */
static void FoamBubblesSetPicture(FoamBubbles* self, s32 kind) {
    s32 small[2] = {0x19341, 0};
    s32 large[1] = {0xA202FE};
    s32 i;
    f32 least, angle, size;

    if (kind >= 2) {
        kind = 1;
    } else if (kind < 0) {
        kind = 0;
    }
    if (kind == 0) {
        self->mTexture = TextureFind(small[kind]);
        least = 5.0f;
    } else {
        self->mTexture = TextureFind(large[RandomBelow(1)]);
        least = 50.0f;
    }
    for (i = 0; i < kBubbles; i++) {
        angle = 6.2831874f * Random01();
        size = 2.0f * (least * Random01()) + least;
        self->mWidths[i] = (s32)(size * cosf(angle));
        self->mHeights[i] = (s32)(size * sinf(angle));
        self->mRises[i] = 5.0f;
        self->mRises[i] += self->mRises[i] * (size / least);
        self->mRises[i] *= self->mRise;
    }
    if (self->mTexture != NULL) {
        FoamBubblesMakeVertices(self->mPrim, self->mTexture, self);
    }
}

void* NewFoamBubbles(Matrix* matrix, const Vec4* offset, u32 color, f32 force) {
    FoamBubbles* self;

    if (matrix == NULL || offset == NULL) {
        return NULL;
    }
    self = ActorNew(6, kActorNoLowMemory, sizeof(FoamBubbles), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)FoamBubblesUpdate, (ActorFunc)FoamBubblesEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        FoamBubblesInit(self, matrix, offset, color, force);
        if (FoamBubblesMakePrim(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)FoamBubblesMessage);
    }
    return self;
}
