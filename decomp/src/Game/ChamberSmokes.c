#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/NameHash.h"
#include "Engine/Prim.h"
#include "Engine/Transform.h"
#include "Game/ChamberSmoke.h"
#include "Game/SmokePlume.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* The smoke of Game/ChamberSmoke.c with three puffs that turn and go with the wind. Its update ends the actor at once, so that nothing of
 * it is ever seen for longer than a frame. */

#define PI 3.1415937f

enum { kPuffs = 3, kPictures = 30 };

struct ChamberSmokes;
typedef s32 (*ChamberSmokesStep)(struct ChamberSmokes* self);

typedef struct ChamberSmokes {
    Actor mActor;                   /* 0x00 */
    Prim* mPrim;                    /* 0x30 */
    Texture* mTexture;              /* 0x34 */
    s32 mTime;                      /* 0x38  frames that are left */
    f32 mWidth, mHeight;            /* 0x3C  one of the pictures in the texture */
    f32 mScaleU, mScaleV;           /* 0x44 */
    Vec4 mVelocity;                 /* 0x4C */
    f32 mAngle;                     /* 0x5C  radians */
    s32 mPicture;                   /* 0x60 */
    s32 mFrames;                    /* 0x64 */
    f32 mSize;                      /* 0x68 */
    f32 mAlpha;                     /* 0x6C */
    ChamberSmokesStep mStep;        /* 0x70  1: it is over */
} ChamberSmokes;
CHECK_SIZEOF(ChamberSmokes, 0x74);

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

static s32 ChamberSmokesFade(ChamberSmokes* self) {
    Vec4* from;
    Vec4* to;
    PrimSprite* before;
    PrimSprite* sprite;
    s32 i, gone;
    Prim* prim;
    f32 u, v;
    s32 left, top;
    Vec4 wind;

    prim = self->mPrim;
    from = prim->mPoints[prim->mBuffer];
    before = prim->mVertices[prim->mBuffer];
    prim->mBuffer ^= 1;
    to = prim->mPoints[prim->mBuffer];
    sprite = prim->mVertices[prim->mBuffer];
    self->mAngle += PI / 360.0f;
    if (self->mAngle > PI / 2.0f) {
        self->mAngle = -PI;
    }
    self->mPicture++;
    if (self->mPicture >= kPictures) {
        self->mPicture = 0;
    }
    gone = 0;
    for (i = 0; i < kPuffs; i++) {
        /* The pointers stay where they are then, and the puffs after that one stand still. */
        if (sprite->a == 0) {
            gone++;
            continue;
        }
        PSVEC4Add(from, &self->mVelocity, to);
        VecNormalize(&lbl_7F47ED28, &wind);
        PSVEC4Scale(&wind, &wind, 2.0f);
        PSVEC4Add(to, &wind, to);
        sprite->mWidth = self->mSize * cosf(self->mAngle);
        sprite->mHeight = self->mSize * sinf(self->mAngle);
        Random();
        if ((f32)(before->a - 1) < 0.0f) {
            sprite->a = 0;
            sprite->mWidth = 0;
            sprite->mHeight = 0;
            continue;
        }
        sprite->a = before->a - 1;
        self->mSize += 1.0f;
        DARKEN(r)
        DARKEN(g)
        DARKEN(b)
        SET_PICTURE(sprite);
        to++;
        from++;
        before++;
        sprite++;
    }
    if (gone >= kPuffs) {
        return 1;
    }
    return 0;
}

static s32 ChamberSmokesLeave(ChamberSmokes* self) {
    Vec4* from;
    Vec4* to;
    PrimSprite* before;
    PrimSprite* sprite;
    s32 i;
    Prim* prim;
    f32 u, v;
    s32 left, top;

    prim = self->mPrim;
    from = prim->mPoints[prim->mBuffer];
    before = prim->mVertices[prim->mBuffer];
    prim->mBuffer ^= 1;
    to = prim->mPoints[prim->mBuffer];
    sprite = prim->mVertices[prim->mBuffer];
    for (i = 0; i < kPuffs; i++) {
        PSVEC4Add(from, &self->mVelocity, to);
        sprite->r = before->r + 2;
        sprite->g = before->g + 2;
        sprite->b = before->b + 2;
        self->mPicture++;
        if (self->mPicture >= kPictures) {
            self->mPicture = 0;
        }
        SET_PICTURE(sprite);
        to++;
        from++;
        before++;
        sprite++;
    }
    if (self->mTime-- <= 0) {
        self->mVelocity.x = 0.0f;
        self->mVelocity.y = 1.0f;
        self->mVelocity.z = 0.0f;
        self->mVelocity.w = 0.0f;
        self->mTime = self->mFrames;
        self->mStep = ChamberSmokesFade;
    }
    return 0;
}

static s32 ChamberSmokesBegin(ChamberSmokes* self) {
    self->mPrim->mHidden &= ~0x3000;
    self->mTime = self->mFrames / 2;
    self->mStep = ChamberSmokesLeave;
    return 0;
}

static void ChamberSmokesUpdate(ChamberSmokes* self) {
    ActorEnd(self);
    if (self->mStep(self)) {
        ActorEnd(self);
    }
}

static void ChamberSmokesEnd(ChamberSmokes* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
}

static s32 ChamberSmokesInit(ChamberSmokes* self, Matrix* at, Vec4* velocity, f32 size) {
    Prim* prim;
    Texture* texture;
    Vec4* point;
    PrimSprite* sprite;
    s32 i;
    f32 u, v;
    s32 left, top;
    Vec4 from;

    prim = self->mPrim = PrimNew(0xA0005, kPuffs, 1, 0);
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
    self->mSize = size;
    point = prim->mPoints[0];
    sprite = prim->mVertices[0];
    self->mPicture = (u32)Random() % kPictures;
    u = self->mPicture % 8 * (32.0f * self->mScaleU) + texture->mU;
    v = self->mPicture / 8 * (64.0f * self->mScaleV) + texture->mV;
    self->mAngle = PI * (180.0f * RandomBothWays()) / 360.0f;
    for (i = 0; i < kPuffs; i++) {
        from.x = 0.0f;
        from.y = 20.0f * RandomBothWays();
        from.z = 10.0f * RandomBothWays();
        TransformSet(at);
        TransformPoints(&from, point, 1);
        left = 4096.0f * u;
        top = 4096.0f * v;
        SET_CORNERS(sprite);
        sprite->mWidth = size * cosf(self->mAngle);
        sprite->mHeight = size * sinf(self->mAngle);
        sprite->r = 6;
        sprite->g = 6;
        sprite->b = 6;
        sprite->a = self->mAlpha;
        point++;
        sprite++;
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], kPuffs * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], kPuffs * sizeof(PrimSprite));
    self->mStep = ChamberSmokesBegin;
    prim->mHidden |= 0x3000;
    return 0;
}

void* NewChamberSmokes(Matrix* at, Vec4* velocity, s32 frames, f32 size, f32 alpha) {
    ChamberSmokes* self = ActorNew(8, kActorNoLowMemory, sizeof(ChamberSmokes), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)ChamberSmokesUpdate, (ActorFunc)ChamberSmokesEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mFrames = frames;
        self->mAlpha = alpha;
        if (ChamberSmokesInit(self, at, velocity, size) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
