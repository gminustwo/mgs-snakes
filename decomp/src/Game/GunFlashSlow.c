#include "Engine/Actor.h"
#include "Engine/Memory.h"
#include "Engine/NameHash.h"
#include "Engine/Prim.h"
#include "Engine/System.h"
#include "Engine/Transform.h"
#include "Game/GunFlash.h"

/* Game/GunFlash.c once more, each sprite turned another way. It lasts for one frame of the game's time, which is longer in a scene that is
 * slowed down, and fades meanwhile. */

#define PI 3.1415937f

typedef struct GunFlashSlow {
    Actor mActor;                   /* 0x00 */
    Prim* mPrim;                    /* 0x30 */
    f32 mTime;                      /* 0x34 */
    f32* mAngles;                   /* 0x38  one a sprite, in radians */
    s32 mCount;                     /* 0x3C */
} GunFlashSlow;
CHECK_SIZEOF(GunFlashSlow, 0x40);

static void GunFlashSlowUpdate(GunFlashSlow* self) {
    PrimSprite* sprite;
    s32 i;

    if (self->mTime >= 0.0f) {
        sprite = self->mPrim->mVertices[0];
        for (i = 0; i < self->mCount; i++) {
            sprite->a -= 64.0f * lbl_7F47E5D0;
            sprite++;
        }
    }
    if (self->mTime >= 1.0f) {
        ActorEnd(self);
    } else {
        self->mPrim->mHidden &= ~0x3000;
        self->mTime += lbl_7F47E5D0;
    }
}

static void GunFlashSlowEnd(GunFlashSlow* self) {
    if (self->mAngles != NULL) {
        MemoryFreeLater(self->mAngles);
    }
    if (self->mPrim != NULL) {
        self->mPrim = fn_7F1C6BB4(self->mPrim);
    }
}

static s32 GunFlashSlowInit(GunFlashSlow* self, s32 count, Matrix* at, Vec4* point, f32* sizes, u8* grays, f32 step) {
    s32 number, picture;
    Prim* prim;
    Texture* texture;
    Vec4* to;
    PrimSprite* sprite;
    s32 i;
    f32 u, v, size = 0.5f;
    Vec4 from;

    self->mCount = count;
    prim = self->mPrim = PrimNew(0xA0205, 1, count, 0);
    if (prim == NULL) {
        return -1;
    }
    texture = TextureFind(NameHash("socom_f_msk"));
    if (texture == NULL) {
        return -1;
    }
    self->mAngles = GV_AllocMemory(count * sizeof(f32));
    if (self->mAngles == NULL) {
        return -1;
    }
    MemClear(self->mAngles, count * sizeof(f32));
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    to = prim->mPoints[0];
    sprite = prim->mVertices[0];
    from = *point;
    for (i = 0; i < count; i++) {
        TransformSet(at);
        TransformPoints(&from, to, 1);
        to++;
        from.y += step;
    }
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
        self->mAngles[i] = PI * (180.0f * RandomBothWays()) / 360.0f;
        sprite->u0 = 4096.0f * u;
        sprite->v0 = 4096.0f * v;
        sprite->u1 = 4096.0f * (u + size);
        sprite->v1 = 4096.0f * (v + size);
        sprite->mWidth = sizes[i] * cosf(self->mAngles[i]);
        sprite->mHeight = sizes[i] * sinf(self->mAngles[i]);
        sprite->r = grays[i];
        sprite->g = grays[i];
        sprite->b = grays[i];
        sprite->a = 0x80;
        sprite++;
    }
    self->mTime = 0.0f;
    prim->mHidden |= 0x3000;
    return 0;
}

void* NewGunFlashSlow(s32 count, Matrix* at, Vec4* point, f32* sizes, u8* grays, f32 step) {
    GunFlashSlow* self = ActorNew(8, kActorNoLowMemory, sizeof(GunFlashSlow), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)GunFlashSlowUpdate, (ActorFunc)GunFlashSlowEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (GunFlashSlowInit(self, count, at, point, sizes, grays, step) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
