#include "Engine/Actor.h"
#include "Engine/Prim.h"
#include "Engine/Transform.h"
#include "Game/Effects.h"
#include "Game/JeepSnake.h"
#include "Runtime/String.h"

/* A puff of gray dust behind a jeep's wheel: Game/BloodMist.c once more with another picture. */

typedef struct DustPuff {
    Actor mActor;                   /* 0x00 */
    Prim* mPrim;                    /* 0x30 */
    s32 mTime;                      /* 0x34  frames */
    s32 mLife;                      /* 0x38 */
    s32 mCount;                     /* 0x3C */
    s32 mAlpha;                     /* 0x40  at the start */
    f32 mSize;                      /* 0x44 */
} DustPuff;
CHECK_SIZEOF(DustPuff, 0x48);

static void DustPuffUpdate(DustPuff* self) {
    Prim* prim = self->mPrim;
    PrimSprite* sprite;
    PrimSprite* before;
    s32 i;

    PrimUseTexture(prim, gTextureSet);
    before = prim->mVertices[prim->mBuffer];
    self->mPrim->mBuffer ^= 1;
    if (JeepSnakeIsThere()) {
        Angles* step = JeepRoadStep();
        Vec4* point = self->mPrim->mPoints[prim->mBuffer];

        for (i = 0; i < self->mCount; i++) {
            point->x += step->x;
            point->y += step->y;
            point->z += step->z;
            point++;
        }
    }
    self->mTime++;
    if (self->mTime > self->mLife) {
        ActorEnd(self);
    } else if (self->mTime > 3) {
        sprite = prim->mVertices[prim->mBuffer];
        for (i = 0; i < self->mCount; i++) {
            sprite->mWidth = before->mWidth + 10.0f * self->mSize;
            sprite->mHeight = before->mHeight + 10.0f * self->mSize;
            if (before->a > 3) {
                sprite->a = before->a - 3;
            } else {
                sprite->a = 0;
            }
            sprite++;
            before++;
        }
    } else if (self->mTime > 1) {
        sprite = prim->mVertices[prim->mBuffer];
        for (i = 0; i < self->mCount; i++) {
            sprite->mWidth = before->mWidth + 50.0f * self->mSize;
            sprite->mHeight = before->mHeight + 50.0f * self->mSize;
            sprite++;
            before++;
        }
    }
}

static void DustPuffEnd(DustPuff* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
}

static void DustPuffFill(DustPuff* self, const Vec4* at, Texture* texture) {
    s32 i;
    Vec4* point = self->mPrim->mPoints[0];
    PrimSprite* sprite = self->mPrim->mVertices[0];

    point->x = at->x;
    point->y = at->y;
    point->z = at->z;
    point++;
    for (i = 1; i < self->mCount; i++) {
        point->x = at->x - self->mSize * (150.0f + 300.0f * Random01());
        point->y = at->y - self->mSize * (150.0f + 300.0f * Random01());
        point->z = at->z - self->mSize * (150.0f + 300.0f * Random01());
        point->w = 1.0f;
        point++;
    }
    for (i = 0; i < self->mCount; i++) {
        sprite->u0 = 0;
        sprite->v0 = 0;
        sprite->u1 = 0x1000;
        sprite->v1 = 0x1000;
        sprite->mWidth = sprite->mHeight = self->mSize * ((u32)Random() % 100 + 100);
        sprite->r = (Random() & 3) + 0x30;
        sprite->g = (Random() & 3) + 0x30;
        sprite->b = (Random() & 3) + 0x30;
        sprite->a = self->mAlpha;
        sprite++;
    }
}

static s32 DustPuffInit(DustPuff* self, const Vec4* at) {
    Texture* texture;
    Prim* prim;

    prim = self->mPrim = PrimNew(0xA0004, 1, self->mCount, 0);
    if (prim == NULL) {
        return -1;
    }
    texture = TextureFind(0xA79D6E);           /* "chi01_msk" */
    if (texture == NULL) {
        return -1;
    }
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    DustPuffFill(self, at, texture);
    memcpy(prim->mPoints[1], prim->mPoints[0], self->mCount * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], self->mCount * sizeof(PrimSprite));
    self->mTime = 0;
    return 0;
}

void* fn_7F1D2D04(const Vec4* at, s32 life, s32 alpha, s32 count, f32 size) {
    DustPuff* self = ActorNew(6, kActorNoLowMemory, sizeof(DustPuff), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)DustPuffUpdate, (ActorFunc)DustPuffEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mSize = size;
        self->mLife = life;
        self->mAlpha = alpha;
        self->mCount = count;
        if (DustPuffInit(self, at) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
