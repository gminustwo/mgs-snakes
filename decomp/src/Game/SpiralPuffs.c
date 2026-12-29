#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/Prim.h"
#include "Engine/System.h"
#include "Engine/Texture.h"
#include "Game/PairEffects.h"
#include "Game/PairMath.h"
#include "Runtime/String.h"

/* Sixteen puffs that spread and wind about the place they came from while they fade. */

#define PI 3.1415937f                       /* the game's */
#define RANDOM_SIGN() (PairRandom() & 1 ? 1.0f : -1.0f)

enum { kPuffs = 16 };

typedef struct SpiralPuff {
    f32 mWindY;                     /* 0x00  how often it goes round for each turn of the angle */
    f32 mWindX;                     /* 0x04 */
    f32 mTurn;                      /* 0x08  its width and height are the cosine and the sine */
    f32 mSpin;                      /* 0x0C */
    f32 mReach;                     /* 0x10  how far away it gets */
    f32 mSpeed;                     /* 0x14  upward */
    f32 mStart;                     /* 0x18  the angle at the bottom */
} SpiralPuff;
CHECK_SIZEOF(SpiralPuff, 0x1C);

typedef struct SpiralPuffs {
    Actor mActor;                   /* 0x000 */
    Prim* mPrim;                    /* 0x030 */
    f32 mLife;                      /* 0x034 */
    f32 mTime;                      /* 0x038 */
    f32 mAlpha;                     /* 0x03C  at the start */
    SpiralPuff mPuffs[kPuffs];      /* 0x040 */
} SpiralPuffs;
CHECK_SIZEOF(SpiralPuffs, 0x200);

static void SpiralPuffsUpdate(SpiralPuffs* self) {
    Prim* prim = self->mPrim;
    f32 part;
    s32 i;
    Vec4* point;
    Vec4* before;
    PrimSprite* sprite;
    SpiralPuff* puff;
    s32 alpha;
    f32 size;

    part = self->mTime / self->mLife;
    alpha = self->mAlpha * (1.0f - part);
    size = 140.0f * part + 60.0f;
    prim->mBuffer ^= 1;
    point = prim->mPoints[prim->mBuffer];
    before = prim->mPoints[1 - prim->mBuffer];
    sprite = prim->mVertices[prim->mBuffer];
    puff = self->mPuffs;
    for (i = 0; i < kPuffs; i++) {
        f32 reach = puff->mReach * part;
        f32 angle, first, second;

        puff->mSpeed += lbl_7F47E5D0 * (1.5f * PairRandom01() + -1.0f);
        point->y = puff->mSpeed * lbl_7F47E5D0 + before->y;
        angle = 0.03f * point->y + puff->mStart;
        while (PI < angle) {
            angle -= 2.0f * PI;
        }
        second = cosf(angle * puff->mWindX);
        first = reach * cosf(angle * puff->mWindY);
        point->x = first * second;
        second = sinf(angle * puff->mWindX);
        first = reach * sinf(angle * puff->mWindY);
        point->z = first * second;
        sprite->a = alpha;
        puff->mTurn += puff->mSpin * lbl_7F47E5D0;
        if (PI < puff->mTurn) {
            puff->mTurn -= 2.0f * PI;
        } else if (puff->mTurn < -PI) {
            puff->mTurn += 2.0f * PI;
        }
        sprite->mWidth = size * cosf(puff->mTurn);
        sprite->mHeight = size * sinf(puff->mTurn);
        point++;
        before++;
        puff++;
        sprite++;
    }
    self->mTime += 5.0f * lbl_7F47E5D0;
    if (self->mLife <= self->mTime) {
        ActorEnd(self);
    }
}

/* The bits of a float between 1 and 2. */
f32 PairRandom01(void) {
    u32 bits = (PairRandom() & 0x7FFFFF) | 0x3F800000;

    return *(f32*)&bits - 1.0f;
}

static void SpiralPuffsEnd(SpiralPuffs* self) {
    if (self->mPrim != NULL) {
        PrimDelete(self->mPrim);
    }
}

static s32 SpiralPuffsInit(SpiralPuffs* self, const Matrix* at, f32 size, u32 color) {
    Texture* texture;
    s32 i;
    Prim* prim;
    Vec4* point;
    PrimSprite* sprite;
    SpiralPuff* puff;
    f32 sign, amount;

    prim = self->mPrim = PrimNew(0xA0005, 1, kPuffs, 0);
    if (prim == NULL) {
        return -1;
    }
    texture = TextureFind(0xF7C767);
    if (texture == NULL) {
        return -1;
    }
    prim->mFlags |= 0xE000;
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x42;
    PairTranspose(&prim->mMatrix, at);
    self->mAlpha = color >> 24;
    puff = self->mPuffs;
    point = prim->mPoints[0];
    sprite = prim->mVertices[0];
    for (i = 0; i < kPuffs; i++) {
        s16 r = color & 0xFF;
        s16 g = color >> 8 & 0xFF;
        s16 b = color >> 16 & 0xFF;
        s16 a = color >> 24;

        *point = lbl_7F493220;
        sprite->r = r;
        sprite->g = g;
        sprite->b = b;
        sprite->a = a;
        sprite->u0 = sprite->v0 = 0;
        sprite->u1 = 0x200;
        sprite->v1 = 0x400;
        puff->mTurn = PI * PairRandomBothWays();
        sign = RANDOM_SIGN();
        amount = PairRandom01();
        puff->mSpin = amount * (0.1f * sign);
        puff->mReach = size * (0.7f * PairRandom01() + 0.3f);
        sign = RANDOM_SIGN();
        amount = PairRandom01();
        puff->mWindY = amount * (0.7f * sign) + 0.3f;
        sign = RANDOM_SIGN();
        amount = PairRandom01();
        puff->mWindX = amount * (0.7f * sign) + 0.3f;
        sprite->mWidth = 60.0f * cosf(puff->mTurn);
        sprite->mHeight = 60.0f * sinf(puff->mTurn);
        puff->mSpeed = 10.0f;
        puff->mStart = PI * PairRandomBothWays();
        point++;
        sprite++;
        puff++;
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], kPuffs * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], kPuffs * sizeof(PrimSprite));
    return 0;
}

void PairTranspose(Matrix* to, const Matrix* from) {
    MTX44Transpose(from, to);
}

void* NewSpiralPuffs(const Matrix* at, s32 life, f32 size, u32 color) {
    SpiralPuffs* self = ActorNew(6, kActorNoLowMemory, sizeof(SpiralPuffs), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SpiralPuffsUpdate, (ActorFunc)SpiralPuffsEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mLife = life;
        self->mTime = 0.0f;
        if (SpiralPuffsInit(self, at, size, color) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
