#include "Engine/Actor.h"
#include "Engine/Prim.h"
#include "Engine/System.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/EffectTools.h"
#include "Game/Map.h"
#include "Game/Situation.h"
#include "Game/SmokePlume.h"
#include "Game/Status.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* Something that flies through the air, falls and bounces, not seen itself: it leaves a trail of 128 puffs that turn dark, grow, and drift
   with the wind. The names are guesses. */

#define PI 3.1415937f
#define MAX(a, b) ((a) > (b) ? (a) : (b))

enum { kPieces = 8, kPiecePuffs = 16, kPuffs = kPieces * kPiecePuffs };

typedef struct SmokeSpurt {
    ActorListEnd mActor;            /* 0x000  as much as an actor that has no owner needs */
    Prim* mPrim;                    /* 0x020 */
    s32 mNext;                      /* 0x024 */
    s32 mLast;                      /* 0x028  the newest puff, -1: none */
    s32 mGrowth;                    /* 0x02C  of a puff in a frame */
    f32 mSize;                      /* 0x030 */
    f32 mSpread;                    /* 0x034  how far a puff is from the way */
    f32 mTurns[kPuffs];             /* 0x038  0 to 1: how a puff is turned, and how much of the wind it gets */
    f32 mAlphas[kPuffs];            /* 0x238 */
    Vec4 mPlace;                    /* 0x438 */
    Vec4 mVelocity;                 /* 0x448 */
    Angles mWindAngles;             /* 0x458  they and mWind follow the stage's wind slowly */
    Vec4 mWind;                     /* 0x460  only y: how strong */
    u8 x470_[0x10];
    s32 mFade;                      /* 0x480  a puff's alpha loses it in a frame */
    s32 mFirstAlpha;                /* 0x484  nobody here reads it */
    s32 mLeft;                      /* 0x488  puffs that still come */
    f32 mTime;                      /* 0x48C  since the last one, in frames */
    s32 mGrounds;                   /* 0x490 */
} SmokeSpurt;
CHECK_SIZEOF(SmokeSpurt, 0x494);

#define PUFF_ALPHA() (s32)(0.5f * (64.0f * (1.0f + Random01())))

static void SmokeSpurtUpdate(SmokeSpurt* self) {
    PrimSprite* sprite;
    PrimSprite* oldSprite;
    s32 gone;
    Prim* prim;
    f32 size;
    Vec4 way;
    f32* turn;
    f32* alpha;
    s32 buffer;
    Vec4* point;
    s32 i;
    Vec4* oldPoint;
    s32 grow;

    if (!GameStatus(0x80000000) && gPause != 0) {
        return;
    }
    if (lbl_7F47E5D0 < 0.01f) {
        return;
    }
    prim = self->mPrim;
    prim->mFlags &= ~0x3000;
    PrimUseTexture(prim, gTextureSet);
    prim->mBuffer ^= 1;
    buffer = prim->mBuffer;
    grow = self->mGrowth * lbl_7F47E5D0;
    self->mWind.z = self->mWind.x = 0.0f;
    size = lbl_80575900;
    if (size < 10.0f) {
        size = -10.0f;
    } else if (size > 100.0f) {
        size = -100.0f;
    } else {
        size = -size;
    }
    fn_7F1C6D38(&self->mWind.y, &size, 0.95f);
    fn_7F1C6D5C(&self->mWindAngles, &lbl_7F47ED38, 0.999f);
    TransformMake(&lbl_7F493220, &self->mWindAngles);
    TransformDirections(&self->mWind, &way, 1);
    way.y = 0.0f;
    PSVEC4Scale(&way, &way, lbl_7F47E5D0);
    turn = self->mTurns;
    alpha = self->mAlphas;
    point = prim->mPoints[buffer];
    oldPoint = prim->mPoints[1 - buffer];
    sprite = prim->mVertices[buffer];
    oldSprite = prim->mVertices[1 - buffer];
    gone = 0;
    for (i = 0; i < kPuffs; i++) {
        if (*alpha > 0.0f) {
            point->x = *turn * way.x + oldPoint->x;
            point->y = oldPoint->y;
            point->z = *turn * way.z + oldPoint->z;
            sprite->mWidth = oldSprite->mWidth + grow;
            sprite->mHeight = oldSprite->mHeight + grow;
            sprite->b = oldSprite->b < 0x22 ? 0x20 : oldSprite->b - 2;
            sprite->r = sprite->g = sprite->b;
            *alpha -= self->mFade * lbl_7F47E5D0;
            sprite->a = *alpha;
        } else {
            gone++;
            sprite->mWidth = 0;
            sprite->mHeight = 0;
            sprite->a = 0;
            sprite->b = 0;
            sprite->g = 0;
            sprite->r = 0;
            *alpha = 0.0f;
        }
        size = lbl_80556DEC + MAX((f32)sprite->mWidth, (f32)sprite->mHeight);
        if (point->y < size) {
            point->y = size;
        }
        alpha++;
        turn++;
        point++;
        oldPoint++;
        sprite++;
        oldSprite++;
    }
    self->mTime += lbl_7F47E5D0;
    if (self->mTime < 1.0f) {
        return;
    }
    self->mTime = 0.0f;
    if (self->mLeft > 0) {
        turn = &self->mTurns[self->mNext];
        alpha = &self->mAlphas[self->mNext];
        point = &prim->mPoints[buffer][self->mNext];
        sprite = &((PrimSprite*)self->mPrim->mVertices[buffer])[self->mNext];
        sprite->a = *alpha = PUFF_ALPHA();
        sprite->r = sprite->g = sprite->b = (Random() & 0x1F) + 0x60;
        *turn = Random01();
        if (Random() & 7) {
            sprite->mWidth = self->mSize * cosf(2.0f * PI * *turn);
            sprite->mHeight = self->mSize * sinf(2.0f * PI * *turn);
        } else {
            size = self->mSize * (2.0f + Random01());
            sprite->mWidth = size * cosf(2.0f * PI * *turn);
            sprite->mHeight = size * sinf(2.0f * PI * *turn);
        }
        self->mLeft--;
        self->mVelocity.x *= 0.995f;
        self->mVelocity.y *= 0.995f;
        self->mVelocity.z *= 0.995f;
        self->mVelocity.y += 0.8f * kGravity;
        fn_7F1C70E8(&self->mPlace, &self->mPlace, &self->mVelocity, 0.9f, self->mSize, self->mGrounds);
        point->x = self->mSpread * RandomBothWays() + self->mPlace.x;
        point->y = self->mSpread * RandomBothWays() + self->mPlace.y;
        point->z = self->mSpread * RandomBothWays() + self->mPlace.z;
        if (point->y < lbl_80556DEC + self->mSize) {
            point->y = lbl_80556DEC + self->mSize;
        }
        self->mLast = self->mNext;
        self->mNext++;
        if (self->mNext >= kPuffs) {
            self->mNext = 0;
        }
    } else if (gone >= kPuffs) {
        ActorEnd(self);
    }
}

static void SmokeSpurtEnd(SmokeSpurt* self) {
    if (self->mPrim != NULL) {
        PrimDelete(self->mPrim);
    }
}

static s32 SmokeSpurtMakePrim(SmokeSpurt* self, Prim* prim, Texture* texture, Vec4* at) {
    Vec4* point;
    PrimSprite* sprite;
    f32* alpha;
    s32 i, k;

    alpha = self->mAlphas;
    prim->mPriority = 30000;
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x44;
    point = prim->mPoints[0];
    sprite = prim->mVertices[0];
    for (i = 0; i < kPieces; i++) {
        for (k = 0; k < kPiecePuffs; k++) {
            *point++ = *at;
            sprite->u0 = 0;
            sprite->v0 = 0;
            sprite->u1 = 0x1000;
            sprite->v1 = 0x1000;
            sprite->mWidth = 0;
            sprite->mHeight = 0;
            sprite->b = 0;
            sprite->g = 0;
            sprite->r = 0;
            sprite->a = 0;
            sprite++;
            *alpha++ = 0.0f;
        }
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], kPuffs * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], kPuffs * sizeof(PrimSprite));
    return 1;
}

static s32 SmokeSpurtInit(SmokeSpurt* self, Vec4* at, Vec4* velocity, s32 count, f32 size) {
    Prim* prim;
    Texture* texture;

    self->mFirstAlpha = PUFF_ALPHA();
    self->mLast = -1;
    self->mTime = 0.0f;
    self->mGrounds = MapsGrounds(gTextureSet);
    self->mNext = 0;
    if (GameStatus(0x10000000)) {
        self->mLeft = count;
    } else {
        self->mLeft = count * 2 / 3;
    }
    self->mPlace = *at;
    self->mVelocity = *velocity;
    self->mSize = size * VecLength(velocity);
    self->mGrowth = 0.03f * self->mSize;
    self->mSpread = 0.25 * self->mSize;
    self->mFade = 1;
    texture = TextureFind(0x9695E3);
    prim = self->mPrim = PrimNew(0xE0000 | kPrimSpritesTurned, kPieces, kPiecePuffs, 0);
    if (prim == NULL) {
        return -1;
    }
    SmokeSpurtMakePrim(self, prim, texture, at);
    prim->mFlags |= 0xE000;
    self->mWindAngles.x = -Random() & 0x7FF;
    self->mWindAngles.y = Random() & 0xFFF;
    self->mWindAngles.z = 0;
    fn_7F1C6D5C(&self->mWindAngles, &lbl_7F47ED38, 0.8f);
    return 0;
}

/* count: puffs, two thirds of them outside of scenes */
void* NewSmokeSpurt(Vec4* at, Vec4* velocity, s32 count) {
    SmokeSpurt* self = ActorNew(10, 0x2000, sizeof(SmokeSpurt), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SmokeSpurtUpdate, (ActorFunc)SmokeSpurtEnd);
        if (SmokeSpurtInit(self, at, velocity, count, 2.5f) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

/* size: of a puff, for each unit of speed */
void* NewSmokeSpurtSized(Vec4* at, Vec4* velocity, s32 count, f32 size) {
    SmokeSpurt* self = ActorNew(10, 0x2000, sizeof(SmokeSpurt), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SmokeSpurtUpdate, (ActorFunc)SmokeSpurtEnd);
        if (SmokeSpurtInit(self, at, velocity, count, size) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
