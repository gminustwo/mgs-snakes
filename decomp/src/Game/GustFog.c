#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/NameHash.h"
#include "Engine/Prim.h"
#include "Game/SceneGust.h"
#include "Runtime/String.h"

/* A row of puffs of fog that shoots along the ground, the farther the larger, then fades. A part of Game/SceneGust.c. */

typedef struct FogPuff {
    f32 x00_;                       /* 0x00  0 */
    f32 mLife;                      /* 0x04  this and the next are only set */
    f32 mLength;                    /* 0x08 */
    u8 xc_[4];
    Vec4 mVelocity;                 /* 0x10  only set */
    s16 mSize;                      /* 0x20 */
    f32 mAngle;                     /* 0x24  its width and height are the cosine and the sine */
    s16 x28_;                       /* 0x28  0 */
    f32 mGroundY;                   /* 0x2C  only set */
    s16 mIsPlaced;                  /* 0x30 */
} FogPuff;
CHECK_SIZEOF(FogPuff, 0x34);

typedef struct GustFog {
    Actor mActor;                   /* 0x00 */
    Prim* mPrim;                    /* 0x30 */
    Vec4 mWay;                      /* 0x34  length 1, level */
    u8 x44_[4];
    u32 mColor;                     /* 0x48 */
    u32 mFadeColor;                 /* 0x4C */
    Vec4 mPlace;                    /* 0x50 */
    Matrix mAt;                     /* 0x60 */
    s32 mFrames;                    /* 0xA0 */
    s32 mCount;                     /* 0xA4 */
    s32 xa8_;                       /* 0xA8  300 */
    Vec4 mReach;                    /* 0xAC  from the place to the last puff */
    s32 mTime;                      /* 0xBC  frames */
    s32 mFades;                     /* 0xC0 */
    FogPuff mPuffs[1];              /* 0xC4  mCount */
} GustFog;
CHECK_OFFSETOF(GustFog, mPuffs, 0xC4);

static void FogPuffStart(GustFog* self, FogPuff* puff) {
    puff->x00_ = 0.0f;
    puff->mAngle = 3.1415927f * Random01();
}

static void FogPuffSet(GustFog* self, FogPuff* puff) {
    PSVEC4Scale(&self->mWay, &puff->mVelocity, 250.0f);
    puff->mLife = self->mFrames;
    puff->mLength = puff->mLife;
    puff->mGroundY = self->mAt.mRow[3].y;
    puff->mSize = 0;
    puff->x28_ = 0;
}

static void GustFogPlace(GustFog* self) {
    Vec4 offset;
    Vec4 reach;
    s32 n;
    Vec4* point;
    Vec4* pointBefore;
    s32 count, i;
    f32 length, part;

    length = sqrtf(PSVECDotProduct(&self->mReach, &self->mReach));
    reach = self->mReach;
    PSVEC4Scale(&self->mReach, &self->mReach, 0.4f);
    count = length / 40.0f;
    if (count >= self->mCount) {
        count = self->mCount;
    }
    for (i = 0; i < count; i++) {
        n = i;
        if (i >= self->mCount) {
            n = i - self->mCount;
        }
        part = (f32)i / count;
        PSVEC4Scale(&reach, &offset, part);
        point = &self->mPrim->mPoints[self->mPrim->mBuffer][n];
        pointBefore = &self->mPrim->mPoints[1 - self->mPrim->mBuffer][n];
        PSVEC4Add(&self->mPlace, &offset, point);
        self->mPuffs[n].mSize = 400.0f * part + 100.0f;
        point->y += 0.05f * self->mPuffs[n].mSize;
        *pointBefore = *point;
        self->mPuffs[n].mIsPlaced = 1;
    }
}

static void GustFogUpdate(GustFog* self) {
    s32 i;
    FogPuff* puff;
    Vec4* point;
    Vec4* pointBefore;
    PrimSprite* sprite;
    PrimSprite* spriteBefore;       /* never moved on, so all puffs fade as the first one does: the game's mistake */
    s32 buffer;

    self->mPrim->mBuffer ^= 1;
    buffer = self->mPrim->mBuffer;
    point = self->mPrim->mPoints[buffer];
    pointBefore = self->mPrim->mPoints[1 - buffer];
    sprite = self->mPrim->mVertices[buffer];
    spriteBefore = self->mPrim->mVertices[1 - buffer];
    if (++self->mTime == 3) {
        self->mPrim->mAlpha = 0x44;
        self->mFades = 1;
    }
    for (i = 0; i < self->mCount; i++, point++, pointBefore++, sprite++) {
        puff = &self->mPuffs[i];
        if (puff->mIsPlaced == 1) {
            *point = *pointBefore;
            sprite->mWidth = puff->mSize * cosf(puff->mAngle);
            sprite->mHeight = puff->mSize * sinf(puff->mAngle);
            if (!self->mFades) {
                sprite->a = self->mColor >> 24;
                sprite->r = self->mColor;
                sprite->g = self->mColor >> 8;
                sprite->b = self->mColor >> 16;
            } else {
                sprite->a = 0.75f * spriteBefore->a;
                sprite->r = self->mFadeColor;
                sprite->g = self->mFadeColor >> 8;
                sprite->b = self->mFadeColor >> 16;
            }
        }
    }
}

static void GustFogEnd(GustFog* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
}

static s32 GustFogSetUp(GustFog* self, Prim* prim, Texture* texture) {
    Vec4 at;                        /* its w is never set */
    Vec4* point;
    PrimSprite* sprite;
    s32 i;
    s32 count;
    s32 n = 0;

    at.x = self->mAt.mRow[3].x;
    at.y = self->mAt.mRow[3].y;
    at.z = self->mAt.mRow[3].z;
    count = self->mCount;
    prim->mPriority = 1;
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    point = prim->mPoints[0];
    sprite = prim->mVertices[0];
    for (i = 0; i < count; i++) {
        *point = at;
        sprite->u0 = 0;
        sprite->v0 = 0;
        sprite->u1 = 0x1000;
        sprite->v1 = 0x1000;
        sprite->r = self->mColor;
        sprite->g = self->mColor >> 8;
        sprite->b = self->mColor >> 16;
        sprite->a = self->mColor >> 24;
        sprite->mWidth = 0;
        sprite->mHeight = 0;
        FogPuffStart(self, &self->mPuffs[n]);
        FogPuffSet(self, &self->mPuffs[n]);
        point++;
        sprite++;
        n++;
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], count * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], count * sizeof(PrimSprite));
    GustFogPlace(self);
    return 1;
}

static s32 GustFogInit(GustFog* self) {
    Prim* prim;
    Texture* texture;

    prim = self->mPrim = PrimNew(0xE0005, 1, self->mCount, 0);
    if (prim == NULL) {
        return -1;
    }
    texture = TextureFind(NameHash("fog02_msk"));
    GustFogSetUp(self, prim, texture);
    return 0;
}

static s32 GustFogMessage(void* data, s32 message, s32 value) {
    GustFog* self = data;

    switch (message) {
    case 0:
        ((GustFog*)data)->mPrim->mHidden &= ~kPrimHidden;
        ActorSetUpdate(self, (ActorFunc)GustFogUpdate);
        break;
    case 1:
        break;
    case 0x8000:
        self->mAt = *(Matrix*)value;
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* NewGustFog(const Matrix* at, s32 count, s32 frames, s32 color, s32 fadeColor) {
    Vec4 way = {0.0f, 0.0f, 1.0f, 0.0f};
    GustFog* self = ActorNew(9, kActorNoLowMemory, sizeof(GustFog) - sizeof(FogPuff) + count * sizeof(FogPuff), 0);

    if (self != NULL) {
        Matrix turn;

        ActorSetFuncs(self, (ActorFunc)GustFogUpdate, (ActorFunc)GustFogEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mAt = *at;
        turn = *at;
        turn.mRow[3].x = turn.mRow[3].y = turn.mRow[3].z = 0.0f;
        MatrixApply(&turn, &way, &self->mWay);
        self->mWay.y = 0.0f;
        VecNormalize(&self->mWay, &self->mWay);
        PSVEC4Scale(&self->mWay, &self->mReach, 2500.0f);
        self->mFrames = frames * 60 / 300;
        self->mColor = color;
        self->mFadeColor = fadeColor;
        self->mCount = count;
        self->xa8_ = 300;
        self->mPlace.x = at->mRow[3].x;
        self->mPlace.y = at->mRow[3].y;
        self->mPlace.z = at->mRow[3].z;
        if (GustFogInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, GustFogMessage);
    }
    return self;
}
