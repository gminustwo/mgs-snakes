#include "Game/SmokePuffs.h"
#include "Engine/Actor.h"
#include "Engine/Prim.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Runtime/String.h"

/* Five puffs of smoke that grow and fade for a second, as in Game/TrackDust.c. Their picture is a film of 30, 8 to a row. */

enum { kPuffs = 5, kPictures = 30 };

typedef struct SmokePuffs {
    Actor mActor;                   /* 0x00 */
    Texture* mTexture;              /* 0x30 */
    Prim* mPrim;                    /* 0x34 */
    Matrix mPlace;                  /* 0x38 */
    s32 mAge;                       /* 0x78 */
    s32 mPictures[kPuffs];          /* 0x7C */
    f32 mPixelU, mPixelV;           /* 0x90 */
    f32 mWidth, mHeight;            /* 0x98  of a picture, 32 x 64 without the last pixel */
    s32 mHasAlpha;                  /* 0xA0 */
    s32 mAlpha;                     /* 0xA4 */
} SmokePuffs;
CHECK_SIZEOF(SmokePuffs, 0xA8);

static void SmokePuffsMove(SmokePuffs* self, Texture* texture) {
    Prim* prim = self->mPrim;
    PrimSprite* sprite = prim->mVertices[prim->mBuffer];
    s32 i;

    if (self->mAge > 12) {
        for (i = 0; i < kPuffs; i++) {
            if (sprite->a < 1) {
                sprite->a = 0;
            } else {
                sprite->a--;
            }
            sprite->mWidth += 10;
            sprite->mHeight += 10;
            sprite++;
        }
    } else if (self->mAge > 0) {
        for (i = 0; i < kPuffs; i++) {
            sprite->mWidth += 40;
            sprite->mHeight += 40;
            sprite++;
        }
    }
    if (self->mAge % 3 == 0) {
        s32* picture = self->mPictures;

        sprite = self->mPrim->mVertices[self->mPrim->mBuffer];
        for (i = 0; i < kPuffs; i++) {
            f32 u, v;

            *picture = (*picture + 1) % kPictures;
            u = *picture % 8 * (32.0f * self->mPixelU) + texture->mU;
            v = *picture / 8 * (64.0f * self->mPixelV) + texture->mV;
            sprite->u0 = (s32)(4096.0f * u);
            sprite->v0 = (s32)(4096.0f * v);
            sprite->u1 = (s32)(4096.0f * (self->mWidth + u));
            sprite->v1 = (s32)(4096.0f * (self->mHeight + v));
            sprite++;
            picture++;
        }
    }
}

static void SmokePuffsUpdate(SmokePuffs* self) {
    Prim* prim;

    if (self->mAge > 60) {
        ActorEnd(self);
        return;
    }
    prim = self->mPrim;
    PrimUseTexture(prim, gTextureSet);
    self->mPrim->mBuffer ^= 1;
    memcpy(prim->mVertices[prim->mBuffer], prim->mVertices[1 - prim->mBuffer], kPuffs * sizeof(PrimSprite));
    SmokePuffsMove(self, self->mTexture);
    self->mAge++;
}

static void SmokePuffsEnd(SmokePuffs* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
}

static void SmokePuffsPlace(SmokePuffs* self, Texture* texture, const Matrix* at) {
    Vec4* point = self->mPrim->mPoints[0];
    PrimSprite* sprite = self->mPrim->mVertices[0];
    s32* picture = self->mPictures;
    s32 i;

    for (i = 0; i < kPuffs; i++) {
        f32 u, v;

        point->x = 7.5f * Random01() + 33.5f;
        point->y = 720.0f * Random01() + -360.0f;
        point->z = 420.0f * Random01() + -207.5f;
        point->w = 1.0f;
        *picture = (u32)Random() % kPictures;
        u = *picture % 8 * (32.0f * self->mPixelU) + texture->mU;
        v = *picture / 8 * (64.0f * self->mPixelV) + texture->mV;
        sprite->u0 = (s32)(4096.0f * u);
        sprite->v0 = (s32)(4096.0f * v);
        sprite->u1 = (s32)(4096.0f * (self->mWidth + u));
        sprite->v1 = (s32)(4096.0f * (self->mHeight + v));
        sprite->mWidth = sprite->mHeight = (u32)Random() % 100 + 100;
        sprite->r = (Random() & 3) + 24;
        sprite->g = (Random() & 3) + 24;
        sprite->b = (Random() & 3) + 24;
        if (self->mHasAlpha == 0) {
            sprite->a = 48;
        } else if (self->mHasAlpha == 1) {
            sprite->a = self->mAlpha;
        }
        point++;
        sprite++;
        picture++;
    }
    point = self->mPrim->mPoints[0];
    TransformSet((Matrix*)at);
    TransformPoints(point, point, kPuffs);
}

static s32 SmokePuffsInit(SmokePuffs* self, const Matrix* at) {
    Prim* prim;
    Texture* texture;

    prim = self->mPrim = PrimNew(kPrimBlended | kPrimTextured | kPrimSprites, 1, kPuffs, 0);
    if (prim == NULL) {
        return -1;
    }
    texture = self->mTexture = TextureFind(0xF7C767);
    if (texture == NULL) {
        return -1;
    }
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    self->mPixelU = texture->mScaleU / 255.0f;
    self->mPixelV = texture->mScaleV / 255.0f;
    self->mWidth = 31.0f * self->mPixelU;
    self->mHeight = 63.0f * self->mPixelV;
    self->mAge = 0;
    SmokePuffsPlace(self, texture, at);
    memcpy(prim->mPoints[1], prim->mPoints[0], kPuffs * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], kPuffs * sizeof(PrimSprite));
    return 0;
}

void* NewSmoke(const Matrix* at) {
    SmokePuffs* self = ActorNew(6, kActorNoLowMemory, sizeof(SmokePuffs), 0);

    if (self != NULL) {
        self->mPlace = *at;
        self->mHasAlpha = 0;
        ActorSetFuncs(self, (ActorFunc)SmokePuffsUpdate, (ActorFunc)SmokePuffsEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (SmokePuffsInit(self, at) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

void* fn_7F1D3BDC(const Matrix* at, s32 alpha) {
    SmokePuffs* self = ActorNew(6, kActorNoLowMemory, sizeof(SmokePuffs), 0);

    if (self != NULL) {
        self->mPlace = *at;
        self->mHasAlpha = 1;
        self->mAlpha = alpha;
        ActorSetFuncs(self, (ActorFunc)SmokePuffsUpdate, (ActorFunc)SmokePuffsEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (SmokePuffsInit(self, at) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
