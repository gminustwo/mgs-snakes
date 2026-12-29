#include "Engine/Actor.h"
#include "Engine/NameHash.h"
#include "Engine/Prim.h"
#include "Engine/Scratchpad.h"
#include "Engine/Transform.h"
#include "Game/GunFlash.h"
#include "Runtime/String.h"

/* The reddish puffs of a shot: five rows of four sprites that point away from the barrel in all directions. The picture is "blood_2bw_msk". */

#define PI 3.1415937f

enum { kRows = 5, kPoints = 4 };

typedef struct GunFlashPuffs {
    Actor mActor;                   /* 0x00 */
    Prim* mPrim;                    /* 0x30 */
    s32 mTime;                      /* 0x34 */
} GunFlashPuffs;
CHECK_SIZEOF(GunFlashPuffs, 0x38);

static void GunFlashPuffsUpdate(GunFlashPuffs* self) {
    if (self->mTime > 3) {
        self->mPrim->mHidden |= 0x3000;
        ActorEnd(self);
    } else {
        self->mTime++;
    }
}

static void GunFlashPuffsEnd(GunFlashPuffs* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
}

static Vec4 sRow[kPoints] = {
    {0.0f, -40.0f, 0.0f, 1.0f},
    {0.0f, -90.0f, 0.0f, 1.0f},
    {0.0f, -150.0f, 0.0f, 1.0f},
    {0.0f, -210.0f, 0.0f, 1.0f},
};

static void GunFlashPuffsFill(GunFlashPuffs* self, Matrix* at, Texture* texture) {
    Angles* turn = (Angles*)(gScratchpad + 0x3000);
    Vec4* points;
    s32 i, k;
    PrimSprite* sprite;
    f32 angle, up;

    turn->x = 800;
    turn->y = (u32)Random() % 100;
    turn->z = 0;
    points = self->mPrim->mPoints[0];
    for (i = 0; i < kRows; i++) {
        up = 10.0f * Random01();
        for (k = 0; k < kPoints; k++) {
            points[k] = sRow[k];
            points[k].y += up;
        }
        TransformMake(&lbl_7F493220, turn);
        turn->y += 0x333;
        TransformPoints(points, points, kPoints);
        TransformSet(at);
        TransformPoints(points, points, kPoints);
        points += kPoints;
    }
    sprite = self->mPrim->mVertices[0];
    for (i = 0; i < kRows; i++) {
        for (k = 0; k < kPoints; k++) {
            angle = PI * RandomBothWays();
            sprite->u0 = 0;
            sprite->v0 = 0;
            sprite->u1 = 0x1000;
            sprite->v1 = 0x1000;
            sprite->r = (u32)Random() % 10 + 46;
            sprite->g = (u32)Random() % 10 + 32;
            sprite->b = (u32)Random() % 10 + 16;
            sprite->a = (u32)Random() % 10 + 54 - k * 15;
            sprite->mWidth = (70.0f * Random01() + 10.0f) * cosf(angle);
            sprite->mHeight = (70.0f * Random01() + 10.0f) * sinf(angle);
            sprite++;
        }
    }
}

static s32 GunFlashPuffsInit(GunFlashPuffs* self, Matrix* at) {
    Prim* prim;
    Texture* texture;

    prim = self->mPrim = PrimNew(0xA0205, kRows, kPoints, 0);
    if (prim == NULL) {
        return -1;
    }
    texture = TextureFind(NameHash("blood_2bw_msk"));
    if (texture == NULL) {
        return -1;
    }
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    GunFlashPuffsFill(self, at, texture);
    memcpy(prim->mPoints[1], prim->mPoints[0], kRows * kPoints * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], kRows * kPoints * sizeof(PrimSprite));
    self->mTime = 0;
    return 0;
}

void* NewGunFlashPuffs(Matrix* at) {
    GunFlashPuffs* self = ActorNew(8, kActorNoLowMemory, sizeof(GunFlashPuffs), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)GunFlashPuffsUpdate, (ActorFunc)GunFlashPuffsEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (GunFlashPuffsInit(self, at) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
