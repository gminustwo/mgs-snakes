#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/Prim.h"
#include "Engine/System.h"
#include "Engine/Texture.h"
#include "Game/PairEffects.h"
#include "Game/PairMath.h"
#include "Runtime/String.h"

/* Thirty-two puffs of dust: eight large ones fly apart from the ground in a ring, the others within it, the later ones less high. */

#define PI 3.1415937f                       /* the game's */
#define RANDOM_SIGN() (PairRandom() & 1 ? 1.0f : -1.0f)

enum { kLargePuffs = 8, kPuffs = 32 };

#define FALL -9.8f                          /* what the speed changes by in a unit of time */
#define FLIGHT 4.8f                         /* so long they take to get where they are sent */

typedef struct DustPuff {
    Vec4 mSpeed;                    /* 0x00 */
    f32 mTurn;                      /* 0x10  its width and height are the cosine and the sine */
    f32 mSpin;                      /* 0x14 */
} DustPuff;
CHECK_SIZEOF(DustPuff, 0x18);

typedef struct DustBlast {
    Actor mActor;                   /* 0x000 */
    Prim* mPrim;                    /* 0x030 */
    f32 mLife;                      /* 0x034 */
    f32 mTime;                      /* 0x038 */
    f32 mAlpha;                     /* 0x03C  at the start */
    DustPuff mPuffs[kPuffs];        /* 0x040 */
} DustBlast;
CHECK_SIZEOF(DustBlast, 0x340);

static void DustBlastUpdate(DustBlast* self) {
    Prim* prim = self->mPrim;
    f32 rest;
    s32 i;
    Vec4* point;
    Vec4* before;
    PrimSprite* sprite;
    DustPuff* puff;
    s32 alpha;
    f32 size;

    rest = 1.0f - self->mTime / self->mLife;
    alpha = self->mAlpha * rest;
    size = 60.0f * rest + 40.0f;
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
        if (i < kLargePuffs) {
            sprite->mWidth = size * cosf(puff->mTurn);
            sprite->mHeight = size * sinf(puff->mTurn);
        } else {
            sprite->mWidth = 40.0f * cosf(puff->mTurn);
            sprite->mHeight = 40.0f * sinf(puff->mTurn);
        }
        point++;
        before++;
        sprite++;
        puff++;
    }
    self->mTime += 5.0f * lbl_7F47E5D0;
    if (self->mLife <= self->mTime) {
        ActorEnd(self);
    }
}

static void DustBlastEnd(DustBlast* self) {
    if (self->mPrim != NULL) {
        PrimDelete(self->mPrim);
    }
}

static s32 DustBlastInit(DustBlast* self, const Matrix* at, f32 size, f32 height, u32 color) {
    Texture* texture;
    s32 r, g, b, a;
    s32 i;
    Prim* prim;
    Vec4* point;
    PrimSprite* sprite;
    DustPuff* puff;
    f32 sign, spin;

    prim = self->mPrim = PrimNew(0xA0005, 1, kPuffs, 0);
    if (prim == NULL) {
        return -1;
    }
    texture = TextureFind(0x507FDA);
    if (texture == NULL) {
        return -1;
    }
    prim->mFlags |= 0xE000;
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    PairTranspose(&prim->mMatrix, at);
    self->mAlpha = color >> 24;
    a = color >> 24;
    b = color >> 16 & 0xFF;
    g = color >> 8 & 0xFF;
    r = color & 0xFF;
    puff = self->mPuffs;
    point = prim->mPoints[0];
    sprite = prim->mVertices[0];
    for (i = 0; i < kPuffs; i++) {
        *point = lbl_7F493220;
        sprite->r = r;
        sprite->g = (s16)g;
        sprite->b = (s16)b;
        sprite->a = (s16)a;
        sprite->u0 = sprite->v0 = 0;
        sprite->u1 = sprite->v1 = 0x1000;
        puff->mTurn = PI * PairRandomBothWays();
        sign = RANDOM_SIGN();
        spin = PairRandom01();
        puff->mSpin = spin * (0.5f * sign) + 0.2f;
        if (i < kLargePuffs) {
            f32 angle;

            point->y = 50.0f;
            sprite->mWidth = 100.0f * cosf(puff->mTurn);
            sprite->mHeight = 100.0f * sinf(puff->mTurn);
            angle = 2.0f * PI * (i / 8.0f) - PI;
            puff->mSpeed.x = size * cosf(angle) / FLIGHT;
            puff->mSpeed.z = size * sinf(angle) / FLIGHT;
            puff->mSpeed.y = (0.2f * height - 0.5f * FALL * FLIGHT * FLIGHT) / FLIGHT;
            puff->mSpeed.w = 1.0f;
        } else {
            f32 angle;
            f32 part;

            part = (i - kLargePuffs) / 24.0f;
            angle = PI * PairRandomBothWays();
            sprite->mWidth = 40.0f * cosf(puff->mTurn);
            sprite->mHeight = 40.0f * sinf(puff->mTurn);
            puff->mSpeed.x = 0.3f * (size * cosf(angle)) / FLIGHT;
            puff->mSpeed.z = 0.3f * (size * sinf(angle)) / FLIGHT;
            puff->mSpeed.y = (height * (1.0f - part * part) - 0.5f * FALL * FLIGHT * FLIGHT) / FLIGHT;
            puff->mSpeed.w = 1.0f;
        }
        point++;
        sprite++;
        puff++;
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], kPuffs * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], kPuffs * sizeof(PrimSprite));
    return 0;
}

void* NewDustBlast(const Matrix* at, s32 life, f32 size, f32 height, u32 color) {
    DustBlast* self = ActorNew(6, kActorNoLowMemory, sizeof(DustBlast), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)DustBlastUpdate, (ActorFunc)DustBlastEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mLife = life;
        self->mTime = 0.0f;
        if (DustBlastInit(self, at, size, height, color) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
