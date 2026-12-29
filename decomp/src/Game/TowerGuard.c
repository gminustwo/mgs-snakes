#include "Engine/Memory.h"
#include "Engine/Script.h"
#include "Game/Effects.h"
#include "Game/Ground.h"
#include "Game/PlaceWatch.h"
#include "Game/ScriptLists.h"
#include "Game/Tower.h"
#include "Runtime/Stdio.h"

/* The actor of a guard of the tower, see Game/Ambusher.c; what he thinks is in TowerGuardThink.c, what he does in TowerGuardActs.c. */

static s32 sKeepsAway[kSquadSlots] = {2000, 5000, 2000, 3000, 16000, 16000, 16000, 16000};

/* Snake has gone to another map of the tower: he goes there too, as high as it is below or above. */
static void TowerGuardChangeMap(TowerGuard* self) {
    if (lbl_80555F78 == 1) {
        self->mControl.mMapBit = MapOfBits(lbl_80555F80[lbl_80555F7C])->mBit;
        if (self->mControl.mPosition.y > 0.0f) {
            self->mControl.mPosition.y -= 32000.0f;
        } else {
            self->mControl.mPosition.y = -32000.0f;
        }
        self->mPlace = -1;
        self->mWayGoal = -1;
        fn_8000D214("1ID[%d] %d %d %d\n", self->mNumber, self->mControl.mPosition.x, self->mControl.mPosition.y,
                    self->mControl.mPosition.z);
    } else if (lbl_80555F78 == 2) {
        self->mControl.mMapBit = MapOfBits(lbl_80555F80[lbl_80555F7C])->mBit;
        if (self->mControl.mPosition.y < 0.0f) {
            self->mControl.mPosition.y += 32000.0f;
        } else {
            self->mControl.mPosition.y = 32000.0f;
        }
        self->mPlace = -1;
        self->mWayGoal = -1;
        fn_8000D214("2ID[%d] %d %d %d\n", self->mNumber, self->mControl.mPosition.x, self->mControl.mPosition.y,
                    self->mControl.mPosition.z);
    }
}

static void TowerGuardShowObjects(TowerGuard* self) {
    if (self->mIsShown) {
        self->mBody.mObject->mFlags &= ~0x3000;
        self->mGun.mObject->mFlags &= ~0x3000;
    } else {
        self->mBody.mObject->mFlags |= 0x3000;
        self->mGun.mObject->mFlags |= 0x3000;
    }
}

static void TowerGuardUpdate(TowerGuard* self) {
    TowerGuardChangeMap(self);
    fn_7F0E8C5C(&self->mWork);
    fn_7F0E8E28(&self->mWork);
    TowerGuardAct(self);
    fn_7F0E8E64(&self->mWork);
    TowerGuardShowObjects(self);
    if (gTowerState == kTowerEnds) {
        ActorEnd(self);
    }
}

static void TowerGuardInitMark(TowerGuard* self) {
    RadarAdd(&self->mMark, &self->mControl.mPosition, 10, self->mControl.mMapBit);
    fn_7F03C1DC(&self->mMark, 2000.0f, -1600.0f);
    fn_7F041A9C(&self->mMark, self->mControl.mRotation.y, 0x200, gTowerLookLength, 1);
}

static void TowerGuardInitDoing(TowerGuard* self) {
    TowerDoes* doing = &self->mDoing;

    MemClear(doing, sizeof(TowerDoes));
    doing->x0_ = 0;
}

static s32 TowerGuardInitName(TowerGuard* self) {
    self->mControl.x9c_ = 0;
    self->mControl.mFlags |= 4;
    TowerGuardInitDoing(self);
    return 0;
}

static void TowerGuardRelease(TowerGuard* self) {
    TowerRemove(self->mNumber);
    RadarRemove(&self->mMark);
    fn_7F0E91E0(&self->mWork);
    AimTargetRemove(&self->mWork.mAim);
}

static void TowerGuardEnd(TowerGuard* self) {
    TowerGuardRelease(self);
}

static s32 TowerGuardInitPoints(TowerGuard* self) {
    Patrol* patrol = &gMaps->mWays->mPatrols[self->mPatrol];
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

static u16 sWaits[8] = {300, 15, 30, 60, 90, 0, 32001, 30000};

/* -1: the script names too many */
static s32 TowerGuardInitWaits(TowerGuard* self) {
    char* at;
    s32 i;

    for (i = 0; i < 8; i++) {
        self->mWaits[i] = sWaits[i];
    }
    at = ScriptFind('t');
    if (at != NULL) {
        if (ScriptListInts(at, &self->mWaits[1]) > 4) {
            fn_8000D214("Err Err Err  Set time Over\n");
            return -1;
        }
    }
    for (i = 0; i < 4; i++) {
        self->mYaws[i] = (u16)(i * 0x400);
    }
    at = ScriptFind('i');
    if (at != NULL) {
        if (ScriptListShorts(at, self->mYaws) > 4) {
            fn_8000D214("Err Err Err  Set Dir Over\n");
            return -1;
        }
    }
    return 0;
}

static s32 TowerGuardInit(TowerGuard* self, s32 name, s32 map) {
    s32 life = 0x240;
    s32 wake = 6000;
    s32 faint = 7;
    GuardWork* work = &self->mWork;
    char* at;
    s32 i;

    TowerGuardInitName(self);
    self->mNumber = TowerAdd(self);
    self->mActs.mNumber = self->mNumber;
    TowerGuardInitWaits(self);
    self->mPatrol = 0;
    at = ScriptFind('r');
    if (at != NULL) {
        self->mPatrol = ScriptValue(at);
    }
    at = ScriptFind('l');
    if (at != NULL) {
        life = ScriptValue(at);
    }
    self->mLifeFull = life;
    at = ScriptFind('f');
    if (at != NULL) {
        faint = ScriptValue(at);
    }
    self->mFaintFull = faint;
    self->mShotSpread = 0x40;
    at = ScriptFind('z');
    if (at != NULL) {
        self->mShotSpread = ScriptValue(at);
    }
    at = ScriptFind('b');
    if (at != NULL) {
        wake = ScriptValue(at);
    }
    self->x1c79_ = wake;                /* the game cuts it to a byte: a mistake */
    self->x1c7f_ = 0xFF;
    at = ScriptFind('g');
    if (at != NULL) {
        self->x1c7f_ = ScriptValue(at);
    }
    self->mKeepsAway = sKeepsAway[self->mNumber];
    self->x1d1c_ = self->mNumber;
    self->mPost = 0xFF;
    at = ScriptFind('n');
    if (at != NULL) {
        self->mPost = ScriptValue(at);
    }
    self->x1c7a_ = 'A';
    at = ScriptFind('a');
    if (at != NULL) {
        self->x1c7a_ = ScriptValue(at);
    }
    self->mSpeed = 0x1000;
    at = ScriptFind('s');
    if (at != NULL) {
        self->mSpeed += ScriptValue(at);
    }
    self->x1c7e_ = 1;
    TowerGuardInitPoints(self);
    self->mThink = 0;
    self->mThinkNow = 0;
    self->mThinkStep = 0;
    self->mThinkTime = 0;
    self->x1c30_ = 0;
    self->x1c2c_ = 0;
    self->x1c6c_ = 0;
    self->x1c34_ = 0;
    self->x1bfc_ = 0;
    self->mDoes = 0;
    self->x1ce0_ = 0;
    self->mGoal = self->mPoints[0];
    self->mGoalPlace = 0;
    self->mGoalMap = gCurrentMap;
    self->mAlarm = 0;
    self->mIsShown = 1;
    self->mLookYaw = 0;
    self->mLookWidth = 0x200;
    self->mLookLength = gTowerLookLength;
    self->x1c94_ = 0;
    self->x1c44_ = 0;
    self->x1c40_ = 0;
    self->x1ca4_ = gTowerNowhere;
    self->x1c58_ = 0;
    self->mControl.mPosition = self->mPoints[0];
    self->x1d90_ = 0;
    self->x1c7c_ = self->mPatrol;
    self->x1c7d_ = self->mPost;
    for (i = 0; i < 8; i++) {
        self->x1c9c_[i] = 0;
    }
    self->x1c9c_[7] = 7;
    self->x1c9c_[4] = -1;
    TowerGuardInitMark(self);
    self->mActs.xf24_ = 0x8000A2;
    fn_7F0E92D8(work, &self->mControl, name);
    fn_7F0E93A0(work, 0x1A8B3, 0x6EE2B2);
    self->mActs.mActor = self;
    work->mActor = self;
    fn_7F0E7514(work, &self->mBody, 0x23E574, &self->mControl, &self->mLighting);
    fn_7F0E6D08(work, &self->mControl, &self->mBody, &self->mActs);
    fn_7F0E785C(work, &self->mBody, &self->mGun, 0x1A613, 0);
    fn_7F0E7C68(work, &self->mBody, NULL, 0);
    fn_7F0E7CDC(work, &self->mActs, &self->mControl, &self->mBody, life, faint, wake, NULL);
    self->mActs.mCheck = fn_7F0F1118;
    at = ScriptFind('b');
    if (at != NULL) {
        self->mActs.x1124_ = ScriptValue(at);
    }
    if (fn_7F0E7424(&self->mWork, &self->mControl, &self->mActs) < 0) {
        return -1;
    }
    self->mActs.mObey = TowerGuardIsReady;
    self->mStart = self->mPoints[0];
    self->mStartMap = gCurrentMap;
    self->mStartPlace = fn_7F1025F8(self->mControl.mMap, &self->mControl.mPosition, -1);
    self->mWayGoal = self->mWayPlace = self->mStartPlace;
    self->mWayPoint = self->mStart;
    fn_7F0E986C(&self->mWork);
    return 0;
}

void* NewTowerGuard(s32 name, s32 map) {
    TowerGuard* self = ActorNew(6, 0x2000, sizeof(TowerGuard), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)TowerGuardUpdate, (ActorFunc)TowerGuardEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        TowerGuardInit(self, name, map);
    }
    return self;
}
