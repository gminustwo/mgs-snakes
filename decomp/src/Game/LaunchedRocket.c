#include "Engine/Actor.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Body.h"
#include "Game/Control.h"
#include "Game/LaunchedRocket.h"
#include "Game/Situation.h"
#include "Game/SoundPlace.h"
#include "Sdk/MTX.h"

typedef struct LaunchedRocket {
    Actor mActor;                   /* 0x000 */
    Control mControl;               /* 0x030 */
    u8 x110_[0xB0];
    Body mBody;                     /* 0x1C0 */
    Vec4 mTurns[9];                 /* 0x1EC  for its bones; only the first is set */
    Lighting mLighting;             /* 0x27C */
    Vec4 mVelocity;                 /* 0x2FC  seen from itself: it flies along -y, and -z is down */
    s32 mLife;                      /* 0x30C  frames */
    u8 x310_[0x10];
} LaunchedRocket;
CHECK_OFFSETOF(LaunchedRocket, mBody, 0x1C0);
CHECK_OFFSETOF(LaunchedRocket, mVelocity, 0x2FC);
CHECK_SIZEOF(LaunchedRocket, 0x320);

static void LaunchedRocketUpdate(LaunchedRocket* self) {
    Control* control = &self->mControl;

    PSVEC4Add(&control->mPosition, &control->mStep, &control->mPosition);
    TransformMake(&control->mPosition, &control->mRotation);
    TransformGet2(&self->mBody.mObject->mMatrix);
    self->mVelocity.z += kGravity;
    TransformDirections(&self->mVelocity, &control->mStep, 1);
    if (self->mLife < 0) {
        ActorEnd(self);
        return;
    }
    self->mLife--;
}

static void LaunchedRocketEnd(LaunchedRocket* self) {
    fn_7F023E10(&self->mControl);
    fn_7F042AAC(&self->mBody);
}

static s32 LaunchedRocketInitControl(LaunchedRocket* self, Matrix* from) {
    Control* control = &self->mControl;
    Vec4 step;

    if (fn_7F022FB4(control, 0x40000, gCurrentMap, 0) < 0) {
        return -1;
    }
    TransformSet(from);
    TransformPoints(&lbl_7F493220, &control->mPosition, 1);
    control->mRotation = control->mTurn = gNoAngles;
    TransformSet(from);
    TransformDirections(&self->mVelocity, &step, 1);
    control->mStep = step;
    VecToAngles(&step, &control->mRotation);
    control->mRotation.x -= 0x400;
    return 0;
}

static s32 LaunchedRocketInitBody(LaunchedRocket* self, Matrix* from) {
    Body* body = &self->mBody;

    fn_7F04272C(body, 0xB932DA, 2);
    if (body->mObject == NULL) {
        return -1;
    }
    fn_7F042C1C(body, self->mTurns);
    fn_7F042B20(body, &self->mLighting);
    LightsAt(&from->mRow[3], &self->mLighting, NULL);
    body->mObject->mMatrix = *from;
    self->mTurns[0] = lbl_7F493220;
    return 0;
}

static s32 LaunchedRocketInit(LaunchedRocket* self, Matrix* from, s32 r4) {
    Vec4 at;                        /* set, but not used: the Stinger looks for a wall from there (Game/StingerMissile.c) */
    Vec4 place;
    Vec4* to = &at;

    self->mVelocity.x = 0.0f;
    self->mVelocity.y = -180.0f;
    self->mVelocity.z = -2.0f;
    if (LaunchedRocketInitControl(self, from) < 0) {
        return -1;
    }
    MatrixGetPlace(from, &place);
    *to = self->mControl.mPosition;
    to->y = place.y;
    if (LaunchedRocketInitBody(self, from) < 0) {
        return -1;
    }
    self->mLife = 160;
    SoundPlayAt(0x4C, &self->mControl.mPosition, 1);
    NoiseMake(10, &self->mControl.mPosition, self->mControl.mMapBit);
    return 0;
}

void* NewLaunchedRocket(Matrix* from, s32 r4) {
    LaunchedRocket* self = ActorNew(8, 0x2000, sizeof(LaunchedRocket), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)LaunchedRocketUpdate, (ActorFunc)LaunchedRocketEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (LaunchedRocketInit(self, from, r4) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
