#include "Engine/Actor.h"
#include "Engine/Ease.h"
#include "Engine/GameState.h"
#include "Engine/Matrix.h"
#include "Engine/Object.h"
#include "Engine/ObjectFlags.h"
#include "Engine/Refraction.h"
#include "Engine/Script.h"
#include "Engine/Vector.h"
#include "Game/Ground.h"
#include "Game/Items.h"
#include "Game/LightTrail.h"
#include "Game/MerylAlly.h"
#include "Game/Ninja.h"
#include "Game/NinjaImage.h"
#include "Game/Situation.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"
#include "Game/WeaponUse.h"
#include "Runtime/Stdio.h"
#include "Sdk/MTX.h"

/* The cyborg ninja's actor: his setup from the script, his frame, and the camera that films the fight. What he does is in NinjaAct.c,
 * why in NinjaPhases.c. */

enum {                              /* Ninja.mFilm */
    kFilmStart = 0,                 /* into the room, from one place */
    kFilmSnake = 1,                 /* goes along with Snake */
    kFilmSnakeSlow = 2,             /* back to him, slowly; then kFilmSnake */
    kFilmNear = 3,                  /* closer to him; then kFilmSnakeSlow */
    kFilmNothing = 4,
    kFilmFall = 5,                  /* 5 to 8: his goal, from above; then a still picture, one of two by where the goal is */
    kFilmGoal = 6,                  /* no picture */
    kFilmFall2 = 7,
    kFilmFall3 = 8
};

extern Control* lbl_805618EC;       /* his, never read here */
extern s32* sFilm;                  /* 805618E8  his mFilm */
extern Ninja* sNinja;               /* 805618E4 */
extern s32 sFilmTime;               /* 805618E0  frames since mFilm changed */
extern s32 sFilmSide;               /* 805618DC  which one of two pictures comes next */
extern s32 lbl_805618D0[3];

static void ClampPlace(Vec4* at, const Vec4* middle) {
    at->x = ClampAround(at->x, middle->x, 250);
    at->y = ClampAround(at->y, middle->y, 100);
    at->z = ClampAround(at->z, middle->z, 250);
}

/* The camera films him another way from now on. */
void NinjaSetFilm(s32 film) {
    *sFilm = film;
    sFilmTime = 0;
}

static void NinjaFilmStart(Ninja* self) {
    self->mCamera->mHeld = 1;
    fn_7F026B44(self->mCamera->mView);
    self->mCamera->mEye.x = -6757.0f;
    self->mCamera->mEye.y = 1096.0f;
    self->mCamera->mEye.z = -399.0f;
    self->mCamera->mTarget.x = -10293.0f;
    self->mCamera->mTarget.y = 2097.0f;
    self->mCamera->mTarget.z = -7477.0f;
    sFilmTime++;
}

/* These return 1 while the camera goes along, 0 when it stands still. */
static s32 NinjaFilmFall(Ninja* self) {
    s32 follows = 1;

    if (sFilmTime <= 60) {
        self->mCamera->mAngles.x = 0x280;
        self->mCamera->mAngles.y = 0x800;
        self->mCamera->mAngles.z = 0;
        self->mCamera->mDistance = 8000;
        self->mCamera->mTarget = sNinja->mGoal;
        if (sNinja->mGoal.x > -2000.0f) {
            sFilmSide = 0;
        } else {
            sFilmSide = 1;
        }
    } else {
        self->mCamera->mHeld = 1;
        fn_7F026B44(self->mCamera->mView);
        if (sFilmSide == 0) {
            self->mCamera->mEye.x = 2320.0f;
            self->mCamera->mEye.y = 673.0f;
            self->mCamera->mEye.z = -178.0f;
            self->mCamera->mTarget.x = 4242.0f;
            self->mCamera->mTarget.y = 2373.0f;
            self->mCamera->mTarget.z = -7850.0f;
        } else {
            self->mCamera->mEye.x = -4335.0f;
            self->mCamera->mEye.y = 673.0f;
            self->mCamera->mEye.z = 708.0f;
            self->mCamera->mTarget.x = -8444.0f;
            self->mCamera->mTarget.y = 2365.0f;
            self->mCamera->mTarget.z = -5939.0f;
        }
        follows = 0;
    }
    sFilmTime++;
    return follows;
}

static void NinjaFilmGoal(Ninja* self) {
    if (sFilmTime == 0) {
        fn_7F026B44(self->mCamera->mView);
    }
    self->mCamera->mDistance = 8000;
    self->mCamera->mTarget = sNinja->mGoal;
    self->mCamera->mAngles.x = 0x280;
    self->mCamera->mAngles.y = 0x800;
    self->mCamera->mAngles.z = 0;
    sFilmTime++;
}

static s32 NinjaFilmFall2(Ninja* self) {
    s32 follows = 1;

    if (sFilmTime == 0) {
        fn_7F026B44(self->mCamera->mView);
    }
    if (sFilmTime <= 60) {
        self->mCamera->mAngles.x = 0x280;
        self->mCamera->mAngles.y = 0x800;
        self->mCamera->mAngles.z = 0;
        self->mCamera->mDistance = 8000;
        self->mCamera->mTarget = sNinja->mGoal;
        if (sNinja->mGoal.x > -2000.0f) {
            sFilmSide = 0;
        } else {
            sFilmSide = 1;
        }
    } else {
        self->mCamera->mHeld = 1;
        fn_7F026B44(self->mCamera->mView);
        if (sFilmSide == 0) {
            self->mCamera->mEye.x = 1751.0f;
            self->mCamera->mEye.y = 756.0f;
            self->mCamera->mEye.z = -791.0f;
            self->mCamera->mTarget.x = 6670.0f;
            self->mCamera->mTarget.y = 2087.0f;
            self->mCamera->mTarget.z = -6957.0f;
        } else {
            self->mCamera->mEye.x = -4967.0f;
            self->mCamera->mEye.y = 495.0f;
            self->mCamera->mEye.z = 514.0f;
            self->mCamera->mTarget.x = -7025.0f;
            self->mCamera->mTarget.y = 2836.0f;
            self->mCamera->mTarget.z = -6707.0f;
        }
        follows = 0;
    }
    sFilmTime++;
    return follows;
}

static s32 NinjaFilmFall3(Ninja* self) {
    s32 follows = 1;

    if (sFilmTime <= 120) {
        self->mCamera->mAngles.x = 0x280;
        self->mCamera->mAngles.y = 0x800;
        self->mCamera->mAngles.z = 0;
        self->mCamera->mDistance = 8000;
        self->mCamera->mTarget = sNinja->mGoal;
    }
    if (sFilmTime > 90) {
        self->mCamera->mHeld = 1;
        fn_7F026B44(self->mCamera->mView);
        if (sNinja->mGoal.x > -2000.0f) {
            self->mCamera->mEye.x = 1224.0f;
            self->mCamera->mEye.y = 367.0f;
            self->mCamera->mEye.z = 610.0f;
            self->mCamera->mTarget.x = 6223.0f;
            self->mCamera->mTarget.y = 1567.0f;
            self->mCamera->mTarget.z = -5538.0f;
        } else {
            self->mCamera->mEye.x = -6308.0f;
            self->mCamera->mEye.y = 425.0f;
            self->mCamera->mEye.z = 1773.0f;
            self->mCamera->mTarget.x = -3591.0f;
            self->mCamera->mTarget.y = 1852.0f;
            self->mCamera->mTarget.z = -5606.0f;
        }
        follows = 0;
    }
    sFilmTime++;
    return follows;
}

static void NinjaFilmNear(Ninja* self) {
    Vec4 at = self->mCamera->mTarget;

    ClampPlace(&at, &gSnakePosition);
    EaseFAllBy4(&self->mCamera->mTarget, &at, 3);
    self->mCamera->mAngles.x = 0x280;
    self->mCamera->mAngles.y = EaseBy2(self->mCamera->mAngles.y, 0x800);
    self->mCamera->mAngles.z = 0;
    self->mCamera->mDistance = EaseBy2(self->mCamera->mDistance, 4000);
    if (sFilmTime >= 128) {
        NinjaSetFilm(kFilmSnakeSlow);
    } else {
        sFilmTime++;
    }
}

static void NinjaFilmSnake(Ninja* self) {
    Vec4 at = self->mCamera->mTarget;

    ClampPlace(&at, &gSnakePosition);
    EaseFAllBy4(&self->mCamera->mTarget, &at, 3);
    self->mCamera->mDistance = 8000;
    self->mCamera->mAngles.x = 0x280;
    self->mCamera->mAngles.y = 0x800;
    self->mCamera->mAngles.z = 0;
    sFilmTime++;
}

static void NinjaFilmSnakeSlow(Ninja* self) {
    EaseFAllBy8(&self->mCamera->mTarget, &gSnakePosition, 3);
    self->mCamera->mAngles.x = 0x280;
    self->mCamera->mAngles.y = 0x800;
    self->mCamera->mAngles.z = 0;
    self->mCamera->mDistance = EaseBy2(self->mCamera->mDistance, 8000);
    if (sFilmTime >= 64) {
        NinjaSetFilm(kFilmSnake);
    } else {
        sFilmTime++;
    }
}

static void NinjaFilmFrame(Ninja* self) {
    s32 follows = 1;

    switch ((u32)*sFilm) {
    case kFilmStart:
        NinjaFilmStart(self);
        follows = 0;
        break;
    case kFilmSnake:
        NinjaFilmSnake(self);
        break;
    case kFilmNear:
        NinjaFilmNear(self);
        break;
    case kFilmFall:
        follows = NinjaFilmFall(self);
        break;
    case kFilmGoal:
        NinjaFilmGoal(self);
        break;
    case kFilmFall2:
        follows = NinjaFilmFall2(self);
        break;
    case kFilmFall3:
        follows = NinjaFilmFall3(self);
        break;
    case kFilmSnakeSlow:
        NinjaFilmSnakeSlow(self);
        break;
    }
    if (follows) {
        Vec4 way;

        self->mCamera->mHeld = 1;
        AnglesToVec(&self->mCamera->mAngles, self->mCamera->mDistance, &way);
        PSVEC4Subtract(&self->mCamera->mTarget, &way, &self->mCamera->mEye);
        VecClamp(&self->mCamera->mEye, &self->mCamera->mEyeMin, &self->mCamera->mEyeMax);
        VecClamp(&self->mCamera->mTarget, &self->mCamera->mTargetMin, &self->mCamera->mTargetMax);
    }
}

static void NinjaNothing(Ninja* self) {
}

typedef struct ZoneNames {          /* the end of a ControlZones */
    u8 x00_[0x14];
    u16 mCount;                     /* 0x14 */
    u16 x16_;
    u32 mNames[1];                  /* 0x18 */
} ZoneNames;

/* 1: Snake is in the zone of this name. */
static s32 SnakeIsInZone(void) {
    ZoneNames* zones = (ZoneNames*)(gSnakeControl + 1);
    s32 i;

    for (i = 0; i < zones->mCount; i++) {
        if (zones->mNames[i] == 0x721B33) {
            return 1;
        }
    }
    return 0;
}

/* A loud noise in that zone is answered by a sound, a quarter of a second later. */
static void NinjaHear(Ninja* self) {
    if (self->x2958_ == 0) {
        if (SnakeIsInZone() && SnakeStatus(0, 0x8000000000000800ULL) && lbl_80556E14 == 6) {
            self->x2958_ = 90;
        }
    } else if (self->x2958_ == 75) {
        SoundPlayFull(&self->mControl.mPosition, 0x7D6);
    }
    self->x2958_--;
    if (self->x2958_ < 0) {
        self->x2958_ = 0;
    }
}

static void NinjaBarFrame(Ninja* self) {
    self->mBar.mLife = self->mTarget.mDamage->mLife;
    self->mBar.mStamina = self->mTarget.mDamage->x16_;
    if (self->mBar.mLife < 0) {
        self->mBar.mLife = 0;
    }
    if (self->mBar.mStamina < 0) {
        self->mBar.mStamina = 0;
    }
}

static Vec4 sSwordInHand = {-19.772f, 24.891f, 0.0f, 1.0f};

/* The sword goes where his hand is. */
static void NinjaMoveSword(Ninja* self) {
    PSMTX44Copy(&self->mBody.mObject->mParts[6].mMatrix, &self->mSword.mObject->mMatrix);
    MatrixApply(&self->mSword.mObject->mMatrix, &sSwordInHand, &self->mSword.mObject->mMatrix.mRow[3]);
}

/* If he fell out of the room he is put back into it. */
static void NinjaKeepInside(Ninja* self) {
    if (self->mControl.mPosition.y < -10000.0f) {
        self->mControl.mPosition.x = -9000.0f;
        self->mControl.mPosition.y = 3000.0f;
        self->mControl.mPosition.z = 6000.0f;
    }
}

static s32 sLeastLife = 255;

static void NinjaUpdate(Ninja* self) {
    Control* control = &self->mControl;

    lbl_805618C8 = 0;
    NinjaNothing(self);
    fn_7F023170(control);
    fn_7F0427FC(&self->mBody);
    LightsAt(&control->mPosition, &self->mLighting, &self->mBody.mObject->mLights);
    NinjaFilmFrame(self);
    NinjaFrame(self);
    NinjaKeepInside(self);
    if (self->x4ec_ == 0) {
        TargetSetMatrix(&self->mTarget, &self->mBody.mObject->mMatrix, gCurrentMap);
    }
    self->mFrames++;
    if (self->x4ec_ == 0) {
        if (self->mLife < 0) {
            self->mLife = 0;
        }
        if (self->mLife < sLeastLife) {
            sLeastLife--;
        }
        NinjaBarFrame(self);
    }
    NinjaHear(self);
    self->mHit = 0;
    NinjaMoveSword(self);
}

static Vec4 sSize = {300.0f, 870.0f, 300.0f, 0.0f};
static Vec4 sPush = {0.0f, 0.0f, -1000.0f, 0.0f};
static Vec4 sMiddle = {0.0f, -240.0f, 0.0f, 0.0f};

static void NinjaMakeTarget(Ninja* self) {
    Target* target = &self->mTarget;

    TargetInit(target, 0x4017, gCurrentMap, 2, &sSize, &sMiddle);
    TargetSetDamage(target, &self->mDamage, 1, 255, self->mMaxLife, 0, &sPush);
    TargetSetTouch(target, &self->mTouch, (s32)&self->mControl, (s32)&self->mBody);
    TargetSetFunc(target, NinjaTargetFunc, self);
    TargetAdd(target);
}

static s32 NinjaMakeBodies(Ninja* self, s32 name, s32 map) {
    Control* control = &self->mControl;
    Body* body;
    Body* sword;

    if (fn_7F022FB4(control, name, map, 0) < 0) {
        return -1;
    }
    if (ScriptFind('p') != NULL) {
        s32 place[4];

        ScriptInts(ScriptMore(), place);
        control->mPosition.x = place[0];
        control->mPosition.y = place[1];
        control->mPosition.z = place[2];
        control->mPosition.w = place[3];
    }
    if (ScriptFind('d') != NULL) {
        ScriptShorts(ScriptMore(), &control->mRotation.x);
        control->mTurn = control->mRotation;
    }
    fn_7F024060(control, 3);
    control->x9c_ = 0x20;
    control->x30_ = 4;
    body = &self->mBody;
    fn_7F04272C(body, 0xF3A0E7, 0x122);
    fn_7F042C2C(body, 1, 0x1645A8, 0x20000);
    fn_7F042C94(body, 0, 0, 0, 0, 0);
    fn_7F042C1C(body, self->mTurns);
    fn_7F042B6C(body, &control->mStep);
    fn_7F042B20(body, &self->mLighting);
    sword = &self->mSword;
    fn_7F04272C(sword, 0xDEB3A9, 0x12);
    fn_7F042B20(sword, &self->mLighting);
    ObjectAddFlags(body->mObject, 0, 0x1000);
    self->x2840_[0] = (s32)fn_7F0BB40C(body, 4, &self->mIsActive, 1);
    self->x2840_[1] = (s32)fn_7F0BB40C(body, 8, &self->mIsActive, 1);
    self->mIsActive = 0;
    return 0;
}

static s32 NinjaReadRoutes(Ninja* self) {
    Patrol* patrol;
    s32 count;
    PatrolPoint* point;
    s32 i, k;
    MapWays* ways = fn_7F039A44()->mWays;
    NinjaRoute* route = self->mRoutes;

    count = ways->mPatrolCount;
    patrol = ways->mPatrols;
    if (count > kNinjaRoutes) {
        return -1;
    }
    self->mRouteCount = count;
    for (i = 0; i < count; i++) {
        route->mCount = patrol->mCount;
        if (route->mCount <= 0 || route->mCount > kNinjaRoutePoints) {
            return -1;
        }
        point = patrol->mPoints;
        for (k = 0; k < route->mCount; k++) {
            route->mPoints[k].x = point->x;
            route->mPoints[k].y = point->y;
            route->mPoints[k].z = point->z;
            if ((i == 5 && (k == 2 || k == 7)) || i == 8 || i == 9) {
                route->mPoints[k].w = 1.0f;
            } else {
                route->mPoints[k].w = 0.0f;
            }
            point++;
        }
        route++;
        patrol++;
    }
    return 0;
}

static void NinjaEnd(Ninja* self) {
    if (self->x27d8_) {
        RefractionRemove(self->mBody.mObject);
        self->x27d8_ = 0;
    }
    fn_7F023E10(&self->mControl);
    fn_7F042AAC(&self->mBody);
    fn_7F042AAC(&self->mSword);
    fn_7F27E1C0(&self->mBar);
    SnakeStatusClear(0, 0x8000000000400000ULL);
    if (self->x4ec_ == 0) {
        TargetEnd(&self->mTarget);
    }
}

static void NinjaMakeCamera(Ninja* self) {
    lbl_805618EC = &self->mControl;
    sFilm = &self->mFilm;
    sNinja = self;
    sFilmTime = 0;
    self->mCamera = CameraNew(0x162CE6, lbl_80580AA4, 5, 0);
    CameraSet(self->mCamera, &lbl_7F493220, &lbl_7F493220, 2.0f, 1, 1);
    CameraSetDistance(self->mCamera, 4000);
    CameraSetBlend(self->mCamera, 0, 0, 0, 0);
    self->mCamera->mAngles.x = 0x280;
    self->mCamera->mAngles.y = 0x800;
    self->mCamera->mAngles.z = 0;
    self->mCamera->mEyeMin.x = -8830.0f;
    self->mCamera->mEyeMin.y = -30000.0f;
    self->mCamera->mEyeMin.z = -30000.0f;
    self->mCamera->mEyeMax.x = 4115.0f;
    self->mCamera->mEyeMax.y = 30000.0f;
    self->mCamera->mEyeMax.z = 6315.0f;
    self->mCamera->mTargetMin.x = -8830.0f;
    self->mCamera->mTargetMin.y = -30000.0f;
    self->mCamera->mTargetMin.z = -30000.0f;
    self->mCamera->mTargetMax.x = 4115.0f;
    self->mCamera->mTargetMax.y = 30000.0f;
    self->mCamera->mTargetMax.z = 5415.0f;
    self->mFilm = kFilmSnake;
}

static void NinjaMakeBar(Ninja* self) {
    LifeBar* bar = &self->mBar;

    fn_7F27E314(bar, "NINJA", 16, 180, 3, 255, 255, 0, 30, 10);
    fn_7F27E4C4(bar, 2);
    fn_7F27E598(bar, self->mMaxLife, self->mMaxLife, 0, 30);
    fn_7F27E0C8(bar);
    fn_7F27E638(bar);
}

static s32 NinjaReadTexts(Ninja* self) {
    char* at = ScriptFind('v');

    if (at != NULL && ScriptReadInts(at, self->mTexts) > kNinjaTexts) {
        fprintf(NULL, "Err Err Err Sound Buff Over !!\n");
        return -1;
    }
    return 0;
}

static s32 NinjaReadForces(Ninja* self) {
    char* at;

    switch (gState->mDifficulty) {
    case 30:
        self->mWeak[0] = 3;
        self->mWeak[1] = 6;
        self->mWeak[2] = 18;
        self->mWeak[3] = 6;
        self->mForce[0] = 10;
        self->mForce[1] = 8;
        self->mForce[2] = 10;
        self->mForce[3] = 6;
        break;
    case 40:
    case 50:
        self->mWeak[0] = 3;
        self->mWeak[1] = 6;
        self->mWeak[2] = 18;
        self->mWeak[3] = 6;
        self->mForce[0] = 12;
        self->mForce[1] = 10;
        self->mForce[2] = 12;
        self->mForce[3] = 8;
        break;
    default:
        self->mWeak[0] = 4;
        self->mWeak[1] = 8;
        self->mWeak[2] = 18;
        self->mWeak[3] = 6;
        self->mForce[0] = 5;
        self->mForce[1] = 2;
        self->mForce[2] = 4;
        self->mForce[3] = 2;
        break;
    }
    at = ScriptFind('y');
    if (at != NULL && ScriptReadBytes(at, (s8*)self->mWeak) != 2) {
        fprintf(NULL, "Err Err Err Sound Buff Over !!\n");
        return -1;
    }
    at = ScriptFind('z');
    if (at != NULL && ScriptReadBytes(at, (s8*)self->mForce) != 4) {
        fprintf(NULL, "Err Err Err Sound Buff Over !!\n");
        return -1;
    }
    return 0;
}

static s32 NinjaInit(Ninja* self, s32 name, s32 map) {
    s32 eye[5];                     /* the first one isn't set */
    Vec4 tip, hilt;

    self->mEndScript = ScriptNumber('e', -1);
    self->mPhaseScript = ScriptNumber('w', -1);
    self->mStartScript = ScriptNumber('b', -1);
    self->mMaxLife = 255;
    if (NinjaMakeBodies(self, name, map) < 0) {
        return -1;
    }
    if (NinjaReadRoutes(self) < 0) {
        return -1;
    }
    if (NinjaReadTexts(self) < 0) {
        return -1;
    }
    if (NinjaReadForces(self) < 0) {
        return -1;
    }
    if (self->x4ec_ == 0) {
        NinjaMakeTarget(self);
        NinjaMakeCamera(self);
        NinjaMakeBar(self);
    }
    AimTargetSet(&self->mAimTarget, &self->mBody.mObject->mParts[12].mMatrix, &self->mBody, &self->mControl.mMap, &self->mControl, 2);
    AimTargetSetTarget(&self->mAimTarget, &self->mTarget);
    AimTargetAdd(&self->mAimTarget);
    tip.x = 0.0f;
    tip.y = -65.0f;
    tip.z = -883.0f;
    tip.w = 1.0f;
    hilt.x = 0.0f;
    hilt.y = -65.0f;
    hilt.z = -45.0f;
    hilt.w = 1.0f;
    NewNinjaTrail(&self->mBody.mObject->mParts[6].mMatrix, &tip, &hilt, &self->mSwordShown);
    self->mEye = NewLightTrail(&self->mBody.mObject->mParts[12].mMatrix, 0x80, 0x80103264);
    eye[1] = 4000;
    eye[2] = -1000;
    eye[3] = 3000;
    eye[4] = 4200;
    ActorSend(self->mEye, 0, (s32)eye);
    NinjaAddTask(self, 1);
    self->mControl.mPosition = self->mRoutes[0].mPoints[0];
    self->mControl.mPosition.x = -7525.0f;
    self->mControl.mPosition.z = -2063.0f;
    self->mRoute = 0;
    self->mPoint = 0;
    self->mActTime = 0;
    self->mAct2Time = 0;
    self->mAct = NULL;
    self->mAct2 = NULL;
    self->x27d8_ = 0;
    self->mFlags = 0;
    if (self->x4ec_ == 0) {
        self->mPhase = 0;
    } else {
        self->mPhase = 5;
    }
    self->mState = 0;
    self->mStep = 0;
    self->mStepTime = 0;
    self->mFrames = 0;
    self->mCount = 0;
    self->mLife = 255;
    self->x27d4_ = 1;
    self->mHits = 0;
    self->x51c_ = 0;
    self->mSafeTime = 0;
    self->x28b0_ = gNoAngles;
    self->mSwordShown = 1;
    self->x2958_ = 0;
    self->x2830_ = 0;
    self->mAlarm = 0;
    self->mHasHit = 0;
    fn_7F07AA5C(0, 0x8000000000400000ULL);
    self->mAmmo = AmmoCount(21);
    self->mPhase = 3;
    self->mState = 0;
    self->mStep = 0x18;
    NinjaSetFilm(kFilmSnake);
    self->mVoice = 0;
    self->mStream = -1;
    self->mEyeTime = 0;
    self->mEyeLight = 255;
    self->mEyeFrames = 120;
    self->mEyeOn = 0;
    self->x2a00_ = 0;
    self->mTaunts = 0;
    self->mFalls = 0;
    self->mTeases = 0;
    self->x2a10_ = 0;
    self->mHurtKind = 0;
    self->mSnakeWeapon = gState->mWeapon;
    self->mSnakeItem = gState->mItem;
    return 0;
}

/* The script's command. */
void* NewNinja(s32 name, s32 map) {
    Ninja* self = ActorNew(6, 0x2000, sizeof(Ninja), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)NinjaUpdate, (ActorFunc)NinjaEnd);
        self->x4ec_ = 0;
        if (NinjaInit(self, name, map) < 0) {
            ActorEnd(self);
            return NULL;
        }
        lbl_805618CC = 0;
        lbl_805618D0[0] = 1;
        lbl_805618D0[1] = 0;
        lbl_805618D0[2] = 0;
    }
    return self;
}
