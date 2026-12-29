#include "Engine/Actor.h"
#include "Engine/Prim.h"
#include "Engine/System.h"
#include "Engine/Texture.h"
#include "Game/CurveTools.h"
#include "Game/SmokeWisps.h"
#include "Runtime/String.h"

/* Two puffs of smoke that rise from a place and sway. They come within some frames and go again as fast; then the actor ends. */

enum { kWisps = 2, kPictures = 30, kPicturesInRow = 8 };

typedef struct SmokeWisps {
    Actor mActor;                   /* 0x00 */
    Prim* mPrim;                    /* 0x30 */
    Texture* mTexture;              /* 0x34 */
    Matrix mPlace;                  /* 0x38 */
    Vec4 mPoints[kWisps];           /* 0x78  w isn't set */
    f32 mAlphas[kWisps];            /* 0x98 */
    s8 mComes[kWisps];              /* 0xA0  0: it goes */
    u16 mSwayX[kWisps];             /* 0xA2  degrees */
    u16 mSwayZ[kWisps];             /* 0xA6 */
    f32 mRed, mGreen, mBlue;        /* 0xAC */
    f32 mAlpha;                     /* 0xB8  the most, and how many frames it takes */
    f32 mSize;                      /* 0xBC  mm */
} SmokeWisps;
CHECK_SIZEOF(SmokeWisps, 0xC0);

static void SmokeWispsMove(SmokeWisps* self) {
    s32 i;

    for (i = 0; i < kWisps; i++) {
        self->mPoints[i].y += 2.0f * lbl_7F47E5D0;
        self->mSwayX[i] += 2.0f;
        self->mSwayZ[i] += 2.0f;
        self->mPoints[i].x += SinDegrees(&self->mSwayX[i]);
        self->mPoints[i].z += SinDegrees(&self->mSwayZ[i]);
        if (self->mComes[i]) {
            self->mAlphas[i] += lbl_7F47E5D0;
            if (self->mAlphas[i] > self->mAlpha) {
                self->mAlphas[i] = self->mAlpha;
                self->mComes[i] = 0;
            }
        } else {
            self->mAlphas[i] -= lbl_7F47E5D0;
            if (self->mAlphas[i] < 0.0f) {
                self->mAlphas[i] = 0.0f;
                ActorEnd(self);
            }
        }
    }
}

static void SmokeWispsUpdate(SmokeWisps* self) {
    PrimSprite* sprite;
    Vec4* point;
    s32 i, buffer;

    self->mPrim->mBuffer ^= 1;
    buffer = self->mPrim->mBuffer;
    SmokeWispsMove(self);
    sprite = self->mPrim->mVertices[buffer];
    point = self->mPrim->mPoints[buffer];
    for (i = 0; i < kWisps; i++) {
        point->x = self->mPoints[i].x;
        point->y = self->mPoints[i].y;
        point->z = self->mPoints[i].z;
        point++;
        sprite->a = self->mAlphas[i];
        sprite++;
    }
}

static void SmokeWispsEnd(SmokeWisps* self) {
    self->mPrim = EffectPrimEnd(self->mPrim);
}

static s32 SmokeWispsInit(SmokeWisps* self, const Matrix* place, u32 color, f32 size) {
    s32 i;

    self->mPlace = *place;
    self->mRed = (s32)(color & 0xFF);
    self->mGreen = (s32)(color >> 8 & 0xFF);
    self->mBlue = (s32)(color >> 16 & 0xFF);
    self->mAlpha = (s32)(color >> 24);
    for (i = 0; i < kWisps; i++) {
        self->mPoints[i].x = place->mRow[3].x;
        self->mPoints[i].y = place->mRow[3].y;
        self->mPoints[i].z = place->mRow[3].z;
        self->mAlphas[i] = 0.0f;
        self->mSwayX[i] = RandomDegrees();
        self->mSwayZ[i] = RandomDegrees();
        self->mComes[i] = 1;
    }
    self->mSize = 100.0f * size;
    return 0;
}

static s32 SmokeWispsMakeVertices(Prim* prim, Texture* texture, SmokeWisps* self) {
    Vec4* point;
    PrimSprite* sprite;
    s32 i;
    f32 angle, pixelU, pixelV, u, v, picture, part;

    prim->mPriority = 0;
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    point = prim->mPoints[0];
    sprite = prim->mVertices[0];
    for (i = 0; i < kWisps; i++) {
        point->x = 0.0f;
        point->y = 0.0f;
        point->z = 0.0f;
        angle = 6.2831874f * Random01();
        sprite->mWidth = self->mSize * cosf(angle);
        sprite->mHeight = self->mSize * sinf(angle);
        picture = RandomBelow(kPictures);
        u = (s32)picture % kPicturesInRow * (32.0f * (pixelU = texture->mScaleU / 255.0f)) + texture->mU;
        v = (s32)picture / kPicturesInRow * (64.0f * (pixelV = texture->mScaleV / 255.0f)) + texture->mV;
        sprite->u0 = ToTexCoord(u);
        sprite->v0 = ToTexCoord(v);
        part = 31.0f * pixelU;
        sprite->u1 = ToTexCoord(part + u);
        part = 63.0f * pixelV;
        sprite->v1 = ToTexCoord(part + v);
        sprite->r = self->mRed;
        sprite->g = self->mGreen;
        sprite->b = self->mBlue;
        sprite->a = self->mAlpha;
        point++;
        sprite++;
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], kWisps * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], kWisps * sizeof(PrimSprite));
    return 1;
}

static s32 SmokeWispsMakePrim(SmokeWisps* self) {
    Prim* prim;
    Texture* texture;

    prim = self->mPrim = PrimNew(0xA0005, kWisps, 1, 0);
    if (prim == NULL) {
        return -1;
    }
    texture = self->mTexture = TextureFind(0xF7C767);
    if (texture == NULL) {
        return -1;
    }
    SmokeWispsMakeVertices(prim, texture, self);
    prim->mFlags |= 0xE000;
    return 0;
}

void* NewSmokeWisps(const Matrix* place, u32 color, f32 size) {
    SmokeWisps* self = ActorNew(6, kActorNoLowMemory, sizeof(SmokeWisps), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SmokeWispsUpdate, (ActorFunc)SmokeWispsEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (SmokeWispsInit(self, place, color, size) < 0) {
            return NULL;
        }
        if (SmokeWispsMakePrim(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
