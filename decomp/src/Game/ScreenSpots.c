#include "Game/ScreenSpots.h"
#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Memory.h"
#include "Engine/Prim.h"
#include "Engine/Texture.h"

/* Four large spots right in front of the camera, somewhere else in the picture every frame, that fade. */

enum { kSpots = 4 };

#define kDistance 51.0f

typedef struct ScreenSpots {
    Actor mActor;                   /* 0x00 */
    s32 mFrames;                    /* 0x30 */
    s32 mTime;                      /* 0x34  what is left of them */
    Prim* mPrim;                    /* 0x38 */
} ScreenSpots;
CHECK_SIZEOF(ScreenSpots, 0x3C);

static void ScreenSpotsUpdate(ScreenSpots* self) {
    s32 i;
    f32 x, y;
    PrimSprite* sprite;
    Vec4* point;

    self->mPrim->mFlags &= ~0x3000;
    self->mPrim->mBuffer ^= 1;
    x = kDistance / gChannels[0].mZoom;
    y = kDistance / (1.1666666f * gChannels[0].mWidth / gChannels[0].mHeight) / gChannels[0].mZoom;
    x *= 1.5f;
    y *= 1.5f;
    point = self->mPrim->mPoints[self->mPrim->mBuffer];
    sprite = self->mPrim->mVertices[self->mPrim->mBuffer];
    for (i = 0; i < kSpots; i++) {
        point->z = kDistance;
        point->x = x * RandomBothWays();
        point->y = y * RandomBothWays();
        point++;
        sprite->a = self->mTime * 255 / self->mFrames;
        sprite->mWidth = kDistance;
        sprite->mHeight = kDistance;
        sprite++;
    }
    self->mTime--;
    if (self->mTime < 0) {
        ActorEnd(self);
    }
}

static void ScreenSpotsEnd(ScreenSpots* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
}

static s32 ScreenSpotsMakePrim(ScreenSpots* self, Prim* prim, Texture* texture) {
    PrimSprite* sprite;
    PrimSprite* other;
    s32 i;

    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    sprite = prim->mVertices[0];
    other = prim->mVertices[1];
    for (i = 0; i < kSpots; i++) {
        sprite->u0 = other->u0 = 0;
        sprite->v0 = other->v0 = 0;
        sprite->u1 = other->u1 = 0x1000;
        sprite->v1 = other->v1 = 0x1000;
        sprite->mWidth = other->mWidth = 0;
        sprite->mHeight = other->mHeight = 0;
        sprite->r = other->r = 0x80;
        sprite->g = other->g = 0x80;
        sprite->b = other->b = 0x80;
        sprite->a = other->a = 0xFF;
        sprite++;
        other++;
    }
    MemClear(prim->mPoints[0], kSpots * sizeof(Vec4));
    MemClear(prim->mPoints[1], kSpots * sizeof(Vec4));
    return 1;
}

static s32 ScreenSpotsInit(ScreenSpots* self) {
    Prim* prim;
    Texture* texture;

    texture = TextureFind(0xBAD4EE);
    prim = self->mPrim = PrimNew(kPrimSprites | kPrimInView | kPrimTextured | kPrimBlended, 1, kSpots, 0);
    if (prim == NULL) {
        return -1;
    }
    if (!ScreenSpotsMakePrim(self, prim, texture)) {
        return -1;
    }
    prim->mFlags |= 0xE000;
    return 0;
}

void* NewScreenSpots(s32 frames) {
    ScreenSpots* self = ActorNew(6, kActorNoLowMemory, sizeof(ScreenSpots), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)ScreenSpotsUpdate, (ActorFunc)ScreenSpotsEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mFrames = frames;
        self->mTime = frames;
        if (ScreenSpotsInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
