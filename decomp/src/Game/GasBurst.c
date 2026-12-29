#include "Engine/Actor.h"
#include "Engine/Prim.h"
#include "Engine/Transform.h"
#include "Game/Effects.h"
#include "Game/WaterEffects.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* 64 puffs ("bombgas6") that burst out of a place in four heaps, grow, slow down and fade: a part of the explosion that makes a column of
   water. */

#define PI 3.1415937f

enum { kPuffs = 64, kHalf = 32, kHeap = 16 };

typedef struct GasBurst {
    Actor mActor;                   /* 0x000 */
    u8 x30_[8];
    Vec4 mPlace;                    /* 0x038 */
    f32 mSize;                      /* 0x048 */
    s32 mGrowth;                    /* 0x04C  of each puff in a frame */
    s32 mLeft;                      /* 0x050  frames */
    s32 mTime;                      /* 0x054  how long it lasts */
    Vec4 mSpeed[kPuffs];            /* 0x058 */
    Prim* mPrim;                    /* 0x458 */
} GasBurst;
CHECK_SIZEOF(GasBurst, 0x45C);

static void GasBurstUpdate(GasBurst* self) {
    Vec4* point;
    Vec4* points;
    Vec4* before;
    s32 i;
    Prim* prim = self->mPrim;
    Vec4* speed;
    s32 alpha, half;
    PrimSprite* sprite;

    prim->mHidden &= ~0x3000;
    PrimUseTexture(prim, gTextureSet);
    prim->mBuffer ^= 1;
    alpha = (self->mLeft << 5) / self->mTime;
    points = prim->mPoints[prim->mBuffer];
    before = prim->mPoints[1 - prim->mBuffer];
    sprite = prim->mVertices[prim->mBuffer];
    speed = self->mSpeed;
    for (half = 0; half < 2; half++) {
        memcpy(points, before, kHalf * sizeof(Vec4));
        point = points;
        for (i = 0; i < kHalf; i++) {
            s32 a = alpha - (i >> 2);

            if (a < 0) {
                sprite->a = 0;
                sprite->mWidth = 0;
                sprite->mHeight = 0;
            } else {
                sprite->a = a;
                sprite->mWidth += self->mGrowth;
                sprite->mHeight += self->mGrowth;
                point->x += speed->x;
                point->y += speed->y;
                point->z += speed->z;
                speed->x *= 0.97f;
                speed->y *= 0.97f;
                speed->z *= 0.97f;
            }
            speed++;
            point++;
            sprite++;
        }
        points += kHalf;
        before += kHalf;
    }
    if (self->mLeft-- < 0) {
        ActorEnd(self);
    }
}

static void GasBurstEnd(GasBurst* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
}

static s32 GasBurstFill(GasBurst* self, Prim* prim, Texture* texture) {
    Vec4* points0;
    Vec4* points1;
    Vec4* point;
    Vec4* speed;
    Angles turn;
    PrimSprite* sprite0;
    PrimSprite* sprite1;
    Vec4 middle;
    s32 half, heap, i, r, g, b;
    f32 radius, width;
    Vec4 out;
    f32 push;

    prim->mPriority = -10000;
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x44;
    radius = 0.75f * self->mSize;
    push = 8.0f * self->mSize / self->mLeft;
    width = 0.5f * self->mSize;
    r = 0x40;
    g = 0x40;
    b = 0x40;
    middle = self->mPlace;
    out.x = 0.0f;
    out.y = 0.0f;
    out.z = radius;
    self->mGrowth = 0.25f * self->mSize / self->mLeft;
    points0 = prim->mPoints[0];
    points1 = prim->mPoints[1];
    sprite0 = prim->mVertices[0];
    sprite1 = prim->mVertices[1];
    speed = self->mSpeed;
    for (half = 0; half < 2; half++) {
        point = points0;
        for (heap = 0; heap < 2; heap++) {
            out.z = radius * (0.75f + Random01());
            turn.x = (Random() >> 8 & 0x7FF) - 0x400;
            turn.y = Random() >> 8 & 0xFFF;
            turn.z = 0;
            TransformMake(&self->mPlace, &turn);
            TransformPoints(&out, &middle, 1);
            for (i = 0; i < kHeap; i++) {
                f32 pitch, yaw, across, size;

                pitch = PI * Random01();
                yaw = 2.0f * PI * Random01();
                across = sinf(pitch);
                point->x = across * sinf(yaw);
                point->y = across * cosf(yaw);
                point->z = cosf(pitch);
                PSVEC4Scale(point, speed, push * (0.25f + 0.75f * Random01()));
                PSVEC4Scale(point, point, -radius);
                PSVEC4Add(&middle, point, point);
                across = PI * Random01();
                size = width * (0.25f + 0.75f * Random01());
                sprite1->mWidth = sprite0->mWidth = size * cosf(across);
                sprite1->mHeight = sprite0->mHeight = size * sinf(across);
                sprite1->u0 = sprite0->u0 = 0;
                sprite1->v0 = sprite0->v0 = 0;
                sprite1->u1 = sprite0->u1 = 0x1000;
                sprite1->v1 = sprite0->v1 = 0x1000;
                sprite1->r = sprite0->r = r;
                sprite1->g = sprite0->g = g;
                sprite1->b = sprite0->b = b;
                sprite1->a = sprite0->a = 0;
                sprite0++;
                sprite1++;
                speed++;
                point++;
            }
        }
        r += 0x20;
        g += 0x20;
        b += 0x20;
        memcpy(points1, points0, kHalf * sizeof(Vec4));
        points0 += kHalf;
        points1 += kHalf;
    }
    return 1;
}

static s32 GasBurstInit(GasBurst* self) {
    Texture* texture = TextureFind(0x9695E3);   /* "bombgas6_alp" */
    Prim* prim = self->mPrim = PrimNew(0xA0005, 4, kHeap, 0);

    if (prim == NULL) {
        return -1;
    }
    prim->mHidden |= 0x3000;
    return GasBurstFill(self, prim, texture) ? 0 : -1;
}

void* NewGasBurst(const Vec4* at, s32 frames, f32 size) {
    GasBurst* self = ActorNew(6, kActorNoLowMemory, sizeof(GasBurst), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)GasBurstUpdate, (ActorFunc)GasBurstEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mPlace = *at;
        self->mSize = size;
        self->mLeft = self->mTime = frames;
        if (GasBurstInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
