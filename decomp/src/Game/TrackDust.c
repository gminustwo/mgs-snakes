#include "Game/TrackDust.h"
#include "Engine/Actor.h"
#include "Engine/Prim.h"
#include "Engine/Texture.h"
#include "Game/Effects.h"
#include "Runtime/String.h"

/* Five puffs of dust that grow and fade for a second. Their picture is a film of 30, 8 to a row. */

enum { kPuffs = 5, kPictures = 30 };

typedef struct TrackDust {
    Actor mActor;                   /* 0x00 */
    Texture* mTexture;              /* 0x30 */
    Prim* mPrim;                    /* 0x34 */
    s32 mAge;                       /* 0x38 */
    s32 mPictures[kPuffs];          /* 0x3C */
    f32 mPixelU, mPixelV;           /* 0x50  one of 256 */
    f32 mWidth, mHeight;            /* 0x58  of a picture, 32 x 64 without the last pixel */
} TrackDust;
CHECK_SIZEOF(TrackDust, 0x60);

static void TrackDustMove(TrackDust* self, Texture* texture) {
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

static void TrackDustUpdate(TrackDust* self) {
    Prim* prim;

    if (self->mAge > 60) {
        ActorEnd(self);
        return;
    }
    prim = self->mPrim;
    PrimUseTexture(prim, gTextureSet);
    self->mPrim->mBuffer ^= 1;
    memcpy(prim->mVertices[prim->mBuffer], prim->mVertices[1 - prim->mBuffer], kPuffs * sizeof(PrimSprite));
    TrackDustMove(self, self->mTexture);
    self->mAge++;
}

static void TrackDustEnd(TrackDust* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
}

static void TrackDustPlace(TrackDust* self, Texture* texture, Vec4* at, f32 size) {
    Vec4* point = self->mPrim->mPoints[0];
    PrimSprite* sprite = self->mPrim->mVertices[0];
    s32* picture = self->mPictures;
    s32 i;

    for (i = 0; i < kPuffs; i++) {
        f32 u, v;

        point->x = size * Random01() + at->x;
        point->y = size * Random01() + at->y;
        point->z = size * Random01() + at->z;
        point->w = 1.0f;
        *picture = (u32)Random() % kPictures;
        u = *picture % 8 * (32.0f * self->mPixelU);
        v = *picture / 8 * (64.0f * self->mPixelV);
        sprite->u0 = (s32)(4096.0f * u);
        sprite->v0 = (s32)(4096.0f * v);
        sprite->u1 = (s32)(4096.0f * (self->mWidth + u));
        sprite->v1 = (s32)(4096.0f * (self->mHeight + v));
        sprite->mWidth = sprite->mHeight = (u32)Random() % 100 + 100;
        sprite->r = (Random() & 3) + 24;
        sprite->g = (Random() & 3) + 24;
        sprite->b = (Random() & 3) + 24;
        sprite->a = 48;
        sprite++;
        point++;
        picture++;
    }
}

static s32 TrackDustInit(TrackDust* self, Vec4* at, f32 size) {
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
    self->mPixelU = 1.0f / 255.0f;
    self->mPixelV = 1.0f / 255.0f;
    self->mWidth = 31.0f * self->mPixelU;
    self->mHeight = 63.0f * self->mPixelV;
    self->mAge = 0;
    TrackDustPlace(self, texture, at, size);
    memcpy(prim->mPoints[1], prim->mPoints[0], kPuffs * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], kPuffs * sizeof(PrimSprite));
    return 0;
}

void* NewTrackDust(Vec4* at, f32 size) {
    TrackDust* self = ActorNew(6, kActorNoLowMemory, sizeof(TrackDust), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)TrackDustUpdate, (ActorFunc)TrackDustEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (TrackDustInit(self, at, size) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

void ExplodeAt(Vec4* at) {
    fn_7F23ADAC(at, 0, 5000, 7500, 5000, 0, 9, 9);
}
