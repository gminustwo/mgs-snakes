#include "Engine/Actor.h"
#include "Engine/NameHash.h"
#include "Engine/Prim.h"
#include "Engine/Texture.h"
#include "Game/FlashBurst.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* Glowing sprites that fly apart from one place, slow down and fade. */

enum { kSprites = 32 };

typedef struct FlashBurst {
    Actor mActor;                   /* 0x000 */
    Prim* mPrim;                    /* 0x030 */
    Vec4 mVelocities[kSprites];     /* 0x034 */
    f32 mTurns[kSprites];           /* 0x234  -1 to 1: half a turn */
    f32 mSizes[kSprites];           /* 0x2B4 */
    s32 mAlphas[kSprites];          /* 0x334 */
    s32 mTime;                      /* 0x3B4 */
} FlashBurst;
CHECK_SIZEOF(FlashBurst, 0x3B8);

#define PI 3.14159265f
#define PI_GAME 3.1415937f          /* the game has both */
#define COS(x) SinFolded(PI / 2.0f + (x))

static void FlashBurstUpdate(FlashBurst* self) {
    s32 i;
    Vec4* point;
    Vec4* before;
    PrimSprite* sprite;
    PrimSprite* old;
    Vec4* velocity = self->mVelocities;
    s32 gone = 0;
    s32 buffer;

    self->mPrim->mBuffer ^= 1;
    buffer = self->mPrim->mBuffer;
    point = self->mPrim->mPoints[buffer];
    before = self->mPrim->mPoints[1 - buffer];
    sprite = self->mPrim->mVertices[buffer];
    old = self->mPrim->mVertices[1 - buffer];
    for (i = 0; i < kSprites; i++) {
        if (self->mTime < 6) {
            PSVEC4Add(before, velocity, point);
            PSVEC4Scale(velocity, velocity, 0.6f);
            sprite->mWidth = old->mWidth + 20;
            sprite->mHeight = old->mHeight + 20;
            sprite->a = self->mAlphas[i];
        } else {
            PSVEC4Add(before, velocity, point);
            PSVEC4Scale(velocity, velocity, 0.8f);
            if (old->a != 0) {
                sprite->mWidth = old->mWidth + 5;
                sprite->mHeight = old->mHeight + 5;
                if (i % 4 == self->mTime % 4) {
                    sprite->a = old->a - 1;
                } else {
                    sprite->a = old->a;
                }
            } else {
                sprite->mWidth = 0;
                sprite->mHeight = 0;
                sprite->a = 0;
                gone++;
            }
        }
        point++;
        before++;
        sprite++;
        old++;
        velocity++;
    }
    self->mTime++;
    if (gone >= kSprites) {
        ActorEnd(self);
    }
}

static void FlashBurstEnd(FlashBurst* self) {
    if (self->mPrim != NULL) {
        self->mPrim = fn_7F1C6BB4(self->mPrim);
    }
}

static s32 FlashBurstMakePrim(FlashBurst* self, Vec4* at, Prim* prim, Texture* texture) {
    s32 i;
    Vec4* point;
    Vec4* velocity;
    PrimSprite* sprite;

    prim->mPriority = 0;
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x42;
    point = prim->mPoints[0];
    sprite = prim->mVertices[0];
    velocity = self->mVelocities;
    for (i = 0; i < kSprites; i++) {
        f32 speed, pitch, yaw;

        *point = *at;
        sprite->u0 = 0;
        sprite->v0 = 0;
        sprite->u1 = 0x1000;
        sprite->v1 = 0x1000;
        sprite->r = 1;
        sprite->g = 0x19;
        sprite->b = 0x19;
        sprite->a = 0;
        self->mAlphas[i] = (Random() & 0xF) + 0x40;
        self->mTurns[i] = RandomBothWays();
        self->mSizes[i] = 50.0f * RandomBothWays() + 300.0f;
        sprite->mWidth = self->mSizes[i] * COS(PI_GAME * self->mTurns[i]);
        sprite->mHeight = self->mSizes[i] * SinFolded(PI_GAME * self->mTurns[i]);
        speed = 400.0f * (0.4f * RandomBothWays() + 0.6f);
        pitch = PI_GAME * RandomBothWays();
        yaw = PI_GAME * RandomBothWays();
        velocity->x = speed * COS(pitch) * COS(yaw);
        velocity->y = speed * SinFolded(pitch);
        velocity->z = speed * COS(pitch) * SinFolded(yaw);
        point++;
        sprite++;
        velocity++;
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], kSprites * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], kSprites * sizeof(PrimSprite));
    prim->mFlags |= 0xE000;
    return 1;
}

static s32 FlashBurstInit(FlashBurst* self, Vec4* at) {
    Prim* prim;
    Texture* texture;

    self->mTime = 0;
    prim = self->mPrim = PrimNew(0xA0005, 2, 16, 0);
    if (prim == NULL) {
        return -1;
    }
    texture = TextureFind(NameHash("w00_sky_add_alp"));
    FlashBurstMakePrim(self, at, prim, texture);
    return 0;
}

void* NewFlashBurst(Vec4* at) {
    FlashBurst* self = ActorNew(9, kActorNoLowMemory, sizeof(FlashBurst), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)FlashBurstUpdate, (ActorFunc)FlashBurstEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (FlashBurstInit(self, at) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
