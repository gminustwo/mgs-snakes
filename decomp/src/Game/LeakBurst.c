#include "Engine/Actor.h"
#include "Engine/Prim.h"
#include "Engine/Scratchpad.h"
#include "Engine/Transform.h"
#include "Game/LeakEffects.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* Twelve bits that burst out of a hole and fall for half a second. Each corner has a speed of its own, so that they grow as they fly. */

enum { kBits = 12, kCorners = 4, kBurstFrames = 30, kAlpha = 48 };

typedef struct LeakBurst {
    Actor mActor;                   /* 0x000 */
    u8 x30_[4];
    Prim* mPrim;                    /* 0x034 */
    Matrix mMatrix;                 /* 0x038 */
    Vec4 mVelocities[kBits][kCorners];      /* 0x078 */
    s32 mTime;                      /* 0x378  frames left */
} LeakBurst;
CHECK_SIZEOF(LeakBurst, 0x37C);

/* What it puts in the scratchpad. */
typedef struct BurstWork {
    Vec4 mCorners[kCorners];        /* 0x00 */
    f32 u0, v0, u1, v1;             /* 0x40 */
} BurstWork;
CHECK_SIZEOF(BurstWork, 0x50);
#define kWork ((BurstWork*)&gScratchpad[0x840])

static void LeakBurstMove(LeakBurst* self) {
    Vec4* point = self->mPrim->mPoints[0];
    Vec4* velocity = self->mVelocities[0];
    s32 i, k;

    for (i = 0; i < kBits; i++) {
        for (k = 0; k < kCorners; k++) {
            PSVEC4Add(point, velocity, point);
            velocity->y += -1.0f;
            point++;
            velocity++;
        }
    }
}

static void LeakBurstUpdate(LeakBurst* self) {
    Prim* prim = self->mPrim;
    PrimVertex* vertex;
    s32 i, k;
    s32 alpha;

    if (self->mTime < 0) {
        prim->mFlags |= 0x3000;
        ActorEnd(self);
    }
    prim->mBuffer ^= 1;
    memcpy(prim->mPoints[prim->mBuffer], prim->mPoints[1 - prim->mBuffer], kBits * kCorners * sizeof(Vec4));
    LeakBurstMove(self);
    alpha = (u16)(self->mTime * kAlpha / kBurstFrames);
    vertex = prim->mVertices[prim->mBuffer];
    for (i = 0; i < kBits; i++) {
        for (k = 0; k < kCorners; k++) {
            vertex->a = alpha;
            vertex++;
        }
    }
    self->mTime--;
}

static void LeakBurstEnd(LeakBurst* self) {
    if (self->mPrim != NULL) {
        PrimDelete(self->mPrim);
    }
}

static void LeakBurstMake(LeakBurst* self, Texture* texture) {
    s32 k;
    Angles turn;
    Vec4* point;
    PrimVertex* vertex;
    Vec4* velocity;
    s32 i;
    f32 size;

    point = self->mPrim->mPoints[0];
    vertex = self->mPrim->mVertices[0];
    velocity = self->mVelocities[0];
    kWork->u0 = texture->mU;
    kWork->v0 = texture->mV;
    kWork->u1 = texture->mScaleU + texture->mU;
    kWork->v1 = texture->mScaleV + texture->mV;
    self->mMatrix.mRow[3].y += 20.0f;
    for (i = 0; i < kBits; i++) {
        for (k = 0; k < kCorners; k++) {
            *point++ = self->mMatrix.mRow[3];
        }
        size = 50.0f * (0.2f + 2.0f * Random01());
        kWork->mCorners[0].x = 0.0f;
        kWork->mCorners[0].y = 0.0f;
        kWork->mCorners[0].z = size;
        kWork->mCorners[1].x = 50.0f * (0.2f + Random01() / 4.0f);
        kWork->mCorners[1].y = 0.0f;
        kWork->mCorners[1].z = size / 2.0f;
        kWork->mCorners[2].x = -50.0f * (0.2f + Random01() / 4.0f);
        kWork->mCorners[2].y = 0.0f;
        kWork->mCorners[2].z = size / 2.0f;
        kWork->mCorners[3].x = 0.0f;
        kWork->mCorners[3].y = 0.0f;
        kWork->mCorners[3].z = size / 8.0f;
        TransformSet(&self->mMatrix);
        turn.x = -((u32)Random() % 0x300 + 0x280);
        turn.y = Random() & 0xFFF;
        turn.z = 0;
        TransformTurn(&turn);
        TransformDirections(kWork->mCorners, velocity, kCorners);
        velocity += kCorners;
        vertex->u = (s32)(4096.0f * kWork->u0);
        vertex->v = (s32)(4096.0f * kWork->v0);
        vertex->q = 0x1000;
        vertex->mFlags = 0x8FFF;
        vertex->r = 255;
        vertex->g = 255;
        vertex->b = 255;
        vertex->a = kAlpha;
        vertex++;
        vertex->u = (s32)(4096.0f * kWork->u1);
        vertex->v = (s32)(4096.0f * kWork->v0);
        vertex->q = 0x1000;
        vertex->mFlags = 0x8FFF;
        vertex->r = 255;
        vertex->g = 255;
        vertex->b = 255;
        vertex->a = kAlpha;
        vertex++;
        vertex->u = (s32)(4096.0f * kWork->u0);
        vertex->v = (s32)(4096.0f * kWork->v1);
        vertex->q = 0x1000;
        vertex->mFlags = 0xFFF;
        vertex->r = 255;
        vertex->g = 255;
        vertex->b = 255;
        vertex->a = kAlpha;
        vertex++;
        vertex->u = (s32)(4096.0f * kWork->u1);
        vertex->v = (s32)(4096.0f * kWork->v1);
        vertex->q = 0x1000;
        vertex->mFlags = 0xFFF;
        vertex->r = 255;
        vertex->g = 255;
        vertex->b = 255;
        vertex->a = kAlpha;
        vertex++;
    }
}

static s32 LeakBurstInit(LeakBurst* self, Matrix* at) {
    Prim* prim;
    Texture* texture;

    prim = self->mPrim = PrimNew(0xB0002, kBits, kCorners, 0);
    if (prim == NULL) {
        return -1;
    }
    texture = TextureFind(0x98909E);
    if (texture == NULL) {
        return -1;
    }
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x44;
    self->mMatrix = *at;
    self->mTime = kBurstFrames;
    LeakBurstMake(self, texture);
    memcpy(prim->mPoints[1], prim->mPoints[0], kBits * kCorners * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], kBits * kCorners * sizeof(PrimVertex));
    return 0;
}

void* fn_7F22CC28(Matrix* at) {
    LeakBurst* self = ActorNew(6, kActorNoLowMemory, sizeof(LeakBurst), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)LeakBurstUpdate, (ActorFunc)LeakBurstEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (LeakBurstInit(self, at) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
