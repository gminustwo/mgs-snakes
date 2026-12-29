#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Resource.h"
#include "Engine/Transform.h"
#include "Game/BouncingPiece.h"
#include "Game/Bullet.h"
#include "Game/Control.h"
#include "Game/Ground.h"
#include "Game/Map.h"
#include "Game/Situation.h"
#include "Game/SoundPlace.h"
#include "Game/Walls.h"
#include "Sdk/MTX.h"

typedef struct BouncingPiece {
    Actor mActor;                   /* 0x00 */
    Object* mObject;                /* 0x30 */
    Lighting mLighting;             /* 0x34 */
    Vec4 mPosition;                 /* 0xB4 */
    Angles mRotation;               /* 0xC4 */
    Vec4 mVelocity;                 /* 0xCC */
    f32 mBounce;                    /* 0xDC */
    s32 mLife;                      /* 0xE0 */
    s32 xe4_;                       /* 0xE4  3600, never read here */
    s32 mIsAtRest;                  /* 0xE8 */
} BouncingPiece;
CHECK_SIZEOF(BouncingPiece, 0xEC);

#define TUMBLE(self)                \
    self->mRotation.x += 0x80;      \
    self->mRotation.y += 0x80;      \
    self->mRotation.z += 0x80

static void BouncingPieceUpdate(BouncingPiece* self) {
    s32 grounds;
    s32 what;
    ControlWall wall;
    Vec4 next;
    Vec4 hit;
    s32 kinds;

    if (self->mLife != -1 && --self->mLife <= 0) {
        ActorEnd(self);
        return;
    }
    ObjectUseTextures(self->mObject, gTextureSet);
    LightsAt(&self->mPosition, &self->mLighting, &self->mObject->mLights);
    grounds = MapsGrounds(gTextureSet);
    if (!self->mIsAtRest) {
        TUMBLE(self);
        self->mVelocity.y += kGravity;
        PSVEC4Add(&self->mPosition, &self->mVelocity, &next);
        if (self->mVelocity.y < 0.0f) {
            what = fn_7F10B744(grounds, &self->mPosition, &next, 5, 0x204, 0x204);
        } else {
            what = fn_7F10B744(grounds, &self->mPosition, &next, 4, 0x204, 0x204);
        }
        if (what == 1) {
            SoundPlayAt(0x48, &self->mPosition, 0);
            fn_7F10B7C4(&hit);
            fn_7F10B784(&wall, &kinds);
            next.x = wall.z1 - wall.z0;
            next.y = 0.0f;
            next.z = wall.x0 - wall.x1;
            MirrorDirection(&next, &self->mVelocity, &self->mVelocity);
            self->mVelocity.x *= self->mBounce;
            self->mVelocity.y *= self->mBounce;
            self->mVelocity.z *= self->mBounce;
            PSVEC4Add(&hit, &self->mVelocity, &self->mPosition);
            TUMBLE(self);
        } else if (what == 2) {
            if (self->mPosition.y < lbl_80556DEC) {
                ActorEnd(self);
                return;
            }
            SoundPlayAt(0x48, &self->mPosition, 0);
            fn_7F10B7C4(&hit);
            self->mVelocity.x += 0.5f * (self->mVelocity.y * Random01()) - 0.25f * self->mVelocity.y;
            self->mVelocity.z += 0.5f * (self->mVelocity.y * Random01()) - 0.25f * self->mVelocity.y;
            self->mVelocity.y *= -self->mBounce;
            PSVEC4Add(&hit, &self->mVelocity, &self->mPosition);
            if ((self->mVelocity.y > 0.0f ? self->mVelocity.y : -self->mVelocity.y) < 2.0f * AbsF(kGravity)) {
                self->mPosition.y += 15.0f;
                self->mRotation.x = 0;
                self->mRotation.y = 4096.0f * Random01();
                self->mRotation.z = 0x400;
                LightsAt(&self->mPosition, &self->mLighting, &self->mObject->mLights);
                self->mIsAtRest = 1;
            } else {
                TUMBLE(self);
            }
        } else {
            self->mPosition = next;
        }
    }
    TransformMake(&self->mPosition, &self->mRotation);
    TransformToObject(self->mObject);
}

static void BouncingPieceEnd(BouncingPiece* self) {
    if (self->mObject != NULL) {
        ObjectHide(self->mObject);
        ObjectFree(self->mObject);
    }
}

static s32 BouncingPieceInit(BouncingPiece* self, const Vec4* position, const Angles* rotation, const Vec4* velocity, s32 model, s32 life,
                             f32 bounce) {
    s32 i;

    self->mPosition = *position;
    self->mRotation.x = rotation->x;
    self->mRotation.y = rotation->y;
    self->mRotation.z = rotation->z;
    self->mVelocity = *velocity;
    self->mBounce = bounce;
    self->mLife = life;
    self->mIsAtRest = 0;
    self->mObject = ObjectNew(ResourceGet(ResourceId(model, 'k')), 0x30, 0);
    if (self->mObject == NULL) {
        return -1;
    }
    ObjectShow(self->mObject);
    for (i = 1; i < self->mObject->mPartCount; i++) {
        self->mObject->mParts[i].mFlags |= 3 * kObjectNotIn;
    }
    self->xe4_ = 3600;
    LightsAt(&self->mPosition, &self->mLighting, &self->mObject->mLights);
    ObjectSetLighting(self->mObject, &self->mLighting);
    return 0;
}

void* NewBouncingPiece(const Vec4* position, const Angles* rotation, const Vec4* velocity, s32 model, s32 life, f32 bounce) {
    BouncingPiece* self = ActorNew(6, kActorNoLowMemory, sizeof(BouncingPiece), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)BouncingPieceUpdate, (ActorFunc)BouncingPieceEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (BouncingPieceInit(self, position, rotation, velocity, model, life, bounce) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
