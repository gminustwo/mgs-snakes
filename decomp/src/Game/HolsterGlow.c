#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Prim.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Camera.h"
#include "Game/Effects.h"
#include "Game/LampTrail.h"
#include "Sdk/MTX.h"

/* Two small lights on what somebody wears at the leg (Game/Holster.c), with an actor for each (Game/LampTrail.c). Up close they are
 * smaller, and they are drawn a little nearer than they are, so that the thing itself doesn't cover them. */

enum { kLights = 2 };

typedef struct HolsterGlow {
    Actor mActor;                   /* 0x00 */
    Prim* mPrim;                    /* 0x30 */
    u8 x34_[0x20];
    Matrix* mAt;                    /* 0x54 */
    s32* mIsShown;                  /* 0x58  -1: it ends, 2: shown; NULL: always */
    s32* mMap;                      /* 0x5C */
} HolsterGlow;
CHECK_SIZEOF(HolsterGlow, 0x60);

static Vec4 sLights[kLights] = {{31.0f, 42.0f, 261.0f, 1.0f}, {-31.0f, 42.0f, 261.0f, 1.0f}};

static void HolsterGlowUpdate(HolsterGlow* self) {
    Prim* prim = self->mPrim;
    Vec4* points;
    Camera* camera = ViewCamera(0);
    s32 i;
    Vec4* point;
    PrimSprite* sprite;
    f32 zoom, zoomY;

    if (self->mIsShown != NULL) {
        if (*self->mIsShown == -1) {
            ActorEnd(self);
            return;
        }
        if (*self->mIsShown == 2) {
            prim->mFlags &= ~0x3000;
        } else {
            prim->mFlags |= 0x3000;
        }
    } else {
        prim->mFlags &= ~0x3000;
    }
    prim->mBuffer ^= 1;
    TransformSet(self->mAt);
    points = prim->mPoints[prim->mBuffer];
    TransformPoints(sLights, points, kLights);
    zoom = gChannels->mZoom;
    zoomY = zoom * (7.0f / 6.0f * gChannels->mWidth / gChannels->mHeight);
    point = prim->mPoints[prim->mBuffer];
    for (i = 0; i < kLights; i++) {
        TransformSet(&gChannels->mWorldToScreen);
        TransformPoints(point, point, 1);
        if (point->z < point->w && point->w > 81.0f) {
            f32 z = point->w - 30.0f;

            point->z = z;
            point->x = z * point->x / zoom / point->w;
            point->y = z * point->y / zoomY / point->w;
            TransformSet(&gChannels->mCamera);
            TransformPoints(point, point, 1);
        }
        point++;
    }
    sprite = prim->mVertices[prim->mBuffer];
    for (i = 0; i < kLights; i++) {
        Vec4 way;
        s32 size;
        f32 distance;

        PSVEC4Subtract(points, &camera->mEye, &way);
        distance = VecLength(&way);
        if (distance <= 2000.0f) {
            size = 15;
        } else if (distance >= 4000.0f) {
            size = 30;
        } else {
            size = 15.0f + 15.0f * (distance - 2000.0f) / 2000.0f;
        }
        sprite->mWidth = sprite->mHeight = size;
        sprite++;
        points++;
    }
}

static void HolsterGlowEnd(HolsterGlow* self) {
    self->mPrim = fn_7F1C6BB4(self->mPrim);
}

static s32 HolsterGlowInit(HolsterGlow* self, const Matrix* at, s32* isShown, s32* map) {
    Prim* prim;
    Texture* texture;
    Vec4* point;
    Vec4* point2;
    PrimSprite* sprite;
    PrimSprite* sprite2;
    s32 i;

    prim = self->mPrim = PrimNew(kPrimBlended | kPrimTextured | kPrimSprites, 1, kLights, 0);
    if (prim == NULL) {
        return -1;
    }
    texture = TextureFind(0x3BA1EC);
    if (texture == NULL) {
        return -1;
    }
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    prim->mGroups = *map;
    self->mAt = (Matrix*)at;
    self->mIsShown = isShown;
    self->mMap = map;
    if (self->mIsShown == NULL) {
        prim->mFlags &= ~0x3000;
    } else if (*self->mIsShown != 0) {
        prim->mFlags &= ~0x3000;
    } else {
        prim->mFlags |= 0x3000;
    }
    point = prim->mPoints[0];
    point2 = prim->mPoints[1];
    sprite = prim->mVertices[0];
    sprite2 = prim->mVertices[1];
    TransformSet((Matrix*)at);
    TransformPoints(sLights, point, kLights);
    TransformPoints(sLights, point2, kLights);
    for (i = 0; i < kLights; i++) {
        sprite->u0 = 0;
        sprite->v0 = 0;
        sprite->u1 = 0x1000;
        sprite->v1 = 0x1000;
        sprite->mWidth = 30;
        sprite->mHeight = 30;
        sprite->r = 200;
        sprite->g = 128;
        sprite->b = 128;
        sprite->a = 128;
        *sprite2 = *sprite;
        sprite++;
        sprite2++;
    }
    ActorLink(self, fn_7F1D1E80((Matrix*)at, &sLights[0], isShown, map));
    ActorLink(self, fn_7F1D1E80((Matrix*)at, &sLights[1], isShown, map));
    prim->mFlags |= 0x3000;
    return 0;
}

void* fn_7F1D32AC(const Matrix* at, s32* isShown, s32* map) {
    HolsterGlow* self = ActorNew(8, kActorNoLowMemory, sizeof(HolsterGlow), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)HolsterGlowUpdate, (ActorFunc)HolsterGlowEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (HolsterGlowInit(self, at, isShown, map) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
