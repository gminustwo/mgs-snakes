#include "Engine/Memory.h"
#include "Engine/Script.h"
#include "Game/Ambush.h"
#include "Game/Effects.h"
#include "Game/Ground.h"

/* The actor of an ambush's guard, see Game/Genome.c; what he thinks is in AmbusherThink.c, what he does in AmbusherActs.c. */

static s32 sKeepsAway[kSquadSlots] = {3000, 4000, 7000, 8000, 8000, 8000, 8000, 8000};

static void AmbusherShow(Ambusher* self) {
    if (self->mIsShown) {
        self->mBody.mObject->mFlags &= ~0x3000;
        self->mGun.mObject->mFlags &= ~0x3000;
    } else {
        self->mBody.mObject->mFlags |= 0x3000;
        self->mGun.mObject->mFlags |= 0x3000;
    }
}

static void AmbusherUpdate(Ambusher* self) {
    fn_7F0E8C5C(&self->mWork);
    fn_7F0E8E28(&self->mWork);
    AmbusherAct(self);
    fn_7F0E8E64(&self->mWork);
    AmbusherShow(self);
    if (gAmbushState == kAmbushOver && gAmbush.mSlots[self->mSetup.mNumber].mState == kSlotOut) {
        ActorEnd(self);
    }
}

static void AmbusherInitMark(Ambusher* self) {
    RadarAdd(&self->mMark, &self->mControl.mPosition, 10, self->mControl.mMapBit);
    fn_7F03C1DC(&self->mMark, 2000.0f, -1600.0f);
    fn_7F041A9C(&self->mMark, self->mControl.mRotation.y, 0x200, 2000.0f, 1);
}

static void AmbusherInitDoing(Ambusher* self) {
    GenomeDoes* doing = &self->mDoing;

    MemClear(doing, sizeof(GenomeDoes));
    doing->x0_ = 0;
    doing->x1c_ = 450;
}

static s32 AmbusherInitName(Ambusher* self) {
    self->mControl.x9c_ |= 0x20;
    self->mControl.mFlags |= 4;
    AmbusherInitDoing(self);
    return 0;
}

static void AmbusherEnd(Ambusher* self) {
    AmbushRemove(self->mSetup.mNumber);
    RadarRemove(&self->mMark);
    fn_7F0E91E0(&self->mWork);
    AimTargetRemove(&self->mWork.mAim);
}

static s32 AmbusherInitPoints(Ambusher* self) {
    GenomeSetup* setup = &self->mSetup;
    Patrol* patrol = &gMaps->mWays->mPatrols[setup->mPatrols[setup->mPatrol]];
    PatrolPoint* point;
    s32 i;

    self->mPointCount = patrol->mCount;
    point = patrol->mPoints;
    for (i = 0; i < self->mPointCount; i++) {
        self->mPoints[i].x = point->x;
        self->mPoints[i].y = point->y;
        self->mPoints[i].z = point->z;
        self->mPoints[i].w = point->mYaw;
        point++;
    }
    return 0;
}

static s32 AmbusherInit(Ambusher* self, s32 name, s32 map) {
    s32 life = 0x300;
    s32 faint = 7;
    GuardWork* work = &self->mWork;
    char* at;
    s32 i;

    AmbusherInitName(self);
    self->mSetup.mNumber = AmbushAdd(self);
    self->mActs.mNumber = self->mSetup.mNumber;
    self->mSetup.mPatrols[0] = 0;
    self->mSetup.mPatrol = 0;
    at = ScriptFind('r');
    if (at != NULL) {
        self->mSetup.mPatrols[0] = ScriptValue(at);
    }
    at = ScriptFind('l');
    if (at != NULL) {
        life = ScriptValue(at);
    }
    at = ScriptFind('f');
    if (at != NULL) {
        faint = ScriptValue(at);
    }
    self->mShotSpread = 0x40;
    at = ScriptFind('z');
    if (at != NULL) {
        self->mShotSpread = ScriptValue(at);
    }
    self->mSetup.x1_ = 'A';
    at = ScriptFind('b');
    if (at != NULL) {
        self->mSetup.x1_ = ScriptValue(at);
    }
    self->mKeepsAway = sKeepsAway[self->mSetup.mNumber];
    self->mSetup.x4_[self->mSetup.mPatrol] = 0xFF;
    at = ScriptFind('n');
    if (at != NULL) {
        ScriptReadBytes(at, (s8*)self->mSetup.x4_);
    }
    self->mSetup.x2_ = 'A';
    at = ScriptFind('a');
    if (at != NULL) {
        self->mSetup.x2_ = ScriptValue(at);
    }
    AmbusherInitPoints(self);
    AmbusherInitMark(self);
    self->mActs.xf24_ = 0x8000A2;
    fn_7F0E92D8(work, &self->mControl, name);
    fn_7F0E93A0(work, 0x1A8B3, 0x6EE2B2);
    self->mActs.mActor = self;
    work->mActor = self;
    self->mControl.mPosition = self->mPoints[0];
    self->mControl.mRotation.y = self->mPoints[0].w;
    fn_7F0E7514(work, &self->mBody, 0x656E74, &self->mControl, &self->mLighting);
    fn_7F0E6D08(work, &self->mControl, &self->mBody, &self->mActs);
    fn_7F0E785C(work, &self->mBody, &self->mGun, 0x6174AD, 0);
    fn_7F0E7C68(work, &self->mBody, NULL, 0);
    fn_7F0E7CDC(work, &self->mActs, &self->mControl, &self->mBody, life, faint, 6000, NULL);
    self->mActs.mCheck = fn_7F0F1118;
    self->x1af4_ = 0;
    self->x1afc_ = 0;
    self->x1af8_ = 0;
    self->x1b00_ = 0;
    self->mDoes = 0;
    self->mGoal = self->mPoints[0];
    self->mGoalPlace = 0;
    self->mGoalMap = gCurrentMap;
    self->mAlarm = 0;
    self->mIsShown = 1;
    self->mLookYaw = 0;
    self->mLookWidth = 0x200;
    self->mLookLength = gAmbusherLookLength;
    self->x1b10_ = 0;
    self->x1b0c_ = 0;
    self->x1b68_ = gAmbusherNoPoint;
    self->x1b20_ = 0;
    self->mControl.mPosition = self->mPoints[0];
    self->x1c04_ = 0;
    self->x1b28_ = 0;
    self->x1b2a_ = 0;
    self->mSetup.mPatrol = 0;
    for (i = 0; i < 8; i++) {
        self->x1b60_[i] = 0;
    }
    self->x1b60_[7] = 23;
    self->x1b60_[4] = -1;
    if (fn_7F0E7424(&self->mWork, &self->mControl, &self->mActs) < 0) {
        return -1;
    }
    self->mActs.mObey = AmbusherIsReady;
    self->mActs.xf46_ = 9;
    self->mSeenNext = 0;
    self->mStart = self->mPoints[0];
    self->mStartMap = gCurrentMap;
    self->mStartPlace = fn_7F1025F8(self->mControl.mMap, &self->mControl.mPosition, -1);
    self->mWayGoal = self->mWayPlace = self->mStartPlace;
    self->mWayPoint = self->mStart;
    fn_7F0E986C(&self->mWork);
    return 0;
}

void* NewAmbusher(s32 name, s32 map) {
    Ambusher* self = ActorNew(6, 0x2000, sizeof(Ambusher), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)AmbusherUpdate, (ActorFunc)AmbusherEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        AmbusherInit(self, name, map);
    }
    return self;
}
