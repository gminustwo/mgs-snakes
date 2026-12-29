#include "Engine/Ease.h"
#include "Engine/Light.h"
#include "Engine/System.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Effects.h"
#include "Game/GameTask.h"
#include "Game/HitEffects.h"
#include "Game/Jeep.h"
#include "Game/PadVibration.h"
#include "Game/SoundPlace.h"
#include "Runtime/String.h"

/* Liquid's jeep, which comes after Snake's (Game/Jeep.c). Three functions of its own take turns: how fast, where to, and what next. */

enum { kLampRight = 0x1FEF60, kLampLeft = 0x9A107C };       /* the names of their targets; the sides are guesses */

enum {                              /* LiquidJeep.mFlags */
    kLiquidJeepHurt = 1,            /* Liquid was hit */
    kLiquidJeepRams = 4,            /* it pushes Snake's jeep and means to */
    kLiquidJeepBumped = 8           /* it ran into it */
};

struct LiquidJeep;
typedef void (*LiquidJeepFunc)(struct LiquidJeep* self);

typedef struct LiquidJeep {
    Actor mActor;                   /* 0x000 */
    void* mLiquid;                  /* 0x030  Game/JeepLiquid.c */
    u8 x34_[0xC];
    Control mControl;               /* 0x040  its place is seen from gJeepChase.mPlace */
    u8 x120_[0xB0];
    Target mTarget;                 /* 0x1D0 */
    Target mLampTargets[2];         /* 0x290 */
    TargetDamage mDamage;           /* 0x410 */
    TargetDamage mLampDamage[2];    /* 0x430 */
    TargetPush mPush;               /* 0x470 */
    u8 x484_[0xC];
    Body mBody;                     /* 0x490 */
    Body mWheels;                   /* 0x4BC */
    Body mShadow;                   /* 0x4E8  a guess, by its place on the ground */
    Lighting mLights[kJeepParts];   /* 0x514 */
    Body mBeams[2];                 /* 0x794  the light of its lamps: 1 is the one with number 0 */
    Body mBrakeLights;              /* 0x7EC */
    Vec4 mPlace;                    /* 0x818  on the road */
    Vec4 mPlaceBefore;              /* 0x828 */
    Angles mStep;                   /* 0x838 */
    Angles mSlide;                  /* 0x840 */
    Angles mStepBefore;             /* 0x848 */
    Angles mRotation;               /* 0x850 */
    Angles mRotationBefore;         /* 0x858 */
    Vec4 mBodyTurns[4];             /* 0x860 */
    Vec4 mWheelTurns[17];           /* 0x8A0 */
    Angles mWheelAngles[15];        /* 0x9B0 */
    s32 mLane;                      /* 0xA28 */
    s32 mLaneTo;                    /* 0xA2C */
    s32 mSpeed;                     /* 0xA30 */
    s32 mWheelSpeed;                /* 0xA34 */
    s32 mSpeedTo;                   /* 0xA38 */
    s32 mFlags;                     /* 0xA3C */
    s32 mShakeTime;                 /* 0xA40  after Liquid was hit */
    s32 mBangTime;                  /* 0xA44  until the next bang may be heard */
    s32 mIsEnding;                  /* 0xA48 */
    s32 mLiquidFlags;               /* 0xA4C  set by Liquid: 1: he was hit */
    s32 mTime;                      /* 0xA50 */
    s32 mState;                     /* 0xA54  of mUpdate */
    LiquidJeepFunc mUpdate;         /* 0xA58 */
    s32 mSpeedTime;                 /* 0xA5C  of mSetSpeed */
    s32 mSpeedState;                /* 0xA60 */
    LiquidJeepFunc mSetSpeed;       /* 0xA64 */
    s32 mSteerTime;                 /* 0xA68  of mSteer and mThink */
    s32 mSteerState;                /* 0xA6C */
    LiquidJeepFunc mSteer;          /* 0xA70 */
    s32 xa74_;                      /* 0xA74 */
    s32 mSwerveTime;                /* 0xA78 */
    s32 xa7c_;
    LiquidJeepFunc mThink;          /* 0xA80 */
    Vec4 mPushed;                   /* 0xA84 */
    s32 mIsPushed;                  /* 0xA94 */
    s32 mRamHard;                   /* 0xA98  frames */
    s32 mSpeedNow;                  /* 0xA9C  a copy of mSpeed */
    s8 mLampTime[4];                /* 0xAA0  how long a broken one still flickers */
    void* mWalls[kJeepWalls];       /* 0xAA4 */
    void* mFloors[kJeepFloors];     /* 0xAC8 */
    u8 xad8_[8];
} LiquidJeep;
CHECK_SIZEOF(LiquidJeep, 0xAE0);
CHECK_OFFSETOF(LiquidJeep, mBody, 0x490);
CHECK_OFFSETOF(LiquidJeep, mBeams, 0x794);
CHECK_OFFSETOF(LiquidJeep, mPlace, 0x818);
CHECK_OFFSETOF(LiquidJeep, mLane, 0xA28);
CHECK_OFFSETOF(LiquidJeep, mThink, 0xA80);
CHECK_OFFSETOF(LiquidJeep, mWalls, 0xAA4);

static s32 sNear = 2000;
u8 gVibrateBoards[] = {3, 18, 0, 4, 3, 18, 0, 4, 3, 12, 0, 8, 3, 8, 0, 12, 3, 6, 0, 0};
static Vec4 sLamps[2] = {{-215.0f, 285.0f, 960.0f, 0.0f}, {215.0f, 285.0f, 960.0f, 0.0f}};
static Vec4 sGunPlace = {5.0f, 1362.0f, -1100.0f, 0.0f};
static Vec4 sPushed = {0.0f, 0.0f, 0.0f, 0.0f};
static s32 sPushMoves = 1;
static Vec4 sSize = {365.0f, 50.0f, 1000.0f, 0.0f};
static Vec4 sOffset = {0.0f, -50.0f, 0.0f, 0.0f};
static Vec4 sLampSize = {55.0f, 50.0f, 25.0f, 0.0f};
static s32 sPiecesAhead = 2;
static s32 sRamApart = 60;
static s32 sRamApartStep = 25;
static s32 sRamApartLane = 715;
static s32 sRamSwing = 30;
static s32 sRamTold = 19;
static s32 sRamSwingStep = 50;
static s32 sRamSwingLane = -550;
static s32 sRamTime = 60;
static s32 sRamStep = 50;
static s32 sRamAgain = 8;
static s32 sRamLane = -610;
static Vec4 sRamBoards = {425.0f, 450.0f, -900.0f, 0.0f};
static s32 sRamHardLane = -620;
static s32 sRamHardTime = 3;
static s32 sBoardsEach = 1;
static s32 sSplintersEach = 8;
static s32 sScrapeEach = 16;
static Vec4 sBoards1 = {-500.0f, 475.0f, 560.0f, 0.0f};
static Vec4 sBoards2 = {-475.0f, 550.0f, -1280.0f, 0.0f};
static s32 sSqueals[] = {0x79F, 0x7A3, 0x7A4, 0x7A5};
static s32 sSwerveEach = 40;

static s32 sPushWait;               /* 805592B0 */
static LiquidJeep* sJeep;           /* 805592B4 */

static void LiquidJeepPushes(LiquidJeep* self);
static void LampFlicker(LiquidJeep* self, s32 which, s32 lit);
static void LiquidJeepDrive(LiquidJeep* self);
static void LiquidJeepKeepRight(LiquidJeep* self);
static void LiquidJeepKeepLeft(LiquidJeep* self);
static void LiquidJeepCrash(LiquidJeep* self);
static void LiquidJeepWait(LiquidJeep* self);
static void LiquidJeepSetSpeed(LiquidJeep* self, LiquidJeepFunc func);
static void SpeedNear(LiquidJeep* self);
static void SpeedKeepRight(LiquidJeep* self);
static void SpeedBeside(LiquidJeep* self);
static void SpeedAhead(LiquidJeep* self);
static void SpeedFar(LiquidJeep* self);
static void SpeedFarther(LiquidJeep* self);
static void LiquidJeepSetSteer(LiquidJeep* self, LiquidJeepFunc func);
static void SteerAbout(LiquidJeep* self);
static void SteerKeepLeft(LiquidJeep* self);
static void SteerKeepRight(LiquidJeep* self);
static void SteerRams(LiquidJeep* self);
static void SteerToLeft(LiquidJeep* self);
static void SteerToRight(LiquidJeep* self);
static void LiquidJeepSetThink(LiquidJeep* self, LiquidJeepFunc func);
static void ThinkSwerve(LiquidJeep* self);
static void ThinkRam(LiquidJeep* self);

#define LIGHTS_AT(self, body, light) \
    LightsAt((Vec4*)&(body).mObject->mMatrix.mRow[3], &(self)->mLights[light], &(body).mObject->mLights)

static void LiquidJeepUpdate(LiquidJeep* self) {
    Control* control = &self->mControl;
    Vec4 half = {0.5f, 0.5f, 0.5f, 1.0f};
    Angles step;
    Angles angles;
    s32 i;

    self->mPlaceBefore = self->mPlace;
    self->mPlace.x += self->mStep.x;
    self->mPlace.z += self->mStep.z;
    control->mPosition.x = (s16)(self->mPlace.x - gJeepChase.mPlace.x);
    control->mPosition.z = (s16)(self->mPlace.z - gJeepChase.mPlace.z);
    if (self->mLiquidFlags != 0) {
        if (self->mIsEnding == 0) {
            self->mSpeedTo -= self->mSpeedTo / 4;
        }
        self->mFlags |= kLiquidJeepHurt;
        if (self->mShakeTime == 0) {
            self->mShakeTime = 20;
        }
    } else {
        self->mFlags &= ~kLiquidJeepHurt;
    }
    self->mLiquidFlags = 0;
    if (self->mShakeTime != 0) {
        self->mShakeTime--;
    }
    self->mUpdate(self);
    if (fn_7F0939F8(control->mPosition.z, -8000) == 31) {
        ActorEnd(self);
        return;
    }
    LiquidJeepPushes(self);
    JeepHitsRoad(control, &self->mPlace, &self->mSpeed, &step);
    JeepOnRoad(control, &self->mRotation, &self->mStep, &self->mStepBefore);
    JeepRollWheels(self->mWheelAngles, self->mWheelSpeed, &self->mRotation, &self->mRotationBefore);
    JeepWheelTurns(self->mWheelTurns, self->mWheelAngles);
    control->mTurn = self->mRotation;
    control->mTurn.x = 0;
    control->mPosition.y = 0.0f;
    fn_7F023170(control);
    fn_7F0427FC(&self->mBody);
    TargetSetMatrix(&self->mTarget, &self->mBody.mObject->mMatrix, gCurrentMap);
    for (i = 0; i < 2; i++) {
        TargetSetMatrix(&self->mLampTargets[i], &self->mBody.mObject->mMatrix, gCurrentMap);
    }
    TargetAdd(&self->mTarget);
    fn_7F091928(self->mRotation.x, &self->mBody.mObject->mMatrix);
    fn_7F09199C(&self->mBody.mObject->mMatrix, &half);
    JeepMoveWalls(self->mWalls, self->mFloors, &self->mBody.mObject->mMatrix);
    angles.x = control->mRotation.x;
    angles.y = control->mRotation.y;
    angles.z = 0;
    TransformMake(&control->mPosition, &angles);
    fn_7F0427FC(&self->mWheels);
    fn_7F091928(self->mRotation.x, &self->mWheels.mObject->mMatrix);
    fn_7F09199C(&self->mWheels.mObject->mMatrix, &half);
    fn_7F0427FC(&self->mBeams[0]);
    fn_7F0427FC(&self->mBeams[1]);
    JeepBrakeLights(&self->mBody, &self->mBrakeLights, &self->mStep, &self->mStepBefore);
    LampFlicker(self, 0, 0xC1830606);
    LampFlicker(self, 1, 0xC1830606);
    fn_7F0427FC(&self->mBrakeLights);
    TransformSet(&self->mBody.mObject->mMatrix);
    TransformMove(&sGunPlace);
    fn_7F0427FC(&self->mShadow);
    self->mSpeedNow = self->mSpeed;
    LightsAt(&self->mControl.mPosition, &self->mLights[0], &self->mBody.mObject->mLights);
    LIGHTS_AT(self, self->mWheels, 1);
    LIGHTS_AT(self, self->mBeams[0], 2);
    LIGHTS_AT(self, self->mBeams[1], 3);
    LIGHTS_AT(self, self->mBrakeLights, 4);
}

static void LiquidJeepEnd(LiquidJeep* self) {
    JeepFreeWalls(self->mWalls, self->mFloors);
    fn_7F023E10(&self->mControl);
    fn_7F042AAC(&self->mBody);
    fn_7F042AAC(&self->mWheels);
    fn_7F042AAC(&self->mBeams[0]);
    fn_7F042AAC(&self->mBeams[1]);
    fn_7F042AAC(&self->mBrakeLights);
    fn_7F042AAC(&self->mShadow);
    TargetEnd(&self->mTarget);
    ActorEnd(self->mLiquid);
    sJeep = NULL;
}

/* It touched Snake's jeep. */
static void LiquidJeepPushes(LiquidJeep* self) {
    sPushWait = sPushWait > 0 ? sPushWait - 1 : 0;
    self->mFlags &= ~(kLiquidJeepRams | kLiquidJeepBumped);
    if (self->mIsPushed && sPushWait == 0) {
        sPushMoves = self->mSteer == SteerRams ? 0 : sPushMoves;
        if (sPushMoves != 0) {
            sPushed = self->mPushed;
            self->mIsPushed = 0;
            self->mControl.mPosition.x -= sPushed.x;
            self->mPlace.x -= sPushed.x;
            self->mPlace.y -= sPushed.y;
            self->mControl.mPosition.z -= sPushed.z;
        }
        self->mPushed = lbl_7F493220;
        if (self->mSteer != SteerRams) {
            self->mFlags |= kLiquidJeepBumped;
            if (self->mBangTime == 0) {
                self->mBangTime = 15;
                SoundPlayVolume(&self->mControl.mPosition, 0x796, 63);
            }
        } else {
            self->mFlags |= kLiquidJeepRams;
            if (self->mIsEnding == 0) {
                self->mRotation.y = EaseBy2(self->mRotation.y, 0x800);
            }
            if (self->mBangTime == 0 && sPushed.x > 40.0f) {
                self->mBangTime = 15;
                SoundPlayVolume(&self->mControl.mPosition, 0x796, 63);
            }
        }
    }
    if (self->mBangTime != 0) {
        self->mBangTime--;
    }
}

static void LiquidJeepHit(Target* attack, Target* target, void* data) {
    LiquidJeep* self = data;

    if (!(target->mHit & 4)) {
        return;
    }
    self->mIsPushed = 1;
    self->mPushed = attack->mPush->mStep;
    attack->mPush->mStep = lbl_7F493220;
}

static void LampSplinters(LiquidJeep* self, s32 which, s32 count) {
    Vec4 at = which ? sLamps[0] : sLamps[1];
    Matrix matrix;
    s32 i;

    at.x *= 2.0;
    at.y *= 2.0;
    at.z *= 2.0;
    TransformSet(&self->mBody.mObject->mMatrix);
    TransformMove(&at);
    TransformGet2(&matrix);
    lbl_805803C0 = 1;
    for (i = 0; i < count; i++) {
        fn_7F09B1B4(&matrix.mRow[3], 0x800, -1);
    }
    lbl_805803C0 = 0;
}

#define BEAM(self, which) ((which) ? (self)->mBeams[0].mObject : (self)->mBeams[1].mObject)

static void LampFlicker(LiquidJeep* self, s32 which, s32 lit) {
    s32 light = which ? 0x260EA5 : 0x23D799;
    s32 isLit;

    if (self->mLampTime[which] == 0) {
        return;
    }
    isLit = 1 << self->mLampTime[which];
    self->mLampTime[which]--;
    isLit &= lit;
    if (self->mLampTime[which] == 0) {
        BEAM(self, which)->mFlags |= 0x3000;
        fn_7F349FCC(light);
    } else if (isLit) {
        fn_7F34A090(light, 1);
        BEAM(self, which)->mFlags &= ~0x3000;
    } else {
        fn_7F34A090(light, 0);
        BEAM(self, which)->mFlags |= 0x3000;
    }
    if (!(Random() & 3)) {
        LampSplinters(self, which, 2);
    }
}

static void LampBreak(LiquidJeep* self, s32 which) {
    SoundPlayAt(0x206, &self->mControl.mPosition, 1);
    SoundPlayAt(0x209, &self->mControl.mPosition, 1);
    if (which) {
        self->mBeams[0].mObject->mFlags |= 0x3000;
    } else {
        self->mBeams[1].mObject->mFlags |= 0x3000;
    }
    self->mLampTime[which] = 31;
    LampSplinters(self, which, 7);
}

static void LampHit(Target* attack, Target* target, void* data) {
    LiquidJeep* self = data;

    if (target->mHit & 1) {
        TargetForget(target);
        if (attack->mKind & 0x800000004801CLL) {
            if (target->mDamage->mLife != 0) {
                target->mDamage->mLife = 0;
                LampBreak(self, target->mName == kLampRight);
            }
        }
    }
}

static void LiquidJeepMakeTargets(LiquidJeep* self) {
    Target* target;
    s32 i;

    TargetInit(&self->mTarget, 0x1004004, gCurrentMap, 1, &sSize, &sOffset);
    TargetSetDamage(&self->mTarget, &self->mDamage, 1, 100, 100, 0, &lbl_7F493220);
    TargetSetFunc(&self->mTarget, LiquidJeepHit, self);
    TargetSetName(&self->mTarget, 0xBB65DB);
    TargetSetPush(&self->mTarget, &self->mPush, 0.0f);
    TargetSetKind(&self->mTarget, 0x2000000000000LL);
    for (i = 0; i < 2; i++) {
        Matrix matrix;

        target = &self->mLampTargets[i];
        TargetInit(target, 0x2004011, gCurrentMap, 2, &sLampSize, &sLamps[i]);
        TargetSetDamage(target, &self->mLampDamage[i], 1, 10, 10, 0, &lbl_7F493220);
        TargetSetName(target, i == 0 ? kLampRight : kLampLeft);
        TargetSetFunc(target, LampHit, self);
        TransformMake(&self->mControl.mPosition, &self->mControl.mRotation);
        TransformGet2(&matrix);
        TargetSetMatrix(target, &matrix, gCurrentMap);
        TargetAdd(target);
    }
}

static s32 LiquidJeepInit(LiquidJeep* self, s32 name, s32 map) {
    s16 road[4];
    Body* body;
    Control* control = &self->mControl;
    Body* wheels;
    Body* beam0;
    Body* beam1;
    Body* brake;

    if (fn_7F022FB4(control, name, map, 0) < 0) {
        return -1;
    }
    fn_7F023F7C(control, 234, -2, -1);
    control->mPosition = lbl_7F493220;
    control->mTurn = gNoAngles;
    control->mRotation = control->mTurn;
    control->mStep = lbl_7F493220;
    control->mRotation.y = 0x800;
    control->mTurn.y = 0x800;
    body = &self->mBody;
    wheels = &self->mWheels;
    fn_7F04272C(body, 0x844D1C, 2);
    fn_7F042C1C(body, self->mBodyTurns);
    fn_7F042B20(body, &self->mLights[0]);
    fn_7F04272C(wheels, 0x844D2E, 2);
    fn_7F042C1C(wheels, self->mWheelTurns);
    fn_7F042B20(wheels, &self->mLights[1]);
    fn_7F04272C(&self->mShadow, 0x34951F, 0x12);
    beam0 = &self->mBeams[0];
    fn_7F04272C(beam0, 0x97E792, 0x12);
    beam0->mObject->mParent = &self->mBody.mObject->mMatrix;
    fn_7F042C1C(beam0, self->mBodyTurns);
    fn_7F042B20(beam0, &self->mLights[2]);
    fn_7F0B1144(beam0->mObject, 1, 1, 1, 1.0f);
    beam1 = &self->mBeams[1];
    fn_7F04272C(beam1, 0x348F7D, 0x12);
    beam1->mObject->mParent = &self->mBody.mObject->mMatrix;
    fn_7F042C1C(beam1, self->mBodyTurns);
    fn_7F042B20(beam1, &self->mLights[3]);
    fn_7F0B1144(beam1->mObject, 1, 0, 1, 1.0f);
    brake = &self->mBrakeLights;
    fn_7F04272C(brake, 0x89A3FC, 0x12);
    brake->mObject->mParent = &self->mBody.mObject->mMatrix;
    fn_7F042C1C(brake, self->mBodyTurns);
    fn_7F042B20(brake, &self->mLights[4]);
    LiquidJeepMakeTargets(self);
    self->mRotation = control->mRotation;
    self->mPlace = gJeepChase.mPlace;
    self->mPlace.z += sPiecesAhead * 4000;
    self->mPlaceBefore = self->mPlace;
    self->mPlaceBefore.z += 200.0f;
    self->mSlide = gNoAngles;
    self->mStep = self->mSlide;
    self->mStepBefore = self->mStep;
    self->mStep.z = -200;
    self->mStepBefore.z = -0x800;
    self->mLane = 0;
    self->mLaneTo = 0;
    self->mFlags = 0;
    self->mShakeTime = 0;
    self->mSpeedTo = 212;
    self->mSpeed = 212;
    control->mPosition.z = (s16)(self->mPlace.z - gJeepChase.mPlace.z);
    fn_7F093820(control->mPosition.z, road);
    control->mPosition.x = road[0];
    self->mPlace.x = road[0] + gJeepChase.mPlace.x;
    control->mPosition.y = road[1];
    self->mUpdate = LiquidJeepWait;
    self->mTime = 0;
    self->mState = 0;
    self->mSetSpeed = SpeedFarther;
    self->mSpeedTime = 0;
    self->mSpeedState = 0;
    self->mSteer = SteerAbout;
    self->mSteerTime = 0;
    self->mSteerState = 0;
    self->xa74_ = 0;
    self->mSwerveTime = 0;
    self->xa7c_ = 0;
    LiquidJeepSetThink(self, ThinkSwerve);
    LiquidJeepSetSpeed(self, SpeedNear);
    self->mUpdate = LiquidJeepDrive;
    self->mLiquid = NewJeepLiquid(control, &self->mBody.mObject->mMatrix, &self->mLiquidFlags);
    gJeepChase.mHasLiquid = 1;
    gJeepChase.mLiquidJeep = control;
    gJeepChase.mLiquidJeepRotation = &control->mRotation;
    gJeepChase.mLiquid = 0x10000;
    gJeepChase.mLiquidJeepBody = body;
    JeepMakeWalls(self->mWalls, self->mFloors, map, &self->mBody.mObject->mMatrix);
    return 0;
}

void* NewLiquidJeep(s32 name, s32 map) {
    LiquidJeep* self = ActorNew(6, 0x2000, sizeof(LiquidJeep), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)LiquidJeepUpdate, (ActorFunc)LiquidJeepEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (LiquidJeepInit(self, name, map) < 0) {
            ActorEnd(self);
            return NULL;
        }
        sJeep = self;
    }
    return self;
}

/* Goes on by mSpeed and turns to where its lane will be. */
static void LiquidJeepFollowRoad(LiquidJeep* self) {
    Control* control = &self->mControl;
    Vec4 step = {0.0f, 0.0f, 0.0f, 0.0f};
    Vec4 way;
    s16 road[4];
    s16 place[4];

    step.z = self->mSpeed;
    TransformMake(&lbl_7F493220, &self->mRotation);
    TransformDirections(&step, &step, 1);
    self->mStep.x = step.x;
    self->mStep.z = step.z;
    fn_7F093820(control->mPosition.z - 800.0f, road);
    PlaceToShorts((f32*)&control->mPosition, place);
    ShortsSubtract(road, place, road);
    road[0] += self->mLane;
    road[0] += AngleSin(self->mTime << 5) * 50 >> 12;
    road[0] += self->mShakeTime * 4 / 2 * AngleSin(self->mTime << 7) >> 12;
    ShortsToFloats(road, (f32*)&way);
    self->mRotation.y = VecYaw(&way);
    self->mTime++;
    self->mWheelSpeed = self->mSpeed;
}

static void LiquidJeepDrive(LiquidJeep* self) {
    self->mSetSpeed(self);
    self->mSteer(self);
    self->mThink(self);
    LiquidJeepFollowRoad(self);
    if (gJeepChase.mEvent != 0) {
        if (gJeepChase.mEvent == 7) {
            self->mUpdate = LiquidJeepKeepRight;
        } else if (gJeepChase.mEvent == 8) {
            self->mUpdate = LiquidJeepKeepLeft;
        } else if (gJeepChase.mEvent == 9) {
            self->mUpdate = LiquidJeepCrash;
        }
    }
    if (self->mUpdate != LiquidJeepDrive) {
        self->xa74_ = 0;
        LiquidJeepSetSpeed(self, SpeedNear);
        LiquidJeepSetSteer(self, SteerAbout);
        LiquidJeepSetThink(self, ThinkSwerve);
        self->mState = 0;
    }
}

s32 fn_7F09A598(void) {
    LiquidJeepFunc func = sJeep->mUpdate;
    s32 what = -1;

    if (func == LiquidJeepDrive) {
        what = 0;
    } else if (func == LiquidJeepKeepRight) {
        what = 1;
    } else if (func == LiquidJeepKeepLeft) {
        what = 2;
    } else if (func == LiquidJeepCrash) {
        what = 3;
    }
    return what;
}

static void LiquidJeepKeepRight(LiquidJeep* self) {
    switch (self->mState) {
    case 0:
        SpeedFar(self);
        LiquidJeepFollowRoad(self);
        self->mLane = EaseStep(self->mLane, 750, 25);
        if (fn_7F0939F8(self->mControl.mPosition.z, 2000) == 11) {
            self->mState = 1;
        }
        break;
    case 1:
        SpeedKeepRight(self);
        LiquidJeepFollowRoad(self);
        SteerKeepRight(self);
        if (fn_7F0939F8(self->mControl.mPosition.z, 3000) == 13) {
            self->mState = 2;
        }
        break;
    case 2:
        SpeedNear(self);
        LiquidJeepFollowRoad(self);
        self->mLane = EaseStep(self->mLane, 650, 25);
        if (self->mLane == 650) {
            self->mUpdate = LiquidJeepDrive;
            self->mLaneTo = 650;
            self->mState = 0;
        }
        break;
    }
}

static void LiquidJeepKeepLeft(LiquidJeep* self) {
    switch (self->mState) {
    case 0:
        SpeedFar(self);
        LiquidJeepFollowRoad(self);
        self->mLane = EaseStep(self->mLane, 750, 25);
        if (fn_7F0939F8(self->mControl.mPosition.z, 2000) == 12) {
            self->mState = 1;
        }
        break;
    case 1:
        SpeedBeside(self);
        LiquidJeepFollowRoad(self);
        SteerKeepLeft(self);
        if (fn_7F0939F8(self->mControl.mPosition.z, 3000) == 14) {
            self->mState = 2;
        }
        break;
    case 2:
        SpeedBeside(self);
        LiquidJeepFollowRoad(self);
        self->mLane = EaseStep(self->mLane, 750, 50);
        if (self->mLane == 750) {
            self->mUpdate = LiquidJeepDrive;
            LiquidJeepSetThink(self, ThinkRam);
            self->mState = 0;
        }
        break;
    }
}

static void LiquidJeepCrash(LiquidJeep* self) {
    switch (self->mState) {
    case 0:
        self->mTime = 0;
        self->mState = 1;
        self->mIsEnding = 1;
        gJeepChase.mLiquid |= 0x20000;
    case 1:
        SpeedNear(self);
        LiquidJeepFollowRoad(self);
        self->mLane = EaseStep(self->mLane, 500, 15);
        break;
    }
    self->mTime++;
}

static void LiquidJeepWait(LiquidJeep* self) {
    self->mSetSpeed(self);
    self->mLane = 0;
    self->mThink(self);
    LiquidJeepFollowRoad(self);
}

static void LiquidJeepSetSpeed(LiquidJeep* self, LiquidJeepFunc func) {
    if (self->mSetSpeed != func) {
        self->mSetSpeed = func;
        self->mSpeedState = 0;
        self->mSpeedTime = 0;
    }
}

/* The speed that brings it to a distance behind Snake's jeep: faster than that, the farther it is off. */
static s32 SpeedToKeep(s32 speed, s32 wanted, s32 distance) {
    s32 off = distance - wanted;
    s32 snakes = JeepSpeed();
    s32 near;

    if (off >= 0) {
        near = sNear;
        if (off > near * 2) {
            speed = EaseStep(speed, snakes + 100, 7);
        } else if (off > near / 2) {
            speed = EaseStep(speed, snakes + 50, 4);
        } else if (off > near / 16) {
            speed = EaseStep(speed, snakes + 15, 1);
        }
    } else {
        near = -sNear;
        if (off < near * 2) {
            speed = EaseStep(speed, snakes - 100, 7);
        } else if (off < near / 2) {
            speed = EaseStep(speed, snakes - 50, 4);
        } else if (off < near / 16) {
            speed = EaseStep(speed, snakes - 15, 1);
        }
    }
    return speed;
}

/* how far it is behind Snake's jeep */
#define DISTANCE(self) ((self)->mPlace.z - (gJeepChase.mPlace.z - gJeepChase.mStep.z))

static void SpeedNear(LiquidJeep* self) {
    s32 distance = DISTANCE(self);

    JeepSpeed();
    self->mSpeedTo = SpeedToKeep(self->mSpeedTo, sNear * 5 / 4, distance);
    self->mSpeed = EaseStep(self->mSpeed, self->mSpeedTo, 2);
}

static void SpeedKeepRight(LiquidJeep* self) {
    s32 distance = DISTANCE(self);
    s32 snakes = JeepSpeed();

    if (self->mSpeedTime == 0) {
        if (self->mFlags & kLiquidJeepBumped) {
            self->mSpeed -= 50;
            self->mSpeed -= self->mSpeed / 8;
            self->mSpeedTo = self->mSpeed;
            self->mSpeedTime = 120;
            gJeepChase.mLiquid |= 2;
        } else if (distance > sNear) {
            if (gPlayStopWait != 0) {
                self->mSpeedTo = EaseStep(self->mSpeedTo, snakes - 1, 3);
            } else {
                self->mSpeedTo = EaseStep(self->mSpeedTo, snakes + 50, 3);
            }
            gJeepChase.mLiquid |= 0x1000;
        }
    } else {
        self->mSpeedTo = SpeedToKeep(self->mSpeedTo, sNear * 2, distance);
        self->mSpeedTime--;
    }
    self->mSpeed = EaseStep(self->mSpeed, self->mSpeedTo, 2);
}

static void SpeedBeside(LiquidJeep* self) {
    s32 distance = DISTANCE(self);

    JeepSpeed();
    self->mSpeedTo = SpeedToKeep(self->mSpeedTo, 0, distance);
    self->mSpeed = EaseStep(self->mSpeed, self->mSpeedTo, 2);
}

static void SpeedAhead(LiquidJeep* self) {
    s32 distance = DISTANCE(self);

    JeepSpeed();
    self->mSpeedTo = SpeedToKeep(self->mSpeedTo, -sNear / 4, distance);
    self->mSpeed = EaseStep(self->mSpeed, self->mSpeedTo, 2);
}

static void SpeedFar(LiquidJeep* self) {
    s32 distance = DISTANCE(self);

    JeepSpeed();
    self->mSpeedTo = SpeedToKeep(self->mSpeedTo, sNear * 2, distance);
    self->mSpeed = EaseStep(self->mSpeed, self->mSpeedTo, 2);
}

static void SpeedFarther(LiquidJeep* self) {
    s32 distance = DISTANCE(self);

    JeepSpeed();
    self->mSpeedTo = SpeedToKeep(self->mSpeedTo, sNear * 3, distance);
    self->mSpeed = EaseStep(self->mSpeed, self->mSpeedTo, 2);
}

static void LiquidJeepSetSteer(LiquidJeep* self, LiquidJeepFunc func) {
    if (self->mSteer != func) {
        self->mSteer = func;
        self->mSteerState = 0;
        self->mSteerTime = 0;
    }
}

static s32 RandomAround(s32 middle, s32 range) {
    return middle + ((range * rand() >> 15) - range / 2);
}

static void SteerAbout(LiquidJeep* self) {
    if (++self->mSteerTime == 60) {
        self->mLaneTo = RandomAround(0, 1200);
        self->mSteerTime = 0;
    }
    self->mLane = EaseStep(self->mLane, self->mLaneTo, 15);
}

static void SteerKeepLeft(LiquidJeep* self) {
    self->mSteerTime++;
    switch (self->mSteerState) {
    case 0:
        self->mLaneTo = 1350;
        self->mLane = EaseStep(self->mLane, self->mLaneTo, 25);
        if (self->mSteerTime == 80) {
            self->mSteerState = 1;
            self->mSteerTime = 19;
        }
        break;
    case 1:
        if (self->mSteerTime == 40) {
            self->mLaneTo = RandomAround(1250, 250);
            self->mSteerTime = 0;
        }
        self->mLane = EaseStep(self->mLane, self->mLaneTo, 15);
        break;
    }
}

static void SteerKeepRight(LiquidJeep* self) {
    self->mSteerTime++;
    switch (self->mSteerState) {
    case 0:
        self->mLaneTo = 1500;
        if (self->mSteerTime == 80) {
            self->mSteerState = 1;
            self->mSteerTime = 19;
        }
        self->mLane = EaseStep(self->mLane, self->mLaneTo, 25);
        break;
    case 1:
        if (self->mSteerTime == 40) {
            self->mLaneTo = RandomAround(1500, 250);
            self->mSteerTime = 0;
        }
        self->mLane = EaseStep(self->mLane, self->mLaneTo, 15);
        break;
    }
}

/* Splinters that fly from a place in a direction, -1: any. */
void fn_7F09B1B4(Vec4* at, s16 yaw, s16 up) {
    Matrix matrix;
    Vec4 way;
    Angles angles;

    yaw = yaw == -1 ? Random() >> 8 & 0xFFF : yaw;
    up = up == -1 ? Random() >> 8 & 0x7F : up;
    way.x = 200.0f * fn_7F17438C(yaw);
    way.z = 200.0f * fn_7F174330(yaw);
    way.y = up;
    fn_7F174234(&way, &angles);
    TransformMake(at, &angles);
    TransformGet2(&matrix);
    fn_7F1E088C(&matrix);
}

static void SteerRams(LiquidJeep* self) {
    self->mSteerTime++;
    switch (self->mSteerState) {
    case 0:
        if (self->mSteerTime == 1) {
            self->mLaneTo = sRamApartLane;
        } else if (self->mSteerTime == sRamApart) {
            self->mSteerState = 1;
            self->mSteerTime = 0;
        }
        self->mLane = EaseStep(self->mLane, self->mLaneTo, sRamApartStep);
        break;
    case 1:
        if (self->mSteerTime == 1) {
            self->mLaneTo = sRamSwingLane / 2;
        } else if (self->mSteerTime == sRamTold) {
            gJeepChase.mSnake |= 4;
        } else if (self->mSteerTime == sRamSwing) {
            self->mSteerState = 2;
            self->mSteerTime = 0;
        }
        self->mLane = EaseStep(self->mLane, self->mLaneTo, sRamSwingStep);
        break;
    case 2:
        if (self->mSteerTime == 1) {
            fn_7F09B1B4(&sRamBoards, -1, -1);
            NewPadVibration(gVibrateBoards, kAdds | 1);
            gJeepChase.mSnake &= ~0x10;
            self->mLaneTo = sRamLane / 2;
            self->mRamHard = 0;
        } else if (self->mSteerTime == sRamTime) {
            gJeepChase.mSnake &= ~4;
            gJeepChase.mSnake &= ~0x10;
            gJeepChase.mSnake |= 8;
            self->mSteerState = 0;
            self->mSteerTime = 0;
            self->mRamHard = 0;
        }
        if (self->mSteerTime % sRamAgain == 0 && self->mSteerTime != 0) {
            self->mLaneTo = sRamHardLane / 2;
            self->mRamHard = sRamHardTime;
            gJeepChase.mSnake |= 0x10;
        } else if (self->mRamHard != 0 && --self->mRamHard == 0) {
            self->mLaneTo = sRamLane;
        } else {
            self->mLaneTo = sRamLane / 2;
        }
        if (self->mSteerTime % sBoardsEach == 0) {
            fn_7F09B1B4(&sBoards1, -1, -1);
        }
        if (self->mSteerTime % sSplintersEach == 0) {
            fn_7F09B1B4(&sBoards2, -1, -1);
            SoundPlayAt(0x7A9, &self->mControl.mPosition, 1);
        }
        if (self->mSteerTime % sScrapeEach == 0) {
            SoundPlayAt(0x796, &self->mControl.mPosition, 1);
        }
        self->mLane = EaseStep(self->mLane, self->mLaneTo, sRamStep);
        break;
    }
}

static void SteerToLeft(LiquidJeep* self) {
    self->mSteerTime++;
    switch (self->mSteerState) {
    case 0:
        if (self->mSteerTime == 1) {
            self->mLaneTo = RandomAround(-750, 150);
        } else if (self->mSteerTime == 120) {
            self->mSteerState = 1;
            self->mSteerTime = 0;
        }
        self->mLane = EaseStep(self->mLane, self->mLaneTo, 37);
        if (self->mLane == self->mLaneTo) {
            gJeepChase.mLiquid |= 0x2000;
        }
        break;
    case 1:
        if (self->mSteerTime == 1) {
            self->mLaneTo = RandomAround(-750, 250);
        } else if (self->mSteerTime == 60) {
            self->mSteerState = 1;
            self->mSteerTime = 0;
        }
        self->mLane = EaseStep(self->mLane, self->mLaneTo, 12);
        break;
    }
}

/* The game sets the time back to 0 in its first frame: the second state is never reached. */
static void SteerToRight(LiquidJeep* self) {
    self->mSteerTime++;
    switch (self->mSteerState) {
    case 0:
        if (self->mSteerTime == 1) {
            self->mLaneTo = RandomAround(750, 150);
            self->mSteerTime = 0;
        } else if (self->mSteerTime == 120) {
            self->mSteerState = 1;
            self->mSteerTime = 0;
        }
        self->mLane = EaseStep(self->mLane, self->mLaneTo, 37);
        if (self->mLane == self->mLaneTo) {
            gJeepChase.mLiquid |= 0x2000;
        }
        break;
    case 1:
        if (self->mSteerTime == 1) {
            self->mLaneTo = RandomAround(750, 250);
        } else if (self->mSteerTime == 60) {
            self->mSteerState = 1;
            self->mSteerTime = 0;
        }
        self->mLane = EaseStep(self->mLane, self->mLaneTo, 12);
        break;
    }
}

static void LiquidJeepSetThink(LiquidJeep* self, LiquidJeepFunc func) {
    if (self->mThink != func) {
        self->mThink = func;
        self->mSteerState = 0;
        self->mSteerTime = 0;
        self->mFlags &= ~2;
    }
}

/* To the other side now and then, once x64_ is set. */
static void ThinkSwerve(LiquidJeep* self) {
    s16 place[4];

    JeepPlace(place);
    if (gJeepChase.x64_ != 0 && self->mSwerveTime > sSwerveEach * 2) {
        self->mSwerveTime = 0;
        if (self->mLane > 0) {
            LiquidJeepSetSteer(self, SteerToLeft);
        } else {
            LiquidJeepSetSteer(self, SteerToRight);
        }
        gJeepChase.mLiquid |= 0x1000;
        SoundPlayVolume(&self->mControl.mPosition, sSqueals[Random() & 3], 63);
    } else {
        self->mSwerveTime++;
    }
}

static void ThinkRam(LiquidJeep* self) {
    s16 place[4];

    JeepPlace(place);
    if ((s32)(self->mControl.mPosition.z - place[2]) < 0) {
        self->xa74_ = 5;
        LiquidJeepSetSpeed(self, SpeedAhead);
        LiquidJeepSetSteer(self, SteerRams);
    } else {
        self->xa74_ = 2;
        LiquidJeepSetSpeed(self, SpeedAhead);
        LiquidJeepSetSteer(self, SteerToRight);
    }
}

Vec4* fn_7F09B9D8(void) {
    return &gJeepChase.x38_;
}
