#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/Prim.h"
#include "Game/SceneSmoke.h"
#include "Game/SmokePlume.h"
#include "Runtime/String.h"

/* The smoke of a shot in a cutscene: five sprites that start one after the other with more and more speed, drift with the wind and fade. The
   first actor waits for the scene's messages and makes the second for each shot. */

typedef struct SceneSmoke {
    Actor mActor;                   /* 0x00 */
    s32 x30_;                       /* 0x30 */
    Matrix mMatrix;                 /* 0x34 */
    s32 mKind;                      /* 0x74 */
} SceneSmoke;
CHECK_SIZEOF(SceneSmoke, 0x78);

typedef struct ShotPuff {
    Vec4 mVelocity;                 /* 0x00 */
    s32 mAge;                       /* 0x10  frames; below 0 at first, nobody looks */
    s32 mPicture;                   /* 0x14 */
    u8 x18_[8];
} ShotPuff;
CHECK_SIZEOF(ShotPuff, 0x20);

enum { kPuffs = 5 };

typedef struct SmokeShot {
    Actor mActor;                   /* 0x00 */
    Prim* mPrim;                    /* 0x30 */
    Texture* mTexture;              /* 0x34 */
    ShotPuff mPuffs[kPuffs];        /* 0x38 */
    u8 xd8_[0x10];
    f32 mPixelU, mPixelV;           /* 0xE8  of the texture, 256 x 256 */
    f32 mWidth, mHeight;            /* 0xF0  one picture's, 31 x 63 of them */
    s32 mTime;                      /* 0xF8  frames */
    s32* mKind;                     /* 0xFC  its owner's */
    s32 mFlags;                     /* 0x100  1: it only grows */
    Matrix mMatrix;                 /* 0x104 */
} SmokeShot;
CHECK_SIZEOF(SmokeShot, 0x144);

static void SceneSmokeUpdate(SceneSmoke* self) {
}

static void SceneSmokeEnd(SceneSmoke* self) {
}

static s32 SceneSmokeInit(SceneSmoke* self) {
    return 0;
}

static s32 SceneSmokeMessage(void* data, s32 message, s32 value) {
    SceneSmoke* self = data;

    switch (message) {
    case 2:
        NewSmokeShot(&self->mMatrix, &self->mKind);
        break;
    case 0x8000:
        self->mMatrix = *(Matrix*)value;
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* NewSceneSmoke(const Matrix* at, s32 kind) {
    SceneSmoke* self = ActorNew(8, 0x2000, sizeof(SceneSmoke), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SceneSmokeUpdate, (ActorFunc)SceneSmokeEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        *(Matrix*)&self->x30_ = *at;            /* four bytes too early, and once more at the right place */
        self->mMatrix = *at;
        self->mKind = kind;
        if (SceneSmokeInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, SceneSmokeMessage);
    }
    return self;
}

/* A sprite's part of the texture: 8 x 4 pictures of 32 x 64 pixels. */
#define SET_PICTURE(self, sprite, texture, n)                                   \
    column = (n) % 8;                                                           \
    row = (n) / 8;                                                              \
    u = (s32)column * (32.0f * self->mPixelU) + texture->mU;                    \
    v = (s32)row * (64.0f * self->mPixelV) + texture->mV;                       \
    sprite->u0 = (s32)(4096.0f * u);                                            \
    sprite->v0 = (s32)(4096.0f * v);                                            \
    sprite->u1 = (s32)(4096.0f * (self->mWidth + u));                           \
    sprite->v1 = (s32)(4096.0f * (self->mHeight + v))

static void SmokeShotMove(SmokeShot* self, Texture* texture) {
    Prim* prim = self->mPrim;
    Vec4* point = prim->mPoints[prim->mBuffer];
    PrimSprite* sprite = prim->mVertices[prim->mBuffer];
    ShotPuff* puff = self->mPuffs;
    s32 i;
    f32 column, row, u, v;

    for (i = 0; i < kPuffs; i++) {
        PSVEC4Add(point, &puff->mVelocity, point);
        point->w = 1.0f;
        if (self->mFlags & 1) {
            sprite->mWidth += 7.0f;
            sprite->mHeight += 7.0f;
        } else {
            Vec4 by;
            Vec4 wind;

            PSVECScale(&lbl_7F47ED28, &wind, 0.25f);
            if (lbl_80575900 > 40.0f) {
                by.x = 2.0f * (wind.x / lbl_80575900);
                by.y = 2.0f * (wind.y / lbl_80575900);
                by.z = 2.0f * (wind.z / lbl_80575900);
            } else {
                by.x = wind.x / 20.0f;
                by.y = wind.y / 20.0f;
                by.z = wind.z / 20.0f;
            }
            PSVEC4Add(&puff->mVelocity, &by, &puff->mVelocity);
            sprite->mWidth += 12.0f;
            sprite->mHeight += 12.0f;
        }
        sprite->r = 0x2A;
        sprite->g = 0x2A;
        sprite->b = 0x2A;
        sprite->a--;
        SET_PICTURE(self, sprite, texture, puff->mPicture);
        puff->mAge++;
        point++;
        sprite++;
        puff++;
    }
}

static void SmokeShotUpdate(SmokeShot* self) {
    Prim* prim;

    if (self->mTime > 60) {
        ActorEnd(self);
    }
    prim = self->mPrim;
    if (*self->mKind == 0) {
        prim->mFlags |= 0x3000;
    } else {
        prim->mFlags &= ~0x3000;
    }
    PrimUseTexture(prim, gTextureSet);
    self->mPrim->mBuffer ^= 1;
    memcpy(prim->mPoints[prim->mBuffer], prim->mPoints[1 - prim->mBuffer], kPuffs * sizeof(Vec4));
    memcpy(prim->mVertices[prim->mBuffer], prim->mVertices[1 - prim->mBuffer], kPuffs * sizeof(PrimSprite));
    SmokeShotMove(self, self->mTexture);
    self->mTime++;
}

static void SmokeShotEnd(SmokeShot* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
}

static void SmokeShotStart(SmokeShot* self, Texture* texture) {
    Matrix matrix;
    Vec4 forward = {0.0f, 0.0f, 1.0f, 0.0f};
    Vec4 way;
    Vec4 step;
    Vec4* point;
    PrimSprite* sprite;
    ShotPuff* puff;
    s32 i;
    s32 column, row;
    f32 u, v;
    f32 speed = 2.0f;
    f32 rise = 0.0f;

    matrix = self->mMatrix;
    MatrixApply(&matrix, &forward, &way);
    VecNormalize(&way, &way);
    point = self->mPrim->mPoints[0];
    sprite = self->mPrim->mVertices[0];
    puff = self->mPuffs;
    for (i = 0; i < kPuffs; i++) {
        *point = self->mMatrix.mRow[3];
        point->w = 1.0f;
        PSVEC4Scale(&way, &step, speed);
        speed += 0.9f;
        rise += 0.7f;
        puff->mVelocity.x = step.x;
        puff->mVelocity.y = rise;
        puff->mVelocity.z = step.z;
        puff->mVelocity.w = 1.0f;
        puff->mAge = -i * 5;
        puff->mPicture = (u32)Random() % 30;
        SET_PICTURE(self, sprite, texture, puff->mPicture);
        sprite->mWidth = 20;
        sprite->mHeight = 20;
        sprite->r = 0x2A;
        sprite->g = 0x2A;
        sprite->b = 0x2A;
        sprite->a = 0x48;
        point++;
        sprite++;
        puff++;
    }
}

static s32 SmokeShotInit(SmokeShot* self) {
    Prim* prim;
    Texture* texture;

    prim = self->mPrim = PrimNew(0xA0004, 1, kPuffs, 0);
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
    self->mTime = 0;
    SmokeShotStart(self, texture);
    memcpy(prim->mPoints[1], prim->mPoints[0], kPuffs * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], kPuffs * sizeof(PrimSprite));
    return 0;
}

void* NewSmokeShot(const Matrix* at, s32* kind) {
    SmokeShot* self = ActorNew(6, kActorNoLowMemory, sizeof(SmokeShot), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SmokeShotUpdate, (ActorFunc)SmokeShotEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mMatrix = *at;
        self->mKind = kind;
        if (*kind == 2) {
            self->mFlags |= 1;
        }
        if (SmokeShotInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
