#include "Engine/Actor.h"
#include "Engine/NameHash.h"
#include "Engine/Prim.h"
#include "Engine/Transform.h"
#include "Game/GunFlash.h"

/* The flash of a gun: a row of sprites along the barrel, all with the same one of the four pictures in "socom_f_msk". */

typedef struct GunFlash {
    Actor mActor;                   /* 0x00 */
    Prim* mPrim;                    /* 0x30 */
    s32 mTime;                      /* 0x34 */
} GunFlash;
CHECK_SIZEOF(GunFlash, 0x38);

static void GunFlashUpdate(GunFlash* self) {
    if (self->mTime > 0) {
        ActorEnd(self);
    } else {
        self->mPrim->mHidden &= ~0x3000;
        self->mTime++;
    }
}

static void GunFlashEnd(GunFlash* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
}

static s32 GunFlashInit(GunFlash* self, s32 count, Matrix* at, Vec4* points, f32* sizes, u8* grays) {
    Prim* prim;
    Texture* texture;
    Vec4* point;
    PrimSprite* sprite;
    s32 i, number, picture;
    f32 u, v, size = 0.5f;

    prim = self->mPrim = PrimNew(0xA0204, 1, count, 0);
    if (prim == NULL) {
        return -1;
    }
    texture = TextureFind(NameHash("socom_f_msk"));
    if (texture == NULL) {
        return -1;
    }
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    point = prim->mPoints[0];
    sprite = prim->mVertices[0];
    TransformSet(at);
    TransformPoints(points, point, count);
    number = Random() & 0xF;
    if (number > 6) {
        picture = 3;
    } else if (number > 4) {
        picture = 2;
    } else if (number > 2) {
        picture = 1;
    } else {
        picture = 0;
    }
    u = picture % 2 / 2.0f;
    v = picture / 2 / 2.0f;
    for (i = 0; i < count; i++) {
        sprite->u0 = 4096.0f * u;
        sprite->v0 = 4096.0f * v;
        sprite->u1 = 4096.0f * (u + size);
        sprite->v1 = 4096.0f * (v + size);
        sprite->mWidth = sizes[i];
        sprite->mHeight = sizes[i];
        sprite->r = grays[i];
        sprite->g = grays[i];
        sprite->b = grays[i];
        sprite->a = 0x80;
        sprite++;
    }
    self->mTime = 0;
    return 0;
}

void* NewGunFlash(s32 count, Matrix* at, Vec4* points, f32* sizes, u8* grays) {
    GunFlash* self = ActorNew(8, kActorNoLowMemory, sizeof(GunFlash), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)GunFlashUpdate, (ActorFunc)GunFlashEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (GunFlashInit(self, count, at, points, sizes, grays) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
