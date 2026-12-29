#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Matrix.h"
#include "Engine/NameHash.h"
#include "Engine/Prim.h"
#include "Engine/Texture.h"
#include "Game/Glint.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* A small gleam above a place, for three frames ("kirari", a glitter). Its picture has a drawing for each in a quarter of it. */

enum { kGlintFrames = 3 };

typedef struct Glint {
    Actor mActor;                   /* 0x00 */
    Prim* mPrim;                    /* 0x30 */
    Texture* mTexture;              /* 0x34 */
    Vec4 mPlace;                    /* 0x38 */
    s32 mFrame;                     /* 0x48 */
} Glint;
CHECK_SIZEOF(Glint, 0x4C);

static void GlintUpdate(Glint* self) {
    Vec4* point;
    PrimSprite* sprite;
    Vec4 way;

    PrimUseTexture(self->mPrim, gTextureSet);
    self->mPrim->mBuffer ^= 1;
    point = self->mPrim->mPoints[self->mPrim->mBuffer];
    sprite = self->mPrim->mVertices[self->mPrim->mBuffer];
    /* 10 cm nearer to the eye */
    PSVEC4Subtract(&gChannels[kChannelMain].mCamera.mRow[3], &self->mPlace, &way);
    VecNormalize(&way, &way);
    PSVECScale(&way, &way, 100.0f);
    PSVEC4Add(&self->mPlace, &way, point);
    switch (self->mFrame) {
    case 0:
        sprite->u0 = 0;
        sprite->v0 = 0;
        sprite->u1 = 0x800;
        sprite->v1 = 0x800;
        break;
    case 1:
        sprite->u0 = 0x800;
        sprite->v0 = 0;
        sprite->u1 = 0x1000;
        sprite->v1 = 0x800;
        break;
    case 2:
        sprite->u0 = 0;
        sprite->v0 = 0x800;
        sprite->u1 = 0x800;
        sprite->v1 = 0x1000;
        break;
    }
    if (++self->mFrame >= kGlintFrames) {
        ActorEnd(self);
    }
}

static void GlintEnd(Glint* self) {
    if (self->mPrim != NULL) {
        self->mPrim = fn_7F1C6BB4(self->mPrim);
    }
}

static s32 GlintMakePrim(Glint* self, Prim* prim, Texture* texture) {
    Vec4* point;
    PrimSprite* sprite;

    prim->mPriority = 0;
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    point = prim->mPoints[0];
    sprite = prim->mVertices[0];
    *point = self->mPlace;
    sprite->u0 = 0;
    sprite->v0 = 0;
    sprite->u1 = 0x800;
    sprite->v1 = 0x800;
    sprite->r = 0x80;
    sprite->g = 0x80;
    sprite->b = 0x80;
    sprite->a = 0x30;
    sprite->mWidth = 70;
    sprite->mHeight = 70;
    memcpy(prim->mPoints[1], prim->mPoints[0], sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], sizeof(PrimSprite));
    prim->mFlags |= 0xE000;
    return 1;
}

static s32 GlintInit(Glint* self, Vec4* place) {
    Prim* prim;

    self->mPlace = *place;
    self->mPlace.y += 350.0f;
    self->mFrame = 0;
    prim = self->mPrim = PrimNew(kPrimBlended | kPrimTextured | kPrimSprites, 1, 1, 0);
    if (prim == NULL) {
        return -1;
    }
    self->mTexture = TextureFind(NameHash("kirari_alp_ovl"));
    GlintMakePrim(self, prim, self->mTexture);
    return 0;
}

void* NewGlint(Vec4* place) {
    Glint* self = ActorNew(9, kActorNoLowMemory, sizeof(Glint), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)GlintUpdate, (ActorFunc)GlintEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (GlintInit(self, place) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
