#include "Engine/Script.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Effects.h"
#include "Game/GameTask.h"
#include "Game/Raven.h"
#include "Game/RoadGuard.h"

/* The actor of a guard on the road. Game/RoadGuard.h tells more. */

#define kKindsJeep 0x203E0ULL           /* attacks that throw him away: the jeep's (a guess) */

static Vec4 sSize = {25.0f, 175.0f, 175.0f, 0.0f};
static Vec4 sScale = {0.5f, 0.5f, 0.5f, 1.0f};      /* the whole chase is half as large as the rest of the game */

static void RoadGuardHit(Target* attack, Target* target, void* data) {
    RoadGuard* self = data;

    if (self->mControl.mPosition.z < -13200.0f) {
        TargetForget(target);
        return;
    }
    if (!(target->mHit & 1)) {
        return;
    }
    if (!(attack->mFlags & 1)) {
        return;
    }
    if (attack->mKind & kKindsJeep) {
        if (attack->mPosition.x < target->mPosition.x) {
            self->mSide = 1;
        } else {
            self->mSide = -1;
        }
    }
    TargetHurt(attack, target);
    if (gPlayStopWait && target->mDamage->mLife <= 0) {
        target->mDamage->mLife = 1;
    }
}

static void RoadGuardSetup(RoadGuard* self, FigureTargetsSetup* setup, TargetFunc hit) {
    setup->mData = self;
    setup->mDamage = &self->mDamage;
    setup->mFunc = hit;
    setup->mTargets = self->mTargets;
    setup->mSize = &sSize;
    setup->mLife = self->mLife;
    setup->mStamina = self->mStamina;
    setup->x20_ = &self->xe60_;
    setup->mControl = &self->mControl;
    setup->mBody = &self->mBody;
    setup->mSide = 2;
    setup->mTouch = NULL;
}

static void RoadGuardInitAim(RoadGuard* self) {
    fn_7F0B2258(&self->mAim, self->mTargets, 1, &self->mBody, &self->mControl, &self->mControl.mMap, 2);
}

static void RoadGuardInitMark(RoadGuard* self) {
    RadarAdd(&self->mMark, &self->mControl.mPosition, 10, self->mControl.mMapBit);
    fn_7F03C1DC(&self->mMark, 2000.0f, -1600.0f);
    fn_7F041A9C(&self->mMark, self->mControl.mRotation.y, 0x200, 2000.0f, 1);
}

static void RoadGuardUpdate(RoadGuard* self) {
    Angles* road = &gJeepChase.mStepBefore;
    Control* control = &self->mControl;
    Vec4 step;
    s32 i;
    Vec4* point;

    ShortsToFloats(&road->x, &step.x);
    VecAdd(&control->mPosition, &step, &control->mPosition);
    ShortsAdd(&self->mPlace.x, &road->x, &self->mPlace.x);
    ShortsAdd(&self->mGoal.x, &road->x, &self->mGoal.x);
    point = self->mPoints;
    for (i = self->mPointCount; i > 0; i--) {
        Vec4 by;

        ShortsToFloats(&road->x, &by.x);
        VecAdd(point, &by, point);
        point++;
    }
    if (control->mPosition.z > 16000.0f) {
        ActorEnd(self);
    }
    fn_7F04291C(&self->mBody);
    if (self->mIsThrown) {
        control->mStep.x = self->mThrow.x;
        control->mStep.z = self->mThrow.z;
    }
    control->mHeight = self->mBody.mHeight / 2.0f;
    control->mStep.x *= 0.5f;
    control->mStep.y *= 0.5f;
    control->mStep.z *= 0.5f;
    fn_7F023170(control);
    TransformToObject(self->mBody.mObject);
    fn_7F09199C(&self->mBody.mObject->mMatrix, &sScale);
    TransformSet(&self->mBody.mObject->mMatrix);
    fn_7F0429C4(&self->mBody);
    LightsAt(&self->mControl.mPosition, &self->mLight, &self->mBody.mObject->mLights);
    RoadGuardFrame(self);
}

/* A place as the script has it to one on the road. */
static void PlaceOnRoad(Vec4* at) {
    at->x *= 0.5f;
    at->y *= 0.5f;
    at->z *= 0.5f;
    VecAdd(at, &gJeepChase.x38_, at);
}

static s32 RoadGuardInit(RoadGuard* self, s32 name, s32 map) {
    Control* control = &self->mControl;
    Body* body;
    Body* gun;
    Vec4* point;
    s32 i;
    FigureTargetsSetup setup;
    Angles place;

    if (fn_7F022FB4(control, name, map, 0) < 0) {
        return -1;
    }
    fn_7F0242F4(control, ScriptFind('p'), ScriptFind('d'));
    fn_7F024060(control, 3);
    fn_7F0688B0(control, 4);
    if ((self->mPointCount = ScriptNumber('n', 0)) > 0 && ScriptFind('a') != NULL) {
        point = self->mPoints;
        for (i = self->mPointCount; i > 0; i--) {
            ScriptFloats3(ScriptMore(), &point->x);
            PlaceOnRoad(point);
            point++;
        }
    }
    PlaceOnRoad(&control->mPosition);
    body = &self->mBody;
    gun = &self->mGun;
    fn_7F04272C(body, 0x914575, 0x1000122);
    fn_7F042C2C(body, 2, 0x1A8B3, 0x20000);
    fn_7F042B20(body, &self->mLight);
    fn_7F042B6C(body, &control->mStep);
    fn_7F042C94(body, 0, 0, 0, 0xFFFFF, 0);
    fn_7F023E5C(control, body);
    control->x9c_ |= 0x20;
    control->mFlags |= 4;
    self->mModel = self->mBody.mObject->mModel;
    fn_7F04272C(gun, 0x6174AD, 0x12);
    fn_7F042B20(gun, &self->mLight);
    fn_7F042B74(gun, body, 6);
    self->mLife = 15;
    self->mStamina = 15;
    self->mSpread = 5;
    RoadGuardSetup(self, &setup, RoadGuardHit);
    fn_7F0B1A5C(&setup, 0);
    RoadGuardInitAim(self);
    RoadGuardInitMark(self);
    control->x40_ = 0;
    control->mFlags |= 1;
    self->xf44_ = 0;
    self->mHasSeen = 0;
    self->mState = 0;
    FloatsToShorts(&control->mPosition.x, &place.x);
    self->mPlace = place;
    FloatsToShorts(&self->mPoints[0].x, &place.x);
    self->mGoal = place;
    ActorLink(self, self->mHeadActor = fn_7F22DD68(&self->mBody.mObject->mParts[12], self->mTargets, &self->mControl));
    self->xfa0_ = 1;
    ActorLink(self, fn_7F3828F4(&self->mBody, &self->xfa0_, 7));
    self->mFalls = 0;
    self->mSide = 0;
    self->mSeenTime = 0;
    return 0;
}

static void RoadGuardEnd(RoadGuard* self) {
    TargetEnd(self->mTargets);
    AimTargetRemove(&self->mAim);
    RadarRemove(&self->mMark);
    fn_7F042AAC(&self->mGun);
    fn_7F023E10(&self->mControl);
    fn_7F042AAC(&self->mBody);
}

void* NewRoadGuard(s32 name, s32 map) {
    RoadGuard* self = ActorNew(6, 0x2000, sizeof(RoadGuard), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)RoadGuardUpdate, (ActorFunc)RoadGuardEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mName = name;
        if (RoadGuardInit(self, name, map) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
