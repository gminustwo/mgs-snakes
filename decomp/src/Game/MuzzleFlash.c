#include "Engine/Actor.h"
#include "Engine/NameHash.h"
#include "Engine/Prim.h"
#include "Engine/Scratchpad.h"
#include "Engine/Transform.h"
#include "Game/GunFlash.h"
#include "Runtime/String.h"

/* The flash at a gun's muzzle ("muzzlefrash_01_alp"): three rows of four sprites around the barrel. */

#define PI 3.1415937f

enum { kRows = 3, kPoints = 4 };

typedef struct MuzzleFlash {
    Actor mActor;                   /* 0x00 */
    Prim* mPrim;                    /* 0x30 */
    s32 mTime;                      /* 0x34 */
} MuzzleFlash;
CHECK_SIZEOF(MuzzleFlash, 0x38);

static void MuzzleFlashUpdate(MuzzleFlash* self) {
    if (self->mTime > 1) {
        self->mPrim->mHidden |= 0x3000;
        ActorEnd(self);
    } else {
        self->mTime++;
    }
}

static void MuzzleFlashEnd(MuzzleFlash* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
}

static const Vec4 kRow[kPoints] = {
    {0.0f, -100.0f, 0.0f, 1.0f},
    {0.0f, -150.0f, 0.0f, 1.0f},
    {0.0f, -190.0f, 0.0f, 1.0f},
    {0.0f, -230.0f, 0.0f, 1.0f},
};

static void MuzzleFlashFill(MuzzleFlash* self, Matrix* at, Texture* texture) {
    Angles* turn = (Angles*)(gScratchpad + 0x3000);
    Vec4* points;
    s32 i, k;
    PrimSprite* sprite;
    f32 angle, size, up;

    turn->x = 800;
    turn->y = (u32)Random() % 100;
    turn->z = 0;
    points = self->mPrim->mPoints[0];
    for (i = 0; i < kRows; i++) {
        up = 30.0f * Random01();
        for (k = 0; k < kPoints; k++) {
            points[k] = kRow[k];
            points[k].y += up;
        }
        TransformMake(&lbl_7F493220, turn);
        turn->y += 0x555;
        TransformPoints(points, points, kPoints);
        TransformSet(at);
        TransformPoints(points, points, kPoints);
        points += kPoints;
    }
    sprite = self->mPrim->mVertices[0];
    for (i = 0; i < kRows; i++) {
        for (k = 0; k < kPoints; k++) {
            angle = PI * RandomBothWays();
            size = 100.0f * Random01() + 30.0f;
            Random();
            Random();
            sprite->u0 = 0;
            sprite->v0 = 0;
            sprite->u1 = 0x800;
            sprite->v1 = 0x800;
            sprite->r = (u32)Random() % 10 + 64;
            sprite->g = (u32)Random() % 10 + 64;
            sprite->b = (u32)Random() % 10 + 64;
            sprite->a = (u32)Random() % 10 + 64 - k * 15;
            sprite->mWidth = size * cosf(angle);
            sprite->mHeight = size * sinf(angle);
            sprite++;
        }
    }
}

static s32 MuzzleFlashInit(MuzzleFlash* self, Matrix* at) {
    Prim* prim;
    Texture* texture;

    prim = self->mPrim = PrimNew(0xA0205, kRows, kPoints, 0);
    if (prim == NULL) {
        return -1;
    }
    texture = TextureFind(NameHash("muzzlefrash_01_alp"));
    if (texture == NULL) {
        return -1;
    }
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    MuzzleFlashFill(self, at, texture);
    memcpy(prim->mPoints[1], prim->mPoints[0], kRows * kPoints * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], kRows * kPoints * sizeof(PrimSprite));
    self->mTime = 0;
    return 0;
}

void* NewMuzzleFlash(Matrix* at) {
    MuzzleFlash* self = ActorNew(8, kActorNoLowMemory, sizeof(MuzzleFlash), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)MuzzleFlashUpdate, (ActorFunc)MuzzleFlashEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (MuzzleFlashInit(self, at) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
