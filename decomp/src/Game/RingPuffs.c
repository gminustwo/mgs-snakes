#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/Prim.h"
#include "Engine/System.h"
#include "Engine/Texture.h"
#include "Game/PairEffects.h"
#include "Game/PairMath.h"
#include "Runtime/String.h"

/* Sixteen puffs that fly apart from a ring, up and down again, while they fade. */

#define PI 3.1415937f                       /* the game's */
#define RANDOM_SIGN() (PairRandom() & 1 ? 1.0f : -1.0f)

enum { kPuffs = 16 };

#define FALL -3.6f                          /* what the speed changes by in a unit of time */
#define FLIGHT 6.0f                         /* so long they take to get where they are sent */

typedef struct RingPuff {
    Vec4 mSpeed;                    /* 0x00 */
    f32 mTurn;                      /* 0x10  its width and height are the cosine and the sine */
    f32 mSpin;                      /* 0x14 */
    f32 mSize;                      /* 0x18 */
} RingPuff;
CHECK_SIZEOF(RingPuff, 0x1C);

typedef struct RingPuffs {
    Actor mActor;                   /* 0x000 */
    Prim* mPrim;                    /* 0x030 */
    f32 mLife;                      /* 0x034 */
    f32 mTime;                      /* 0x038 */
    f32 mAlpha;                     /* 0x03C  at the start */
    RingPuff mPuffs[kPuffs];        /* 0x040 */
} RingPuffs;
CHECK_SIZEOF(RingPuffs, 0x200);

static void RingPuffsUpdate(RingPuffs* self) {
    Prim* prim = self->mPrim;
    f32 part;
    s32 i;
    Vec4* point;
    Vec4* before;
    PrimSprite* sprite;
    s32 alpha;
    RingPuff* puff;

    part = self->mTime / self->mLife;
    alpha = self->mAlpha * (1.0f - part);
    prim->mBuffer ^= 1;
    point = prim->mPoints[prim->mBuffer];
    before = prim->mPoints[1 - prim->mBuffer];
    sprite = prim->mVertices[prim->mBuffer];
    puff = self->mPuffs;
    for (i = 0; i < kPuffs; i++) {
        Vec4 step;

        puff->mSpeed.y += FALL * lbl_7F47E5D0;
        PairScale(&step, &puff->mSpeed, lbl_7F47E5D0);
        PairAdd(point, before, &step);
        sprite->a = alpha;
        puff->mTurn += puff->mSpin * lbl_7F47E5D0;
        if (PI < puff->mTurn) {
            puff->mTurn -= 2.0f * PI;
        } else if (puff->mTurn < -PI) {
            puff->mTurn += 2.0f * PI;
        }
        sprite->mWidth = puff->mSize * cosf(puff->mTurn);
        sprite->mHeight = puff->mSize * sinf(puff->mTurn);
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

#ifdef __MWERKS__
asm void PairScale(register Vec4* to, register const Vec4* from, register f32 scale) {
    nofralloc
    fmr f2, scale
    psq_l f0, 0(from), 0, 0
    psq_l f1, 8(from), 0, 0
    ps_muls0 f0, f0, f2
    ps_muls0 f1, f1, f2
    psq_st f0, 0(to), 0, 0
    psq_st f1, 8(to), 0, 0
    blr
}
#else
void PairScale(Vec4* to, const Vec4* from, f32 scale) {
    Vec4 v = {from->x * scale, from->y * scale, from->z * scale, from->w * scale};

    *to = v;
}
#endif

static void RingPuffsEnd(RingPuffs* self) {
    if (self->mPrim != NULL) {
        PrimDelete(self->mPrim);
    }
}

static s32 RingPuffsInit(RingPuffs* self, const Matrix* at, f32 size, f32 height, u32 color) {
    Texture* texture;
    s32 i;
    Prim* prim;
    Vec4* point;
    PrimSprite* sprite;
    RingPuff* puff;
    f32 angle;
    f32 sign, amount;

    prim = self->mPrim = PrimNew(0xA0005, 1, kPuffs, 0);
    if (prim == NULL) {
        return -1;
    }
    texture = TextureFind(0x434BDA);
    if (texture == NULL) {
        return -1;
    }
    prim->mFlags |= 0xE000;
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x44;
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

        angle = 2.0f * PI * (i / 16.0f) - PI;
        point->x = 0.2f * (size * cosf(angle));
        point->z = 0.2f * (size * sinf(angle));
        point->y = 0.0f;
        point->w = 1.0f;
        sprite->r = r;
        sprite->g = g;
        sprite->b = b;
        sprite->a = a;
        sprite->u0 = sprite->v0 = 0;
        sprite->u1 = sprite->v1 = 0x1000;
        puff->mSize = 40.0f * PairRandom01() + 20.0f;
        puff->mTurn = PI * PairRandomBothWays();
        sign = RANDOM_SIGN();
        amount = PairRandom01();
        puff->mSpin = amount * (0.7f * sign) + 0.3f;
        sprite->mWidth = 60.0f * cosf(puff->mTurn);
        sprite->mHeight = 60.0f * sinf(puff->mTurn);
        puff->mSpeed.x = size * cosf(angle) / FLIGHT;
        puff->mSpeed.z = size * sinf(angle) / FLIGHT;
        puff->mSpeed.y = (height * PairRandom01() - 0.5f * FALL * FLIGHT * FLIGHT) / FLIGHT;
        puff->mSpeed.w = 1.0f;
        point++;
        sprite++;
        puff++;
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], kPuffs * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], kPuffs * sizeof(PrimSprite));
    return 0;
}

void* NewRingPuffs(const Matrix* at, s32 life, f32 size, f32 height, u32 color) {
    RingPuffs* self = ActorNew(6, kActorNoLowMemory, sizeof(RingPuffs), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)RingPuffsUpdate, (ActorFunc)RingPuffsEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mLife = life;
        self->mTime = 0.0f;
        if (RingPuffsInit(self, at, size, height, color) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
