#include "Engine/Actor.h"
#include "Engine/Prim.h"
#include "Engine/System.h"
#include "Engine/Texture.h"
#include "Game/PairEffects.h"
#include "Game/PairMath.h"
#include "Runtime/String.h"

/* Sparks that fly apart from an end of a bolt (Game/Bolt.c), fast at first, and fade. */

#define PI 3.1415937f                       /* the game's */

typedef struct BoltSparks {
    Actor mActor;                   /* 0x00 */
    Prim* mPrim;                    /* 0x30 */
    s32 mCount;                     /* 0x34 */
    f32 mLife;                      /* 0x38 */
    f32 mTime;                      /* 0x3C */
    f32 mAlpha;                     /* 0x40  at the start */
    Vec4 mWays[1];                  /* 0x44  mCount: how far each flies */
} BoltSparks;
CHECK_SIZEOF(BoltSparks, 0x54);

static void BoltSparksUpdate(BoltSparks* self) {
    Prim* prim = self->mPrim;
    s32 i;
    s32 alpha;
    Vec4* point;
    Vec4* way = self->mWays;
    PrimSprite* sprite;
    f32 rest, spread;

    prim->mBuffer ^= 1;
    point = prim->mPoints[prim->mBuffer];
    sprite = prim->mVertices[prim->mBuffer];
    self->mTime += 5.0f * lbl_7F47E5D0;
    if (self->mLife < self->mTime) {
        ActorEnd(self);
    } else {
        rest = 1.0f - self->mTime / self->mLife;
        alpha = rest * (self->mAlpha * rest);
        spread = 1.0f - rest * rest;
        for (i = 0; i < self->mCount; i++) {
            PairScale(point, way, spread);
            sprite->a = alpha;
            point++;
            way++;
            sprite++;
        }
    }
}

static void BoltSparksEnd(BoltSparks* self) {
    if (self->mPrim != NULL) {
        PrimDelete(self->mPrim);
    }
}

static s32 BoltSparksInit(BoltSparks* self, const Matrix* at, s32 name, f32 reach, f32 size, u32 color) {
    s32 i;
    Prim* prim;
    Vec4* point;
    Vec4* way;
    PrimSprite* sprite;
    Texture* texture;

    texture = TextureFind(name);
    prim = self->mPrim = PrimNew(0xA0005, 1, self->mCount, 0);
    if (texture == NULL || prim == NULL) {
        return -1;
    }
    prim->mFlags |= 0xE000;
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    PairTranspose(&prim->mMatrix, at);
    point = prim->mPoints[0];
    sprite = prim->mVertices[0];
    way = self->mWays;
    for (i = 0; i < self->mCount; i++) {
        s16 r = color & 0xFF;
        s16 g = color >> 8 & 0xFF;
        s16 b = color >> 16 & 0xFF;
        s16 a = color >> 24;
        f32 wide, far, part, turn, other, amount;

        wide = size * (0.3f * PairRandom01() + 0.7f);
        part = PairRandom01();
        amount = reach * PairRandom01();
        far = amount * part;
        turn = PI * PairRandom01();
        other = PI * PairRandom01();
        *point = lbl_7F493220;
        sprite->r = r;
        sprite->g = g;
        sprite->b = b;
        sprite->a = a;
        sprite->u0 = 0;
        sprite->v0 = 0;
        sprite->u1 = 0x1000;
        sprite->v1 = 0x1000;
        sprite->mWidth = wide * cosf(turn);
        sprite->mHeight = wide * sinf(turn);
        way->x = far * cosf(turn);
        way->y = far * cosf(other);
        part = sinf(other);
        amount = far * sinf(turn);
        way->z = amount * part;
        way->w = 1.0f;
        point++;
        sprite++;
        way++;
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], self->mCount * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], self->mCount * sizeof(PrimSprite));
    return 0;
}

void* NewBoltSparks(const Matrix* at, s32 count, s32 texture, f32 reach, f32 size, f32 life, u32 color) {
    BoltSparks* self = ActorNew(6, kActorNoLowMemory, count * sizeof(Vec4) + (sizeof(BoltSparks) - sizeof(Vec4)), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)BoltSparksUpdate, (ActorFunc)BoltSparksEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mCount = count;
        self->mLife = life;
        self->mTime = 0.0f;
        self->mAlpha = color >> 24;
        if (BoltSparksInit(self, at, texture, reach, size, color) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
