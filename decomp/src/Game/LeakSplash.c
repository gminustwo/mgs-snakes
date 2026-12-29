#include "Engine/Actor.h"
#include "Engine/Prim.h"
#include "Game/LeakEffects.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* Where a jet of what leaks meets the ground: small sprites fly off to all sides, a row more every eight frames, each again and again. */

#define PI 3.1415937f

enum { kRows = 8, kInRow = 12, kSprays = kRows * kInRow, kSplashFrames = 140, kWaits = 16, kAlpha = 32 };

typedef struct LeakSplash {
    Actor mActor;                   /* 0x000 */
    Prim* mPrim;                    /* 0x030 */
    s32 mTime;                      /* 0x034 */
    Vec4 mPlace;                    /* 0x038 */
    Vec4 mVelocities[kSprays];      /* 0x048 */
    s16 mIsNew[kSprays];            /* 0x648  1: it has begun, but its other copy of the point isn't set yet */
} LeakSplash;
CHECK_SIZEOF(LeakSplash, 0x708);

static void LeakSplashUpdate(LeakSplash* self) {
    f32 speed;
    s32 i, k;
    Vec4* point;
    Vec4* velocity;
    f32 angle;
    Vec4* last;
    PrimSprite* sprite;
    s16* isNew;

    if (++self->mTime > kSplashFrames) {
        self->mPrim->mFlags |= 0x3000;
        ActorEnd(self);
    }
    if (self->mTime < kWaits) {
        return;
    }
    velocity = self->mVelocities;
    isNew = self->mIsNew;
    self->mPrim->mBuffer ^= 1;
    point = self->mPrim->mPoints[self->mPrim->mBuffer];
    sprite = self->mPrim->mVertices[self->mPrim->mBuffer];
    last = self->mPrim->mPoints[1 - self->mPrim->mBuffer];
    for (i = 0; i < kRows; i++) {
        if (i * 8 >= self->mTime) {
            break;
        }
        for (k = 0; k < kInRow; k++) {
            if (sprite->a != 0) {
                PSVEC4Add(last, velocity, point);
                velocity->y += 0.25f;
                sprite->a -= 2;
            }
            if (sprite->a == 0) {
                if (*isNew & 1) {
                    sprite->a = kAlpha;
                    PSVEC4Add(last, velocity, point);
                    velocity->y += 0.25f;
                    sprite->a -= 2;
                    *isNew &= ~1;
                } else if (kSplashFrames - self->mTime > kAlpha) {
                    angle = PI * (2.0f * Random01());
                    speed = 12.0f * Random01();
                    *point = self->mPlace;
                    velocity->x = speed * cosf(angle);
                    velocity->y = 0.0f;
                    velocity->z = speed * sinf(angle);
                    *isNew |= 1;
                    sprite->a = kAlpha;
                }
            }
            point++;
            last++;
            sprite++;
            velocity++;
            isNew++;
        }
    }
}

static void LeakSplashEnd(LeakSplash* self) {
    if (self->mPrim != NULL) {
        PrimDelete(self->mPrim);
    }
}

static void LeakSplashMake(LeakSplash* self, Texture* texture) {
    s32 i;
    Vec4* point;
    Vec4* velocity;
    PrimSprite* sprite;
    s16* isNew;
    s32 k;

    point = self->mPrim->mPoints[0];
    sprite = self->mPrim->mVertices[0];
    velocity = self->mVelocities;
    isNew = self->mIsNew;
    for (i = 0; i < kRows; i++) {
        for (k = 0; k < kInRow; k++) {
            *isNew++ = 0;
            *point++ = self->mPlace;
            velocity->x = 0.0f;
            velocity->y = 0.0f;
            velocity->z = 0.0f;
            velocity++;
            sprite->u0 = 0;
            sprite->v0 = 0;
            sprite->u1 = 4096;
            sprite->v1 = 4096;
            sprite->r = 0x80;
            sprite->g = 0x80;
            sprite->b = 0x80;
            sprite->a = 0;
            sprite->mWidth = 0;
            sprite->mHeight = 64;
            sprite++;
        }
    }
    memcpy(self->mPrim->mPoints[1], self->mPrim->mPoints[0], kSprays * sizeof(Vec4));
    memcpy(self->mPrim->mVertices[1], self->mPrim->mVertices[0], kSprays * sizeof(PrimSprite));
}

static s32 LeakSplashInit(LeakSplash* self, Vec4* at) {
    Texture* texture;
    Prim* prim;

    texture = TextureFind(0xB8909E);
    if (texture == NULL) {
        return -1;
    }
    prim = self->mPrim = PrimNew(0xA0005, kRows, kInRow, 0);
    if (prim == NULL) {
        return -1;
    }
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x44;
    prim->mFlags |= 0xE000;
    self->mTime = 0;
    self->mPlace = *at;
    LeakSplashMake(self, texture);
    return 0;
}

void* fn_7F22B694(Vec4* at) {
    LeakSplash* self = ActorNew(6, 0x2000, sizeof(LeakSplash), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)LeakSplashUpdate, (ActorFunc)LeakSplashEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (LeakSplashInit(self, at) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
