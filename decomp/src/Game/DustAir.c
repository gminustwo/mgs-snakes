#include "Game/DustAir.h"
#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Memory.h"
#include "Engine/Matrix.h"
#include "Engine/Prim.h"
#include "Engine/Scratchpad.h"
#include "Engine/Texture.h"
#include "Engine/Vector.h"
#include "Game/Camera.h"
#include "Game/RandomTables.h"
#include "Game/Status.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* Bits of dust that drift in a box before the eye. One that leaves the box comes in again at the other side; when the eye jumps all of
   them are thrown in anew. */

#define BLOCK 512
#define REACH 1200.0f               /* from the box's middle to its sides */

typedef struct DustAir {
    Actor mActor;                   /* 0x00 */
    s32 mBlocks;                    /* 0x30 */
    s32 mIsHidden;                  /* 0x34 */
    u32 mColor;                     /* 0x38 */
    s32 mWasHidden;                 /* 0x3C  nobody reads it */
    Vec4 mEye;                      /* 0x40  in the last frame */
    Vec4 mMax;                      /* 0x50  the box, from its middle */
    Vec4 mMin;                      /* 0x60 */
    Prim* mPrim;                    /* 0x70 */
    Vec4 mSteps[1];                 /* 0x74  mBlocks * BLOCK: how each one drifts */
} DustAir;
CHECK_OFFSETOF(DustAir, mSteps, 0x74);

void DustAirUpdate(DustAir* self) {
    Prim* prim = self->mPrim;
    s32 i, k;
    Vec4* from;
    Vec4* to;
    Vec4* step;
    s32 isNear;
    f32 distance;
    Vec4 high, low, moved, eye, middle, viewEye, target, way;
    Camera* view;

    eye = gChannels[kChannelMain].mCamera.mRow[3];
    if (self->mIsHidden) {
        prim->mHidden |= 0x3000;
        self->mWasHidden = 1;
        return;
    }
    prim->mHidden &= ~0x3000;
    PSVEC4Subtract(&eye, &self->mEye, &moved);
    distance = VecLength(&moved);
    isNear = 0;
    if (distance < REACH) {
        isNear = 1;
    }
    view = ViewGet(0);
    target = view->mTarget;
    viewEye = view->mEye;
    PSVEC4Subtract(&target, &viewEye, &way);
    VecNormalize(&way, &way);
    PSVEC4Scale(&way, &middle, REACH);
    PSVEC4Add(&middle, &viewEye, &middle);
    PSVEC4Add(&middle, &self->mMax, &high);
    PSVEC4Add(&middle, &self->mMin, &low);
    PrimUseTexture(prim, gTextureSet);
    prim->mBuffer ^= 1;
    from = prim->mPoints[1 - prim->mBuffer];
    to = prim->mPoints[prim->mBuffer];
    step = self->mSteps;
    if (isNear) {
        for (i = 0; i < self->mBlocks; i++) {
            Vec4* point;
            Vec4* by;

            memcpy(to, from, BLOCK * sizeof(Vec4));
            point = to;
            by = step;
            for (k = 0; k < BLOCK; k++) {
                if (point->x > high.x) {
                    point->x -= 2.0f * REACH;
                } else if (point->y > high.y) {
                    point->y -= 2.0f * REACH;
                } else if (point->z > high.z) {
                    point->z -= 2.0f * REACH;
                } else if (point->x < low.x) {
                    point->x += 2.0f * REACH;
                } else if (point->y < low.y) {
                    point->y += 2.0f * REACH;
                } else if (point->z < low.z) {
                    point->z += 2.0f * REACH;
                } else {
                    point->x += by->x;
                    point->y += by->y;
                    point->z += by->z;
                }
                by++;
                point++;
            }
            from += BLOCK;
            to += BLOCK;
            step += BLOCK;
        }
    } else {
        for (i = 0; i < self->mBlocks; i++) {
            Vec4* point;
            Vec* random;

            memcpy(to, from, BLOCK * sizeof(Vec4));
            point = to;
            RandomFill01((f32*)(gScratchpad + 0x2000), 0x800);
            random = (Vec*)(gScratchpad + 0x2000);
            for (k = 0; k < BLOCK; k++) {
                point->x = 2.0f * REACH * random->x + low.x;
                point->y = 2.0f * REACH * random->y + low.y;
                point->z = 2.0f * REACH * random->z + low.z;
                random++;
                point++;
            }
            from += BLOCK;
            to += BLOCK;
        }
    }
    self->mEye = eye;
    self->mWasHidden = 0;
}

void DustAirEnd(DustAir* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
}

s32 DustAirMakePrim(DustAir* self, Prim* prim, Texture* texture) {
    Vec4* point;
    Vec4* point2;
    Vec4* step;
    PrimSprite* sprite;
    PrimSprite* sprite2;
    s32 i;
    f32 size, speed;

    prim->mPriority = 0;
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    if (!GameStatus(0x10000000)) {
        size = 10.0f;
        speed = 1.0f;
    } else {
        size = 10.0f;
        speed = 1.0f;
    }
    MemClear(prim->mPoints[0], self->mBlocks * (BLOCK * sizeof(Vec4)));
    MemClear(prim->mPoints[1], self->mBlocks * (BLOCK * sizeof(Vec4)));
    point = prim->mPoints[0];
    point2 = prim->mPoints[1];
    step = self->mSteps;
    sprite = prim->mVertices[0];
    sprite2 = prim->mVertices[1];
    for (i = 0; i < self->mBlocks * BLOCK; i++) {
        f32 angle;

        step->x = speed * RandomBothWays();
        step->y = speed * RandomBothWays();
        step->z = speed * RandomBothWays();
        point->w = size;
        point2->w = size;
        angle = 2.0f * 3.1415937f * Random01();
        sprite2->mWidth = sprite->mWidth = size * sinf(angle);
        sprite2->mHeight = sprite->mHeight = size * cosf(angle);
        sprite2->u0 = sprite->u0 = 0;
        sprite2->v0 = sprite->v0 = 0;
        sprite2->u1 = sprite->u1 = 0x1000;
        sprite2->v1 = sprite->v1 = 0x1000;
        sprite2->r = sprite->r = self->mColor >> 24;
        sprite2->g = sprite->g = self->mColor >> 16;
        sprite2->b = sprite->b = self->mColor >> 8;
        sprite2->a = sprite->a = 0x20;
        step++;
        point++;
        point2++;
        sprite++;
        sprite2++;
    }
    return 1;
}

s32 DustAirInit(DustAir* self) {
    Prim* prim;
    Texture* texture;

    self->mWasHidden = 1;
    self->mEye = gChannels[kChannelMain].mCamera.mRow[3];
    self->mIsHidden = 0;
    self->mMax.x = REACH;
    self->mMax.y = REACH;
    self->mMax.z = REACH;
    self->mMin.x = -REACH;
    self->mMin.y = -REACH;
    self->mMin.z = -REACH;
    texture = TextureFind(0xA79D6E);
    prim = self->mPrim = PrimNew(0xA0005, self->mBlocks * (BLOCK / 16), 16, 0);
    self->mPrim->mHidden &= ~0x3000;
    if (prim == NULL) {
        return -1;
    }
    if (DustAirMakePrim(self, prim, texture) == 0) {
        return -1;
    }
    prim->mHidden |= 0xE000;
    return 0;
}

/* 0: it is seen, 1: hidden */
s32 DustAirMessage(DustAir* self, s32 message, s32 value) {
    switch (message) {
    case 0:
        self->mPrim->mHidden &= ~0x3000;
        self->mIsHidden = 0;
        break;
    case 1:
        self->mPrim->mHidden |= 0x3000;
        self->mIsHidden = 1;
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* NewDustAir(s32 blocks, u32 color) {
    DustAir* self;

    if (blocks <= 0) {
        return (void*)1;                /* not NULL: that would be a failure (a guess) */
    }
    self = ActorNew(9, kActorNoLowMemory, blocks * (BLOCK * sizeof(Vec4)) + sizeof(DustAir) - sizeof(Vec4), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)DustAirUpdate, (ActorFunc)DustAirEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        RandomFill01((f32*)(gScratchpad + 0x2000), 0);
        self->mBlocks = blocks;
        self->mColor = color;
        if (DustAirInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)DustAirMessage);
    }
    return self;
}
