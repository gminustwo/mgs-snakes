#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/Transform.h"
#include "Game/Body.h"
#include "Game/Effects.h"
#include "Game/HitEffects.h"
#include "Game/SoundPlace.h"

/* The lid of one of Rex's missiles: it flies off, spinning, bounces off the ground once or twice, and flickers from then on. */

typedef struct MissileLid {
    ActorListEnd mActor;            /* 0x000  an actor's first fields */
    s32 mMap;                       /* 0x020 */
    Body mBody;                     /* 0x024 */
    Lighting mLight;                /* 0x050 */
    u8 xd0_[0x40];
    Angles mSpin;                   /* 0x110 */
    Vec4 mPosition;                 /* 0x118 */
    Angles mRotation;               /* 0x128 */
    Vec4 mVelocity;                 /* 0x130 */
    s32 mTime;                      /* 0x140  since it touched the ground */
    s32 mHasLanded;                 /* 0x144 */
} MissileLid;
CHECK_SIZEOF(MissileLid, 0x148);
CHECK_OFFSETOF(MissileLid, mSpin, 0x110);

static f32 sGravity = 5.0f;
static f32 sSlowest = 10.0f;        /* it goes when it bounces off slower than that */
static Vec4 sStart = {0.0f, 100.0f, 150.0f, 0.0f};

static void MissileLidUpdate(MissileLid* self) {
    MapSetCurrent(self->mMap);
    PSVEC4Add(&self->mPosition, &self->mVelocity, &self->mPosition);
    self->mRotation.x += self->mSpin.x;
    self->mRotation.y += self->mSpin.y;
    self->mRotation.z += self->mSpin.z;
    self->mVelocity.x -= self->mVelocity.x / 16.0f;
    self->mVelocity.z -= self->mVelocity.z / 16.0f;
    self->mVelocity.y -= sGravity;
    if (self->mPosition.y < 0.0f) {
        if (!self->mHasLanded) {
            SoundPlayAt(0x83C, &self->mPosition, 1);
        }
        self->mVelocity.y *= -0.35;
        if (self->mVelocity.y < sSlowest) {
            ActorEnd(self);
        }
        self->mHasLanded = 1;
        self->mPosition.y = 0.0f;
        self->mSpin.x = -(self->mSpin.x / 4);
        self->mSpin.y = -(self->mSpin.y / 4);
        self->mSpin.z = -(self->mSpin.z / 4);
    }
    TransformMake(&self->mPosition, &self->mRotation);
    fn_7F0427FC(&self->mBody);
    if (self->mHasLanded == 1) {
        if (self->mTime & 1) {
            self->mBody.mObject->mFlags &= ~0x3000;
        } else {
            self->mBody.mObject->mFlags |= 0x3000;
        }
        self->mTime++;
    }
}

static void MissileLidEnd(MissileLid* self) {
    fn_7F042AAC(&self->mBody);
}

static s32 MissileLidInit(MissileLid* self, const Matrix* at, s32 name) {
    Body* body = &self->mBody;

    fn_7F04272C(body, name, 0x12);
    fn_7F042B20(body, &self->mLight);
    self->mBody.mObject->mParts[0].mModel->mOrigin.x = 0.0f;
    self->mBody.mObject->mParts[0].mModel->mOrigin.y = 0.0f;
    self->mBody.mObject->mParts[0].mModel->mOrigin.z = 0.0f;
    MatrixApply(at, &sStart, &self->mVelocity);
    self->mPosition.x = at->mRow[3].x;
    self->mPosition.y = at->mRow[3].y;
    self->mPosition.z = at->mRow[3].z;
    self->mSpin.x = RandomUnsigned(0x80);
    self->mSpin.y = 0x80;
    self->mSpin.z = RandomSigned(0x80);
    self->mRotation = gNoAngles;
    self->mMap = gCurrentMap;
    self->mTime = 0;
    fn_7F1E088C(at);
    self->mHasLanded = 0;
    return 0;
}

void* fn_7F0E1564(const Matrix* at, s32 name) {
    MissileLid* self = ActorNew(6, 0x2000, sizeof(MissileLid), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)MissileLidUpdate, (ActorFunc)MissileLidEnd);
        if (MissileLidInit(self, at, name) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
