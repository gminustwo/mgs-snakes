#include "Engine/Actor.h"
#include "Engine/NameHash.h"
#include "Engine/Prim.h"
#include "Engine/Transform.h"
#include "Game/ChamberSmoke.h"
#include "Sdk/MTX.h"

/* A puff of smoke ("smoke_msk") from a gun's chamber: it flies off for a moment, then rises, grows and gets darker. */

enum { kPictures = 30 };

struct ChamberSmoke;
typedef s32 (*ChamberSmokeStep)(struct ChamberSmoke* self);

typedef struct ChamberSmoke {
    Actor mActor;                   /* 0x00 */
    Prim* mPrim;                    /* 0x30 */
    Texture* mTexture;              /* 0x34 */
    s32 mTime;                      /* 0x38  frames that are left */
    f32 mWidth, mHeight;            /* 0x3C  one of the pictures in the texture */
    f32 mScaleU, mScaleV;           /* 0x44 */
    Vec4 mVelocity;                 /* 0x4C */
    u8 mKind;                       /* 0x5C */
    s32 mPicture;                   /* 0x60 */
    ChamberSmokeStep mStep;         /* 0x64  1: it is over */
} ChamberSmoke;
CHECK_SIZEOF(ChamberSmoke, 0x68);

/* Its part of the texture: eight pictures side by side, 32 x 64 each. All of that is then replaced by a part that stays the same. */
#define SET_PICTURE(sprite)                                                                     \
    u = self->mPicture % 8 * (32.0f * self->mScaleU) + self->mTexture->mU;                      \
    v = self->mPicture / 8 * (64.0f * self->mScaleV) + self->mTexture->mV;                      \
    left = 4096.0f * u;                                                                         \
    top = 4096.0f * v;                                                                          \
    SET_CORNERS(sprite)

#define SET_CORNERS(sprite)                                                                     \
    sprite->u0 = left;                                                                          \
    sprite->v0 = top;                                                                           \
    sprite->u1 = 4096.0f * (self->mWidth + u);                                                  \
    sprite->v1 = 4096.0f * (self->mHeight + v);                                                 \
    sprite->u0 = 0;                                                                             \
    sprite->v0 = 0;                                                                             \
    sprite->u1 = 0x200;                                                                         \
    sprite->v1 = 0x400

#define DARKEN(field)                                                                           \
    if (before->field - 1 < 0) {                                                                \
        sprite->field = 0;                                                                      \
    } else {                                                                                    \
        sprite->field = before->field - 1;                                                      \
    }

static s32 ChamberSmokeGrowSlowly(ChamberSmoke* self) {
    PrimSprite* before;
    PrimSprite* sprite;
    Prim* prim;
    Vec4* from;
    Vec4* to;
    f32 u, v;
    s32 left, top;

    prim = self->mPrim;
    from = prim->mPoints[prim->mBuffer];
    before = prim->mVertices[prim->mBuffer];
    prim->mBuffer ^= 1;
    to = prim->mPoints[prim->mBuffer];
    sprite = prim->mVertices[prim->mBuffer];
    PSVEC4Add(from, &self->mVelocity, to);
    sprite->mWidth = before->mWidth + 5;
    sprite->mHeight = before->mHeight + 5;
    DARKEN(r)
    DARKEN(g)
    DARKEN(b)
    self->mPicture++;
    if (self->mPicture >= kPictures) {
        self->mPicture = 0;
    }
    SET_PICTURE(sprite);
    if (self->mTime-- <= 0) {
        return 1;
    }
    return 0;
}

static s32 ChamberSmokeGrow(ChamberSmoke* self) {
    PrimSprite* before;
    PrimSprite* sprite;
    Prim* prim;
    Vec4* from;
    Vec4* to;
    f32 u, v;
    s32 left, top;

    prim = self->mPrim;
    from = prim->mPoints[prim->mBuffer];
    before = prim->mVertices[prim->mBuffer];
    prim->mBuffer ^= 1;
    to = prim->mPoints[prim->mBuffer];
    sprite = prim->mVertices[prim->mBuffer];
    PSVEC4Add(from, &self->mVelocity, to);
    sprite->mWidth = before->mWidth + 15;
    sprite->mHeight = before->mHeight + 15;
    DARKEN(r)
    DARKEN(g)
    DARKEN(b)
    self->mPicture++;
    if (self->mPicture >= kPictures) {
        self->mPicture = 0;
    }
    SET_PICTURE(sprite);
    if (self->mTime-- <= 0) {
        return 1;
    }
    return 0;
}

static s32 ChamberSmokeLeave(ChamberSmoke* self) {
    PrimSprite* sprite;
    PrimSprite* before;
    Prim* prim;
    Vec4* from;
    Vec4* to;
    f32 u, v;
    s32 left, top;

    prim = self->mPrim;
    from = prim->mPoints[prim->mBuffer];
    before = prim->mVertices[prim->mBuffer];
    prim->mBuffer ^= 1;
    to = prim->mPoints[prim->mBuffer];
    sprite = prim->mVertices[prim->mBuffer];
    PSVEC4Add(from, &self->mVelocity, to);
    sprite->r = before->r + 2;
    sprite->g = before->g + 2;
    sprite->b = before->b + 2;
    self->mPicture++;
    if (self->mPicture >= kPictures) {
        self->mPicture = 0;
    }
    SET_PICTURE(sprite);
    if (self->mTime-- <= 0) {
        self->mVelocity.x = 0.0f;
        self->mVelocity.y = 1.0f;
        self->mVelocity.z = 0.0f;
        self->mVelocity.w = 0.0f;
        self->mTime = 15;
        if (self->mKind == 0) {
            self->mStep = ChamberSmokeGrow;
        } else if (self->mKind == 1) {
            self->mStep = ChamberSmokeGrowSlowly;
        }
    }
    return 0;
}

static s32 ChamberSmokeBegin(ChamberSmoke* self) {
    self->mPrim->mHidden &= ~0x3000;
    self->mTime = 5;
    self->mStep = ChamberSmokeLeave;
    return 0;
}

static void ChamberSmokeUpdate(ChamberSmoke* self) {
    if (self->mStep(self)) {
        ActorEnd(self);
    }
}

static void ChamberSmokeEnd(ChamberSmoke* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
}

static s32 ChamberSmokeInit(ChamberSmoke* self, Vec4* at, Vec4* velocity, s32 kind, f32 size) {
    Prim* prim;
    Texture* texture;
    s32 left, top;
    Vec4* point;
    PrimSprite* sprite;
    Vec4* point2;
    f32 u, v;
    PrimSprite* sprite2;

    prim = self->mPrim = PrimNew(0xA0004, 1, 1, 0);
    if (prim == NULL) {
        return -1;
    }
    texture = self->mTexture = TextureFind(NameHash("smoke_msk"));
    if (texture == NULL) {
        return -1;
    }
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    self->mScaleU = texture->mScaleU / 255.0f;
    self->mScaleV = texture->mScaleV / 255.0f;
    self->mWidth = 31.0f * self->mScaleU;
    self->mHeight = 63.0f * self->mScaleV;
    self->mTime = 0;
    self->mVelocity = *velocity;
    self->mKind = kind;
    point = prim->mPoints[0];
    point2 = prim->mPoints[1];
    *point = *at;
    *point2 = *at;
    self->mPicture = (u32)Random() % kPictures;
    u = self->mPicture % 8 * (32.0f * self->mScaleU) + texture->mU;
    v = self->mPicture / 8 * (64.0f * self->mScaleV) + texture->mV;
    left = 4096.0f * u;
    top = 4096.0f * v;
    sprite = prim->mVertices[0];
    sprite2 = prim->mVertices[1];
    SET_CORNERS(sprite);
    sprite->mWidth = size;
    sprite->mHeight = size;
    sprite->r = 6;
    sprite->g = 6;
    sprite->b = 6;
    sprite->a = 0x80;
    SET_CORNERS(sprite2);
    sprite2->mWidth = size;
    sprite2->mHeight = size;
    sprite2->r = 6;
    sprite2->g = 6;
    sprite2->b = 6;
    sprite2->a = 0x80;
    self->mStep = ChamberSmokeBegin;
    prim->mHidden |= 0x3000;
    return 0;
}

void* NewChamberSmoke(Vec4* at, Vec4* velocity, s32 kind, f32 size) {
    ChamberSmoke* self = ActorNew(8, kActorNoLowMemory, sizeof(ChamberSmoke), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)ChamberSmokeUpdate, (ActorFunc)ChamberSmokeEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (ChamberSmokeInit(self, at, velocity, kind, size) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
