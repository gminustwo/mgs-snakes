#include "Game/LightTrail.h"
#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/Memory.h"
#include "Engine/Prim.h"
#include "Engine/Texture.h"
#include "Game/Camera.h"
#include "Game/EffectMath.h"
#include "Sdk/MTX.h"

/* A light with a trail of smaller ones that fade: the ninja's eye, and in cutscenes. Its times count 5 a frame. */

enum { kPiecePoints = 32, kForever = -1000 };

typedef struct TrailLight {
    Vec4 mPlace;                    /* 0x00 */
    f32 mSpeed;                     /* 0x10 */
    u8 x14_[4];
    s32 mAlpha;                     /* 0x18 */
    s32 mLife;                      /* 0x1C */
    f32 mFacing;                    /* 0x20  LightTrail.mFacing when it was made */
    s32 mWholeLife;                 /* 0x24 */
    struct TrailLight* mNext;       /* 0x28 */
} TrailLight;
CHECK_SIZEOF(TrailLight, 0x2C);

typedef struct LightTrail {
    Actor mActor;                   /* 0x00 */
    TrailLight* mMemory;            /* 0x30 */
    TrailLight* mUsed;              /* 0x34  the newest first */
    TrailLight* mFree;              /* 0x38 */
    s32 mCount;                     /* 0x3C  how many are used */
    Prim* mTrail;                   /* 0x40 */
    Prim* mLight;                   /* 0x44 */
    u8 x48_[4];
    Matrix mMatrix;                 /* 0x4C */
    Vec4 mPlace;                    /* 0x8C */
    Vec4 mBefore;                   /* 0x9C */
    s16 mLife;                      /* 0xAC */
    s16 mRate;                      /* 0xAE  new lights for each 16 millimeters, on top of 3 */
    s16 mPieces, mPoints;           /* 0xB0 */
    s16 mMostLife;                  /* 0xB4  of a trail's light */
    f32 mSize;                      /* 0xB8 */
    u8 xbc_[4];
    f32 mSpeed;                     /* 0xC0 */
    u32 mColor;                     /* 0xC4  0xAABBGGRR */
    u8 mIsLit;                      /* 0xC8 */
    f32 mFacing;                    /* 0xCC  1: it shines towards the camera, 0: away from it */
    u8 xd0_[0x10];
    s32 mFrames;                    /* 0xE0  until mAlpha is mAlphaTo */
    s32 mAllFrames;                 /* 0xE4 */
    s32 mAlphaTo;                   /* 0xE8 */
    s32 mAlphaFrom;                 /* 0xEC */
    s32 mAlpha;                     /* 0xF0 */
} LightTrail;
CHECK_SIZEOF(LightTrail, 0xF4);

/* over a trail's length, from its newest light */
static f32 sSizes[21] = {
    1.0f, 0.9f, 0.8f, 0.7f, 0.625f, 0.55f, 0.475f, 0.45f, 0.425f, 0.4f, 0.375f,
    0.35f, 0.325f, 0.3f, 0.275f, 0.25f, 0.225f, 0.2f, 0.175f, 0.15f, 0.0f
};
static f32 sAlphas[21] = {
    0.8f, 0.9f, 1.0f, 0.7f, 0.425f, 0.375f, 0.425f, 0.4f, 0.375f, 0.35f, 0.325f,
    0.3f, 0.275f, 0.25f, 0.225f, 0.2f, 0.175f, 0.15f, 0.125f, 0.1f, 0.0f
};

static void LightTrailDraw(LightTrail* self) {
    TrailLight* light = self->mUsed;
    TrailLight* before = NULL;
    s32 drawn = 0;
    PrimSprite* sprite = NULL;
    Vec4* point = NULL;
    s32 count = self->mCount;
    s32 left = count;
    s32 alpha = self->mAlpha;
    Vec4* lightPoint;
    PrimSprite* lightSprite;
    s32 buffer, k;

    if (light != NULL) {
        self->mTrail->mBuffer ^= 1;
        point = self->mTrail->mPoints[self->mTrail->mBuffer];
        sprite = self->mTrail->mVertices[self->mTrail->mBuffer];
    }
    while (light != NULL) {
        TrailLight* next = light->mNext;
        f32 part = (f32)(count - left) / (f32)count;
        f32 size = CurveAt(sSizes, part);
        f32 bright = CurveAt(sAlphas, part + (1.0f - light->mFacing));

        if (self->mIsLit == 1) {
            if (left <= 0) {
                light->mAlpha = 0;
            } else {
                light->mAlpha = (f32)alpha * bright;
            }
            *point++ = light->mPlace;
            for (k = 0; k < 1; k++) {       /* a sprite is one point */
                sprite->r = self->mColor;
                sprite->g = self->mColor >> 8;
                sprite->b = self->mColor >> 16;
                sprite->a = light->mAlpha;
                sprite->mWidth = self->mSize * size;
                sprite->mHeight = self->mSize * size;
                sprite++;
            }
            light->mLife -= 5.0f * EffectSpeed();
        } else {
            *point++ = lbl_7F493220;
            sprite->r = 0;
            sprite->g = 0;
            sprite->b = 0;
            sprite->a = 0;
            sprite->mWidth = 0;
            sprite->mHeight = 0;
            sprite++;
            light->mLife = -1;
        }
        if (light->mLife < 0) {
            if (before != NULL) {
                before->mNext = next;
            } else {
                self->mUsed = light->mNext;
            }
            light->mNext = self->mFree;
            self->mFree = light;
            self->mCount--;
        } else {
            before = light;
        }
        light = next;
        drawn++;
        left--;
    }
    if (drawn != 0) {
        for (; drawn < self->mPieces * self->mPoints; drawn++) {
            sprite->r = 0;
            sprite->g = 0;
            sprite->b = 0;
            sprite->a = 0;
            sprite++;
            *point++ = lbl_7F493220;
        }
        self->mTrail->mFlags &= ~0x1000;
    } else {
        self->mTrail->mFlags |= 0x1000;
    }
    self->mLight->mBuffer ^= 1;
    buffer = self->mLight->mBuffer;
    lightPoint = self->mLight->mPoints[buffer];
    lightSprite = self->mLight->mVertices[buffer];
    if (self->mIsLit == 1 && (self->mLife > 0 || self->mLife == kForever)) {
        f32 facing = 2.0f * (self->mFacing - 0.5f);

        *lightPoint = self->mPlace;
        lightSprite->r = self->mColor;
        lightSprite->g = self->mColor >> 8;
        lightSprite->b = self->mColor >> 16;
        if (facing < 0.0f) {
            lightSprite->a = 0;
            lightSprite->mWidth = 0;
            lightSprite->mHeight = 0;
        } else {
            lightSprite->a = (f32)self->mAlpha * self->mFacing;
            lightSprite->mWidth = 0.5f * self->mSize;
            lightSprite->mHeight = 0.5f * self->mSize;
        }
        self->mLight->mFlags &= ~0x1000;
    } else {
        *lightPoint = lbl_7F493220;
        lightSprite->r = 0;
        lightSprite->g = 0;
        lightSprite->b = 0;
        lightSprite->a = 0;
        lightSprite->mWidth = 0;
        lightSprite->mHeight = 0;
        self->mTrail->mFlags |= 0x1000;     /* mTrail again, not mLight */
    }
}

/* New lights on the way it has come since the last frame. */
static void LightTrailAdd(LightTrail* self) {
    s32 count, i;
    TrailLight* light;
    Camera* camera;
    Vec4 look, front, way;
    f32 y, x, z, xx, yy, zz, facing;

    if (self->mRate == 0) {
        return;
    }
    x = self->mPlace.x - self->mBefore.x;
    y = self->mPlace.y - self->mBefore.y;
    z = self->mPlace.z - self->mBefore.z;
    xx = x * x;
    yy = y * y;
    zz = z * z;
    x = sqrtf(xx + yy + zz) / 16.0f;
    count = x * self->mRate + 3.0f;
    camera = ViewGet(0);
    look.x = camera->mEye.x - camera->mTarget.x;
    look.y = camera->mEye.y - camera->mTarget.y;
    look.z = camera->mEye.z - camera->mTarget.z;
    look.w = 1.0f;
    VecNormalize(&look, &look);
    front = self->mMatrix.mRow[2];
    VecNormalize(&front, &front);
    facing = PSVECDotProduct(&front, &look);
    if (facing < 0.0f) {
        facing = (1.0f + facing) / 2.0f;
    } else {
        facing = facing / 2.0f + 0.5f;
    }
    self->mFacing = facing;
    for (i = 0; i < count; i++) {
        s32 life;

        light = self->mFree;
        if (light == NULL) {
            return;
        }
        self->mFree = light->mNext;
        light->mNext = self->mUsed;
        self->mUsed = light;
        PSVEC4Subtract(&self->mPlace, &self->mBefore, &way);
        PSVEC4Scale(&way, &light->mPlace, (f32)(i + 1) / (f32)count);
        PSVEC4Add(&light->mPlace, &self->mBefore, &light->mPlace);
        light->mSpeed = self->mSpeed;
        light->mAlpha = self->mAlpha;
        life = 5.0f * (1.0f + (f32)light->mAlpha / light->mSpeed);
        light->mLife = light->mWholeLife = life > self->mMostLife ? self->mMostLife : life;
        light->mFacing = facing;
        self->mCount++;
    }
}

static void LightTrailUpdate(LightTrail* self) {
    if (self->mIsLit == 1) {
        self->mBefore = self->mPlace;
    } else {
        self->mBefore = self->mMatrix.mRow[3];
    }
    self->mPlace = self->mMatrix.mRow[3];
    if (self->mFrames > 0) {
        self->mFrames -= 5.0f * EffectSpeed();
        self->mAlpha = (f32)(self->mAlphaTo - self->mAlphaFrom) * ((f32)(self->mAllFrames - self->mFrames) / (f32)self->mAllFrames)
            + (f32)self->mAlphaFrom;
    } else {
        self->mFrames = 0;
    }
    if (self->mLife < 0 && self->mLife != kForever) {
        self->mLife = -1;
    } else {
        LightTrailAdd(self);
        if (self->mLife != kForever) {
            self->mLife -= 5;
        }
    }
    LightTrailDraw(self);
}

static void LightTrailEnd(LightTrail* self) {
    if (self->mTrail != NULL) {
        self->mTrail = fn_7F1C6BB4(self->mTrail);
    }
    if (self->mLight != NULL) {
        self->mLight = fn_7F1C6BB4(self->mLight);
    }
    if (self->mMemory != NULL) {
        MemoryFreeLater(self->mMemory);
    }
}

static void TrailLightsLink(TrailLight* light, s32 count) {
    s32 i;

    for (i = 0; i < count - 1; i++) {
        light->mNext = light + 1;
        light++;
    }
    light->mNext = NULL;
}

/* both copies of one sprite: nothing to see, the whole picture */
#define CLEAR_SPRITE(sprite0, sprite1)          \
    sprite0->r = sprite1->r = 0;                \
    sprite0->g = sprite1->g = 0;                \
    sprite0->b = sprite1->b = 0;                \
    sprite0->a = sprite1->a = 0;                \
    sprite0->u0 = sprite1->u0 = 0;              \
    sprite0->v0 = sprite1->v0 = 0;              \
    sprite0->u1 = sprite1->u1 = 0x1000;         \
    sprite0->v1 = sprite1->v1 = 0x1000;         \
    sprite0->mWidth = sprite1->mWidth = 0;      \
    sprite0->mHeight = sprite1->mHeight = 0

static void LightTrailMakeSprites(Prim* prim, Texture* texture, s32 count) {
    s32 i, k;
    Vec4* point0 = prim->mPoints[0];
    Vec4* point1 = prim->mPoints[1];
    PrimSprite* sprite0 = prim->mVertices[0];
    PrimSprite* sprite1 = prim->mVertices[1];

    for (i = 0; i < count / kPiecePoints; i++) {
        for (k = 0; k < kPiecePoints; k++) {
            CLEAR_SPRITE(sprite0, sprite1);
            sprite0++;
            sprite1++;
            *point0++ = lbl_7F493220;
            *point1++ = lbl_7F493220;
        }
    }
}

static s32 LightTrailInit(LightTrail* self) {
    Texture* texture;
    Prim* prim;
    Texture* picture;
    Vec4* point0;
    Vec4* point1;
    PrimSprite* sprite0;
    PrimSprite* sprite1;

    texture = TextureFind(0x36D73B);
    if (self->mPieces * self->mPoints < 2) {
        return -1;
    }
    self->mMemory = GV_AllocMemory(sizeof(TrailLight) * self->mPieces * self->mPoints);
    if (self->mMemory == NULL) {
        return -1;
    }
    TrailLightsLink(self->mMemory, self->mPieces * self->mPoints);
    self->mUsed = NULL;
    self->mFree = self->mMemory;
    self->mCount = 0;
    prim = self->mTrail = PrimNew(kPrimBlended | kPrimTextured | 0x10000 | kPrimSprites, self->mPieces, self->mPoints, 0);
    if (prim == NULL) {
        return -1;
    }
    prim->mFlags |= 0x3000;
    prim->mFlags |= 0xE000;
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    LightTrailMakeSprites(prim, texture, self->mPieces * self->mPoints);
    picture = TextureFind(0xD30A3F);
    self->mLight = PrimNew(kPrimBlended | kPrimTextured | 0x10000 | kPrimSprites, 1, 1, 0);
    if (self->mLight == NULL) {
        return -1;
    }
    self->mLight->mFlags |= 0x3000;
    self->mLight->mFlags |= 0xE000;
    PrimSetTexture(self->mLight, picture);
    self->mLight->mAlpha = 0x48;
    point0 = self->mLight->mPoints[0];
    point1 = self->mLight->mPoints[1];
    sprite0 = self->mLight->mVertices[0];
    sprite1 = self->mLight->mVertices[1];
    CLEAR_SPRITE(sprite0, sprite1);
    *point0 = lbl_7F493220;
    *point1 = lbl_7F493220;
    return 0;
}

static s32 LightTrailMessage(LightTrail* self, s32 message, s32* words) {
    switch (message) {
    case 0:
        self->mRate = 1;
        self->mSize = words[1] / 100.0f;
        self->mLife = words[2];
        if (self->mLife <= 0 && self->mLife != kForever) {
            self->mLife = 1;
        }
        self->mMostLife = words[3];
        self->mSpeed = words[4] / 100.0f;
        self->mIsLit = 1;
        break;
    case 1:
        self->mIsLit = 0;
        break;
    case 2:
        self->mAlphaFrom = self->mAlpha;
        self->mAlphaTo = words[1];
        self->mAllFrames = self->mFrames = words[2];
        break;
    case 0x8000:
        self->mMatrix = *(Matrix*)words;
        break;
    default:
        return ActorDefaultMessage(self, message, (s32)words);
    }
    return 0;
}

void* NewLightTrail(const Matrix* at, s32 count, u32 color) {
    LightTrail* self = ActorNew(9, kActorNoLowMemory, sizeof(LightTrail), 0);

    if (self != NULL) {
        self->mLife = -1;
        self->mPieces = (count + kPiecePoints - 1) / kPiecePoints;
        self->mPoints = kPiecePoints;
        self->mMatrix = *at;
        self->mColor = color;
        self->mAlphaFrom = self->mAlphaTo = self->mAlpha = self->mColor >> 24;
        self->mAllFrames = self->mFrames = 0;
        self->mPlace = lbl_7F493220;
        self->mBefore = lbl_7F493220;
        self->mIsLit = 0;
        ActorSetFuncs(self, (ActorFunc)LightTrailUpdate, (ActorFunc)LightTrailEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (LightTrailInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)LightTrailMessage);
    }
    return self;
}
