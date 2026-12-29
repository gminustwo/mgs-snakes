#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/ObjectFlags.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/GlassPane.h"
#include "Game/Body.h"
#include "Game/JeepChase.h"
#include "Game/PadVibration.h"
#include "Game/Raven.h"
#include "Game/RoadGate.h"
#include "Game/SoundPlace.h"
#include "Game/Target.h"

/* The barriers on the road of the jeep chase: each of the two breaks in two when it is shot, or when the jeep has driven through it, and
   the pieces fly and bounce off the road. They move with the road, as it is the jeep that stays. Also the lesser things around them. */

typedef struct GateHalf {
    Body mBody;                     /* 0x00 */
    Angles mPlace;                  /* 0x2C  millimeters */
    Angles mStep;                   /* 0x34 */
    Angles mRotation;               /* 0x3C */
    Angles mSpin;                   /* 0x44 */
    s32 x4c_;
} GateHalf;
CHECK_SIZEOF(GateHalf, 0x50);

typedef struct RoadGate {
    ActorListEnd mActor;            /* 0x000  as much as an actor that has no owner needs */
    Control mControl;               /* 0x020 */
    u8 x100_[0xB0];
    Body mBody;                     /* 0x1B0 */
    Lighting mLight;                /* 0x1DC */
    GateHalf mHalves[2];            /* 0x25C */
    Target mTarget;                 /* 0x300 */
    TargetDamage mDamage;           /* 0x3C0 */
    Matrix mMatrix;                 /* 0x3E0  only its place is ever set */
    s32 mSide;                      /* 0x420  which of the two */
    s32 mZ;                         /* 0x424  how far in front of the jeep */
    s32 mIsBroken;                  /* 0x428 */
    s32 x42c_;
} RoadGate;
CHECK_SIZEOF(RoadGate, 0x430);
CHECK_OFFSETOF(RoadGate, mTarget, 0x300);


static Angles sThing0 = {-12, 1037, 1787};
static Angles sThing1 = {-12, 1037, 212};
static Angles sThing2 = {-275, 1037, 1575};
static Angles sThing3 = {275, 1037, 1575};
static Angles sThing4 = {-275, 1037, 412};
static Angles sThing5 = {275, 1037, 412};

/* One of six things around the barriers; the first two stand along the road. */
void* fn_7F0BA528(s32 name, const Angles* place, s32 which) {
    Vec4 at;
    Angles sum;
    Angles rotation;

    ShortsToFloats(&place->x, &at.x);
    switch (which) {
    case 0:
        ShortsAdd(&place->x, &sThing0.x, &sum.x);
        break;
    case 1:
        ShortsAdd(&place->x, &sThing1.x, &sum.x);
        break;
    case 2:
        ShortsAdd(&place->x, &sThing2.x, &sum.x);
        break;
    case 3:
        ShortsAdd(&place->x, &sThing3.x, &sum.x);
        break;
    case 4:
        ShortsAdd(&place->x, &sThing4.x, &sum.x);
        break;
    case 5:
        ShortsAdd(&place->x, &sThing5.x, &sum.x);
        break;
    }
    rotation = gNoAngles;
    ShortsToFloats(&sum.x, &at.x);
    if (which == 0 || which == 1) {
        NewGlassPaneAt(0x585D31, 0x9BDC8A, 0xE6073, 0x3F96BA, &rotation, &at, 2);
    } else {
        rotation.y = 0x400;
        NewGlassPaneAt(0x585D32, 0x9BDC8A, 0xE6073, 0x3F96BA, &rotation, &at, 2);
    }
    return NULL;
}

static u8 sBreaks[4] = {7, 25, 0, 0};

static void RoadGateBreak(RoadGate* self) {
    Vec4* place = &self->mControl.mPosition;
    GateHalf* halves = self->mHalves;
    GateHalf* second;

    self->mTarget.mDamage->mLife = 255;
    self->mBody.mObject->mFlags |= 0x3000;
    fn_7F04272C(&halves[0].mBody, 0x246E22, 0x12);
    fn_7F042B20(&halves[0].mBody, &self->mLight);
    second = &halves[1];
    fn_7F04272C(&second->mBody, 0x246E23, 0x12);
    fn_7F042B20(&second->mBody, &self->mLight);
    halves[0].mPlace.y = halves[1].mPlace.y = (s32)place->y;
    halves[0].mPlace.z = halves[1].mPlace.z = (s32)place->z;
    halves[0].mPlace.x = place->x + self->mTarget.mSize.x / 2.0f;
    halves[1].mPlace.x = place->x - self->mTarget.mSize.x / 2.0f;
    FloatsToShorts(&self->mTarget.mDamage->x00_.x, &halves[0].mStep.x);
    FloatsToShorts(&self->mTarget.mDamage->x00_.x, &halves[1].mStep.x);
    halves[0].mSpin.x = 300;
    halves[0].mSpin.y = -160;
    halves[0].mRotation.z = 500;
    halves[1].mSpin.x = 200;
    halves[1].mSpin.y = 20;
    halves[1].mRotation.z = -200;
    halves[0].mStep.x = 50;
    halves[0].mStep.y = -10;
    halves[0].mStep.z = -170;
    halves[1].mStep.x = 80;
    halves[1].mStep.y = 50;
    halves[1].mStep.z = -50;
    self->mIsBroken = 1;
    SoundPlayVolume(place, 0x7A0, 63);
    NewPadVibration(sBreaks, kAdds | 1);
}

static void RoadGateUpdate(RoadGate* self) {
    Vec4 scale = {0.5f, 0.5f, 0.5f, 1.0f};
    Angles* step;
    Control* control = &self->mControl;
    Target* target;
    Angles place;

    if (gJeepChase.mStepBefore.z != 0) {
        LightsAt(&control->mPosition, &self->mLight, &self->mBody.mObject->mLights);
    }
    target = &self->mTarget;
    if (self->mZ > -2000 && self->mSide == 1 && !self->mIsBroken) {
        RoadGateBreak(self);
    }
    FloatsToShorts(&control->mPosition.x, &place.x);
    step = &gJeepChase.mStepBefore;
    ShortsAdd(&place.x, &step->x, &place.x);
    self->mZ += gJeepChase.mStepBefore.z;
    if (self->mZ > 32000) {
        ActorEnd(self);
        return;
    }
    ShortsToFloats(&place.x, &control->mPosition.x);
    self->mMatrix.mRow[3].x = control->mPosition.x;
    self->mMatrix.mRow[3].y = control->mPosition.y;
    self->mMatrix.mRow[3].z = control->mPosition.z;
    fn_7F023170(control);
    fn_7F0427FC(&self->mBody);
    fn_7F09199C(&self->mBody.mObject->mMatrix, &scale);
    if (self->mIsBroken) {
        s32 i;
        GateHalf* half = self->mHalves;

        for (i = 2; i > 0; i--) {
            Angles ground;
            Vec4 at;

            half->mStep.y -= 27;
            ShortsAdd(&half->mPlace.x, &step->x, &half->mPlace.x);
            ShortsAdd(&half->mPlace.x, &half->mStep.x, &half->mPlace.x);
            ShortsAdd(&half->mRotation.x, &half->mSpin.x, &half->mRotation.x);
            fn_7F093820(half->mPlace.z, &ground.x);
            if (half->mPlace.y < ground.y) {
                half->mPlace.y = ground.y;
                half->mStep.x = half->mStep.x / 2;
                half->mStep.y = -(half->mStep.y / 2);
                half->mStep.z = half->mStep.z / 2;
                half->mSpin.x = half->mSpin.x / 2;
                half->mSpin.y = -(half->mSpin.y / 2);
                half->mRotation.z = -(half->mRotation.z / 2);
                half->mPlace.y = ground.y;
            }
            ShortsToFloats(&half->mPlace.x, &at.x);
            TransformMake(&at, &half->mRotation);
            fn_7F0427FC(&half->mBody);
            fn_7F09199C(&half->mBody.mObject->mMatrix, &scale);
            half++;
        }
    }
    TargetSetPlace(target, &self->mControl.mPosition, gCurrentMap);
}

static void RoadGateEnd(RoadGate* self) {
    TargetEnd(&self->mTarget);
    if (self->mHalves[0].mBody.mObject != NULL) {
        fn_7F042AAC(&self->mHalves[0].mBody);
        fn_7F042AAC(&self->mHalves[1].mBody);
    }
    fn_7F023E10(&self->mControl);
    fn_7F042AAC(&self->mBody);
}

/* 0x203E0: the weapons that break it */
static void RoadGateHit(Target* attack, Target* target, void* data) {
    RoadGate* self = data;

    if (!self->mIsBroken && target->mHit & 1 && attack->mKind & 0x203E0) {
        RoadGateBreak(self);
    }
}

static void RoadGateMakeTarget(RoadGate* self) {
    Target* target = &self->mTarget;
    ModelPart* model = self->mBody.mObject->mParts[0].mModel;
    Vec4 size;
    Vec4 push;

    size.x = (model->mMax.x - model->mMin.x) / 4.0f;
    size.y = (model->mMax.y - model->mMin.y) / 4.0f;
    size.z = (model->mMax.z - model->mMin.z) / 4.0f;
    push = lbl_7F493220;
    size.y = 0.0f;
    TargetInit(target, 0x2000001, gCurrentMap, 3, &size, &lbl_7F493220);
    TargetSetDamage(target, &self->mDamage, 1, 0xFFFF, 3, 0, &push);
    TargetSetFunc(target, RoadGateHit, self);
    TargetAdd(target);
    TargetSetPlace(target, &self->mControl.mPosition, gCurrentMap);
}

static s32 RoadGateInit(RoadGate* self, s32 name, Vec4* place) {
    Control* control = &self->mControl;
    Body* body;

    if (fn_7F022FB4(control, name, gCurrentMap, 0) < 0) {
        return -1;
    }
    fn_7F023F7C(control, -1, -2, -1);
    fn_7F0688B0(control, 0);
    self->mMatrix = lbl_7F471C90;
    control->mPosition = *place;
    control->mRotation = gNoAngles;
    control->mTurn = control->mRotation;
    control->mStep = lbl_7F493220;
    self->mZ = place->z;
    if (self->mZ > 0) {
        self->mZ -= 0x10000;
    }
    body = &self->mBody;
    if (self->mSide == 0) {
        fn_7F04272C(body, 0x5C0288, 0x12);
    } else {
        fn_7F04272C(body, 0x5C0289, 0x12);
    }
    fn_7F042B20(body, &self->mLight);
    RoadGateMakeTarget(self);
    self->mIsBroken = 0;
    return 0;
}

static Vec4 sLeft = {-1250.0f, 562.0f, 1375.0f};
static Vec4 sRight = {1250.0f, 562.0f, 625.0f};

void* fn_7F0BAE78(s32 name, const Angles* place, s32 side) {
    Vec4 at;
    Vec4 from;
    RoadGate* self;

    ShortsToFloats(&place->x, &from.x);
    self = ActorNew(6, 0x2000, sizeof(RoadGate), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)RoadGateUpdate, (ActorFunc)RoadGateEnd);
        self->mSide = side;
        if (side == 0) {
            VecAdd(&from, &sLeft, &at);
        } else {
            VecAdd(&from, &sRight, &at);
        }
        if (RoadGateInit(self, name, &at) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
