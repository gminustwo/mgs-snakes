#include "Engine/Actor.h"
#include "Engine/Prim.h"
#include "Engine/System.h"
#include "Engine/Texture.h"
#include "Game/PairEffects.h"
#include "Game/PairMath.h"
#include "Runtime/String.h"

/* The flash at an end of a bolt (Game/Bolt.c): a square that fades. */

typedef struct BoltFlash {
    Actor mActor;                   /* 0x00 */
    Prim* mPrim;                    /* 0x30 */
    f32 mLife;                      /* 0x34 */
    f32 mTime;                      /* 0x38 */
    f32 mAlpha;                     /* 0x3C  at the start */
} BoltFlash;
CHECK_SIZEOF(BoltFlash, 0x40);

static void BoltFlashUpdate(BoltFlash* self) {
    Prim* prim = self->mPrim;
    PrimVertex* vertex;
    s32 alpha;
    s32 i;

    prim->mBuffer ^= 1;
    vertex = prim->mVertices[prim->mBuffer];
    self->mTime += 5.0f * lbl_7F47E5D0;
    if (self->mLife < self->mTime) {
        ActorEnd(self);
    } else {
        alpha = self->mAlpha * (1.0f - self->mTime / self->mLife);
        for (i = 0; i < 4; i++) {
            vertex->a = alpha;
            vertex++;
        }
    }
}

static void BoltFlashEnd(BoltFlash* self) {
    if (self->mPrim != NULL) {
        PrimDelete(self->mPrim);
    }
}

static Vec4 sCorners[4] = {
    {-0.5f, -0.5f, 0.0f, 1.0f},
    {0.5f, -0.5f, 0.0f, 1.0f},
    {-0.5f, 0.5f, 0.0f, 1.0f},
    {0.5f, 0.5f, 0.0f, 1.0f}
};

static s32 BoltFlashInit(BoltFlash* self, const Matrix* at, f32 size, u32 color) {
    s32 i;
    Prim* prim;
    Texture* texture;
    Vec4* point;
    const Vec4* corner;
    PrimVertex* vertex;

    texture = TextureFind(0x606825);
    prim = self->mPrim = PrimNew(0xA0002, 1, 4, 0);
    if (texture == NULL || prim == NULL) {
        return -1;
    }
    prim->mFlags |= 0xE000;
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    PairTranspose(&prim->mMatrix, at);
    point = prim->mPoints[0];
    vertex = prim->mVertices[0];
    corner = sCorners;
    for (i = 0; i < 4; i++) {
        s16 r = color & 0xFF;
        s16 g = color >> 8 & 0xFF;
        s16 b = color >> 16 & 0xFF;
        s16 a = color >> 24;

        PairScale(point, corner, size);
        vertex->r = r;
        vertex->g = g;
        vertex->b = b;
        vertex->a = a;
        vertex->u = 4096.0f * (0.5f + corner->x);
        vertex->v = 4096.0f * (0.5f + corner->y);
        vertex->q = 0x1000;
        if (i < 2) {
            vertex->mFlags = 0x8FFF;
        } else {
            vertex->mFlags = 0xFFF;
        }
        point++;
        corner++;
        vertex++;
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], 4 * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], 4 * sizeof(PrimVertex));
    return 0;
}

void* NewBoltFlash(const Matrix* at, f32 size, f32 life, u32 color) {
    BoltFlash* self = ActorNew(6, kActorNoLowMemory, sizeof(BoltFlash), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)BoltFlashUpdate, (ActorFunc)BoltFlashEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mLife = life;
        self->mTime = 0.0f;
        self->mAlpha = color >> 24;
        if (BoltFlashInit(self, at, size, color) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
