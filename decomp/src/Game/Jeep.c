#include "Game/Jeep.h"
#include "Engine/Ease.h"
#include "Engine/Light.h"
#include "Engine/Math.h"
#include "Engine/System.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Effects.h"
#include "Game/Map.h"
#include "Game/PadVibration.h"
#include "Game/SoundPlace.h"
#include "Game/Texts.h"
#include "Game/Walls.h"
#include "Sound/Voice.h"

/* The jeep that Snake flees in, driven by Meryl or Otacon. Its speed and its lane are eased to what mUpdate wants of them. */

#define ABS(x) ((x) < 0 ? -(x) : (x))
#define PI 3.1415927f

enum { kSoundEngine = 0x7A6, kPieceBarrier = 10 };

static s32 sBangJolt = 50;
static u8 sVibrateStart[] = {7, 3, 5, 13, 4, 22, 2, 18, 1, 7, 1, 4, 0, 0, 0, 0};
static u8 sVibrateBrake[] = {1, 10, 3, 19, 6, 4, 1, 30, 0, 0, 0, 0};
static u8 sVibrateBang[] = {7, 10, 3, 7, 7, 7, 3, 5, 1, 5, 0, 0};
static Vec4 sDust = {0.0f, -450.0f, 0.0f, 0.0f};
static Vec4 sBrakeLight1 = {650.0f, 100.0f, -2000.0f, 0.0f};
static Vec4 sBrakeLight2 = {-650.0f, 100.0f, -2000.0f, 0.0f};
static s32 sPushMoves = 1;
static s32 sPushFaster = 8;
static s32 sPushSlower = 2;
static s32 sPushSlowerLast = 64;
static s32 sPushLane = -1100;
static s32 sPushOn = 1;
static Vec4 sSize = {365.0f, 50.0f, 1000.0f, 0.0f};
static Vec4 sOffset = {0.0f, -50.0f, 0.0f, 0.0f};


static s32 sPushWait;               /* 80559288 */
static s32 sPushPause;              /* 8055928C */
static s32 sSayWait;                /* 80559290 */
static s32 sLaneTime;               /* 80559294 */
static s32 sTurnDone;               /* 80559298 */
static s32 sSquealTime;             /* 8055929C */
static s32 sSpeedStep;              /* 805592A0 */
static Jeep* sJeep;                 /* 805592A4 */

static void JeepDrive(Jeep* self);
static void JeepBrake(Jeep* self);
static void JeepBreakThrough(Jeep* self);
static void JeepKeepLeft(Jeep* self);
static void JeepKeepRight(Jeep* self);
static void JeepRace(Jeep* self);
static s32 JeepIsToStart(void);
static void JeepSwing(Vec4* step, s16* yaw, s32 angle, s32 speed);
static void JeepEngineStart(Jeep* self);
static void JeepEngineStop(Jeep* self);
static void JeepEngineUpdate(Jeep* self);
static void JeepSparks(Jeep* self, s32* time);

static const s32 sBangVoices[] = {0x1FC, 0x1FD, 0x1FE, 0x1FF, 0x200, 0x201};

void JeepBangs(s32* time) {
    *time = *time > 0 ? *time - 1 : *time;
    if (*time == 0) {
        fn_800501FC((u16)sBangVoices[(u32)Random() % 6], 100, NULL, 0x7530, 0, 0, 11, 0, 0, 0);
        fn_7F1C7C74(0, 160, 25, sBangJolt);
        NewPadVibration(sVibrateBang, kAdds | 1);
        *time = (Random() & 0xFF) + 300;
    }
}

static void fn_7F0940C8(s32 r3) {
}

/* Dust below a wheel. */
static void JeepDust(Matrix* wheel, Matrix* jeep, s32 r5, s32 r6, s32 r7, f32 size) {
    Vec4 at;

    TransformSet(jeep);
    TransformDirections(&sDust, &at, 1);
    at.x += wheel->mRow[3].x;
    at.y += wheel->mRow[3].y;
    at.z += wheel->mRow[3].z;
    fn_7F1D2D04(&at, r5, r6, r7, size);
}

void JeepBrakeLights(Body* body, Body* lights, const Angles* step, const Angles* before) {
    s32 change = ABS(ABS(step->z) - ABS(before->z));

    if (step->z < 0 && change >= 2 || step->z == 0) {
        Matrix matrix;
        Vec4 at1, at2;

        matrix = body->mObject->mMatrix;
        TransformSet(&matrix);
        TransformPoints(&sBrakeLight1, &at1, 1);
        TransformPoints(&sBrakeLight2, &at2, 1);
        LightAddPoint(&at1, 750.0f, 1045.0f, 0xC80A0A00, kLightObjects);
        LightAddPoint(&at2, 750.0f, 1045.0f, 0xC80A0A00, kLightObjects);
        lights->mObject->mFlags &= ~0x3000;
    } else {
        lights->mObject->mFlags |= 0x3000;
    }
}

#define RADIANS(angle) (2.0f * (PI * (angle)) / 4096.0f)

void JeepWheelTurns(Vec4* turns, const Angles* angles) {
    turns[1].x = RADIANS(angles[1].x);
    turns[2].x = RADIANS(angles[2].x);
    turns[3].x = RADIANS(angles[3].x);
    turns[4].x = RADIANS(angles[4].x);
    turns[3].y = RADIANS(angles[3].y);
    turns[4].y = RADIANS(angles[4].y);
}

static void JeepPushes(Jeep* self);

static void JeepUpdate(Jeep* self) {
    Control* control = &self->mControl;
    Vec4 half = {0.5f, 0.5f, 0.5f, 1.0f};
    Angles angles;
    s32 z;

    MapSetCurrent(self->mMap);
    gJeepChase.mStep = gNoAngles;
    control->mPosition.x = self->mPlace.x - gJeepChase.mPlace.x;
    control->mPosition.z = self->mPlace.z - gJeepChase.mPlace.z;
    JeepPushes(self);
    gJeepChase.mStep.y = -JeepOnRoad(control, &self->mRotation, &self->mStep, &self->mStepBefore);
    JeepRollWheels(self->mWheelAngles, self->mWheelSpeed, &self->mRotation, &self->mRotationBefore);
    self->mWheelAngles[3].y = -self->mSteer;
    self->mWheelAngles[4].y = -self->mSteer;
    JeepWheelTurns(self->mWheelTurns, self->mWheelAngles);
    control->mTurn = self->mRotation;
    control->mTurn.x = 0;
    control->mPosition.y = 0.0f;
    fn_7F023170(control);
    fn_7F0427FC(&self->mBody);
    TargetSetMatrix(&self->mTarget, &self->mBody.mObject->mMatrix, gCurrentMap);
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
    fn_7F0427FC(&self->mBrakeLights);
    self->mWheelSpeed = self->mSpeed;
    self->mUpdate(self);
    JeepBrakeLights(&self->mBody, &self->mBrakeLights, &self->mStep, &self->mStepBefore);
    JeepSparks(self, &self->mSparks);
    JeepBangs(&self->mBangTime);
    self->mPlaceBefore.x = self->mPlace.x;
    self->mPlace.x += self->mStep.x;
    gJeepChase.mStep.x = gJeepChase.mStep.x - (self->mPlace.x - self->mPlaceBefore.x);
    gJeepChase.mPlace.x = self->mPlaceBefore.x;
    z = self->mPlace.z + self->mStep.z;
    if (z < self->mPlaceBefore.z) {
        if (self->mPlaceBefore.z > self->mPlace.z) {
            self->mPlaceBefore.z = self->mPlace.z;
        }
        self->mPlace.z = z;
        gJeepChase.mStep.z = gJeepChase.mStep.z - (self->mPlace.z - self->mPlaceBefore.z);
        gJeepChase.mPlace.z = self->mPlaceBefore.z;
    } else {
        self->mPlace.z = z;
    }
    if (self->mBumpTime != 0) {
        self->mBumpTime--;
        gJeepChase.mDriver |= kDriverStartles;
        gJeepChase.mSnake |= 2;
    }
    if (self->mHurtTime != 0) {
        if (--self->mHurtTime == 0) {
            gJeepChase.mDriver &= ~(kDriverHolds | kDriverTurns);
        }
    }
    LightsAt(&self->mControl.mPosition, &self->mLights[0], &self->mBody.mObject->mLights);
    LightsAt((Vec4*)&self->mWheels.mObject->mMatrix.mRow[3], &self->mLights[1], &self->mWheels.mObject->mLights);
    LightsAt((Vec4*)&self->mBeams[0].mObject->mMatrix.mRow[3], &self->mLights[2], &self->mBeams[0].mObject->mLights);
    LightsAt((Vec4*)&self->mBeams[1].mObject->mMatrix.mRow[3], &self->mLights[3], &self->mBeams[1].mObject->mLights);
    LightsAt((Vec4*)&self->mBrakeLights.mObject->mMatrix.mRow[3], &self->mLights[4], &self->mBrakeLights.mObject->mLights);
    self->mSpeedBefore = self->mSpeed;
    JeepEngineUpdate(self);
}

static void JeepEnd(Jeep* self) {
    fn_7F023E10(&self->mControl);
    fn_7F042AAC(&self->mBody);
    fn_7F042AAC(&self->mWheels);
    fn_7F042AAC(&self->mBeams[0]);
    fn_7F042AAC(&self->mBeams[1]);
    fn_7F042AAC(&self->mBrakeLights);
    TargetEnd(&self->mTarget);
    ActorEnd(self->mDriver);
    JeepFreeWalls(self->mWalls, self->mFloors);
    JeepEngineStop(self);
}

/* What Liquid's jeep did to it. */
static void JeepPushes(Jeep* self) {
    s32 result = 0;

    sPushWait = sPushWait > 0 ? sPushWait - 1 : 0;
    if (self->mIsPushed && sPushWait == 0) {
        sPushWait = sPushPause;
        self->mIsPushed = 0;
        sPushMoves = self->mUpdate == JeepRace ? 0 : sPushMoves;
        if (sPushMoves != 0) {
            Vec4 by = self->mPushed;

            self->mControl.mPosition.x += by.x;
            self->mPlace.x += by.x;
            self->mPlace.y += by.y;
            self->mControl.mPosition.z += by.z;
            gJeepChase.mStep.x = gJeepChase.mStep.x - by.x;
            gJeepChase.mStep.z = gJeepChase.mStep.z - by.z;
        }
        self->mSparks += 10;
        self->mPushed = lbl_7F493220;
        if (self->mUpdate != JeepRace) {
            self->mSpeed += self->mSpeed / sPushFaster;
            self->mSpeedTo -= self->mSpeedTo / sPushSlower;
            self->mBumpTime = 10;
        } else {
            self->mSpeedTo -= self->mSpeedTo / sPushSlowerLast;
            if (sPushMoves != 0) {
                if (sPushLane == -1) {
                    if ((self->mLaneTo -= 20) < -950) {
                        self->mLaneTo = -950;
                    }
                } else if (sPushLane != 0) {
                    self->mLaneTo = sPushLane;
                }
            }
            if (self->mHurtTime == 0) {
                gJeepChase.mDriver |= kDriverHolds | kDriverTurns;
            }
            self->mHurtTime = 10;
        }
        result |= 2;
    }
    result |= JeepHitsRoad(&self->mControl, &self->mPlace, &self->mSpeed, &gJeepChase.mStep);
    if (result == 2) {
        self->mLane = self->mLane + self->mPushed.x;
    }
}

enum { kLiquidJeep = 0x3D11EC };    /* the name of its box (a guess) */

/* Something hit its box. (The game also compares the name with a variable that holds the same one, and does nothing with it.) */
static void JeepHit(Target* attack, Target* target, void* data) {
    Jeep* self = data;

    if (!(target->mHit & 4)) {
        return;
    }
    if (self->mUpdate != JeepRace && attack->mName == kLiquidJeep) {
        return;
    }
    self->mIsPushed = sPushOn;
    if (!self->mIsPushed) {
        return;
    }
    self->mPushed = target->mPush->mStep;
    target->mPush->mStep = lbl_7F493220;
}

static void JeepMakeTarget(Jeep* self) {
    Target* target = &self->mTarget;

    TargetInit(target, 0x2004004, gCurrentMap, 1, &sSize, &sOffset);
    TargetSetFunc(target, JeepHit, self);
    TargetSetDamage(target, &self->mDamage, 1, 100, 100, 0, &lbl_7F493220);
    TargetSetPush(target, &self->mPush, 0.0f);
    TargetSetName(target, 0xF7C4AE);
    TargetSetKind(target, 0x2000000000000LL);
    TargetAdd(target);
}

void JeepMoveWalls(void** walls, void** floors, Matrix* matrix) {
    s32 by[4];
    s32 i;

    by[0] = matrix->mRow[3].x;
    by[1] = matrix->mRow[3].y;
    by[2] = matrix->mRow[3].z;
    for (i = 0; i < kJeepWalls; i++) {
        fn_7F10BF44(walls[i], (s32*)&lbl_7F493210, matrix);
        fn_7F10C154(walls[i], by);
    }
    for (i = 0; i < kJeepFloors; i++) {
        fn_7F10CF70(floors[i], (s32*)&lbl_7F493210, matrix);
        fn_7F10D198(floors[i], by);
    }
}

void JeepFreeWalls(void** walls, void** floors) {
    s32 i;

    for (i = 0; i < kJeepWalls; i++) {
        if (walls[i] != NULL) {
            fn_7F10C3F0(walls[i]);
        }
    }
    for (i = 0; i < kJeepFloors; i++) {
        if (floors[i] != NULL) {
            fn_7F10D51C(floors[i]);
        }
    }
}

static s32 sFloors[kJeepFloors][4][4] = {
    {{-730, 700, 1900, 0x10002900}, {-850, 735, 625, 0}, {850, 735, 625, 0}, {730, 700, 1900, 0}},
    {{-850, 550, -485, 0x10002900}, {-850, 550, -1820, 0}, {850, 550, -1820, 0}, {850, 550, -485, 0}},
    {{135, 300, -275, 0x80002900}, {135, 935, -475, 0}, {715, 935, -475, 0}, {715, 300, -275, 0}},
    {{-850, 260, 625, 0x20002900}, {-850, 260, -485, 0}, {850, 260, -485, 0}, {850, 260, 625, 0}},
};
static Vec4 sSparks = {230.0f, -130.0f, 0.0f, 0.0f};

/* The first corner's fourth number: flags, a wall's second one's: its height. */
void JeepMakeWalls(void** walls, void** floors, s32 map, Matrix* matrix) {
    s32 grounds = MapsGrounds(map);
    s32 corners[kJeepWalls][2][4] = {
        {{-850, -100, 1900, 0x10002900}, {850, -100, 1900, 390}},
        {{-850, -100, 1900, 0x10002900}, {-850, -100, 585, 400}},
        {{850, -100, 1900, 0x10002900}, {850, -100, 585, 400}},
        {{-850, -50, 585, 0x10002900}, {-850, -50, -610, 150}},
        {{850, -50, 585, 0x10002900}, {850, -50, -610, 150}},
        {{-850, -100, -610, 0x10002900}, {-850, -100, -1920, 325}},
        {{850, -100, -610, 0x10002900}, {850, -100, -1920, 325}},
        {{-835, -100, 565, 0x50002900}, {835, -100, 565, 350}},
        {{-80, 570, -1155, 0x30002900}, {0, 570, -1045, 400}},
    };
    s32 i;

    for (i = 0; i < kJeepFloors; i++) {
        floors[i] = fn_7F10D22C(grounds, sFloors[i][0], sFloors[i][1], sFloors[i][2], sFloors[i][3], 4, sFloors[i][0][3]);
    }
    for (i = 0; i < kJeepWalls; i++) {
        s32 flags = corners[i][0][3];

        corners[i][0][3] = corners[i][1][3];
        walls[i] = fn_7F10C1C8(grounds, corners[i][0], corners[i][1], flags);
    }
    JeepMoveWalls(walls, floors, matrix);
}

static s32 JeepInit(Jeep* self, s32 name, s32 map) {
    Body* body;
    Body* wheels;
    Body* beam0;
    Control* control = &self->mControl;
    Body* beam1;
    Body* brake;

    if (fn_7F022FB4(control, name, map, 0) < 0) {
        return -1;
    }
    fn_7F023F7C(control, 237, 0, 0);
    control->mFlags |= 1;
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
    beam0 = &self->mBeams[0];
    fn_7F04272C(beam0, 0x97E792, 0x12);
    fn_7F042C1C(beam0, self->mBodyTurns);
    fn_7F042B20(beam0, &self->mLights[2]);
    fn_7F0B1144(beam0->mObject, 0, 1, 0, 1.0f);
    beam0->mObject->mParent = &self->mBody.mObject->mMatrix;
    beam1 = &self->mBeams[1];
    fn_7F04272C(beam1, 0x348F7D, 0x12);
    fn_7F042C1C(beam1, self->mBodyTurns);
    fn_7F042B20(beam1, &self->mLights[3]);
    fn_7F0B1144(beam1->mObject, 0, 0, 0, 1.0f);
    beam1->mObject->mParent = &self->mBody.mObject->mMatrix;
    brake = &self->mBrakeLights;
    fn_7F04272C(brake, 0x89A3FC, 0x12);
    fn_7F042C1C(brake, self->mBodyTurns);
    fn_7F042B20(brake, &self->mLights[4]);
    brake->mObject->mParent = &self->mBody.mObject->mMatrix;
    JeepMakeTarget(self);
    self->mMap = map;
    self->mRotation = control->mRotation;
    self->mPlace.x = 0.0f;
    self->mPlace.y = 0.0f;
    self->mPlace.z = 0.0f;
    self->mPlaceBefore = self->mPlace;
    gJeepChase.mPlace = self->mPlaceBefore;
    self->mSlide = gNoAngles;
    self->mStep = self->mSlide;
    self->mStepBefore = self->mStep;
    self->mStep.z = -200;
    self->mStepBefore.z = -0x800;
    self->mLane = 0;
    self->mLaneTo = 0;
    gJeepChase.mStep.x = -self->mStep.x;
    gJeepChase.mStep.y = -self->mStep.y;
    gJeepChase.mStep.z = -self->mStep.z;
    gJeepChase.mStepBefore = gJeepChase.mStep;
    self->mTime = 0;
    self->mSpeedTo = 200;
    self->mSpeed = 200;
    self->mWheelSpeed = self->mSpeed;
    self->mSteer = 0;
    self->mBangTime = 120;
    self->mUpdate = JeepDrive;
    self->mState = 0;
    self->mBumpTime = 0;
    self->mDriver = NewJeepDriver(control, &self->mBody.mObject->mMatrix, gJeepChase.mIsOtacon);
    sJeep = self;
    fn_7F09C990(control, &body->mObject->mMatrix);
    gJeepChase.mJeep = control;
    gJeepChase.mJeepRotation = &control->mRotation;
    gJeepChase.mJeepBody = body;
    gJeepChase.mDriver |= kDriverDrives;
    JeepEngineStart(self);
    JeepMakeWalls(self->mWalls, self->mFloors, map, &self->mBody.mObject->mMatrix);
    return 0;
}

void* NewJeep(s32 name, s32 map) {
    Jeep* self = ActorNew(6, 0x2000, sizeof(Jeep), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)JeepUpdate, (ActorFunc)JeepEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (JeepInit(self, name, map) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

static void JeepEaseSpeed(Jeep* self) {
    if (self->mBumpTime == 0) {
        self->mSpeed = EaseStep(self->mSpeed, self->mSpeedTo, 5);
    } else {
        self->mSpeed = EaseStep(self->mSpeed, self->mSpeedTo, 10);
    }
}

/* Goes on by mSpeed and turns to where its lane will be. */
static void JeepFollowRoad(Jeep* self) {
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
    ShortsToFloats(road, (f32*)&way);
    self->mRotation.y = VecYaw(&way);
    self->mTime++;
    self->mSpeedTo = EaseStep(self->mSpeedTo, 200, 10);
}

/* A barrier breaks: five boards, from the top down. */
static void JeepBarrierBreaks(void) {
    Vec4 at = {-400.0f, 475.0f, 560.0f, 0.0f};

    fn_7F09B1B4(&at, 0xC00, 0);
    at.y -= 65.0f;
    fn_7F09B1B4(&at, 0xC00, 0);
    at.y -= 55.0f;
    fn_7F09B1B4(&at, 0xC00, 0);
    at.y -= 105.0f;
    fn_7F09B1B4(&at, 0xC00, 0);
    at.y -= 75.0f;
    fn_7F09B1B4(&at, 0xC00, 0);
}

static void JeepDrive(Jeep* self) {
    JeepEaseSpeed(self);
    JeepFollowRoad(self);
    if (self->mBreaks > 1) {
        self->mBreaks--;
    } else if (self->mBreaks == 1) {
        self->mBreaks = 0;
        JeepBarrierBreaks();
        SoundPlayAt(0x796, &self->mControl.mPosition, 1);
    }
    self->mLane = EaseStep(self->mLane, self->mLaneTo, 7);
    if (gJeepChase.mEvent != 0) {
        if (gJeepChase.mEvent == 1) {
            self->mUpdate = JeepBrake;
        } else if (gJeepChase.mEvent == 3) {
            self->mUpdate = JeepBrake;
        } else if (gJeepChase.mEvent == 7) {
            self->mUpdate = JeepKeepRight;
        } else if (gJeepChase.mEvent == 8) {
            self->mUpdate = JeepKeepLeft;
        }
    }
}

#define WHEEL(self, part) (&(self)->mWheels.mObject->mParts[part].mMatrix)

/* Comes to a stop before a barrier; the talk goes on until it is to start again. */
static void JeepBrake(Jeep* self) {
    Control* control = &self->mControl;

    switch (self->mState) {
    case 0:
        self->mTime = 0;
        self->mState = 5;
    case 1:
        JeepFollowRoad(self);
        self->mLane = EaseStep(self->mLane, 250, 30);
        self->mSpeed = EaseStep(self->mSpeed, self->mSpeedTo, 5);
        if (fn_7F0939F8(control->mPosition.z, 3500) == kPieceBarrier) {
            self->mState = 2;
            self->mSlide = self->mStep;
            gJeepChase.mDriver |= kDriverHolds | kDriverBrakes;
            SoundPlayVolume(&control->mPosition, 0x79C, 63);
            NewPadVibration(sVibrateBrake, kAdds | 1);
            JeepEngineStop(self);
        }
        break;
    case 2: {
        Vec4 step = {0.0f, 0.0f, 0.0f, 0.0f};

        step.z = self->mSpeed;
        TransformMake(&lbl_7F493220, &self->mRotation);
        TransformDirections(&step, &step, 1);
        self->mSlide.x = EaseBy16(self->mSlide.x, 0);
        self->mSlide.z = EaseBy16(self->mSlide.z, 0);
        self->mStep.x = step.x + self->mSlide.x;
        self->mStep.z = step.z + self->mSlide.z;
        self->mRotation.y = EaseBy16(self->mRotation.y, 0xC00);
        self->mSpeed = EaseBy8(self->mSpeed, 0);
        self->mWheelSpeed = 0;
        if (self->mSpeed < 50 && self->mSpeed > 5) {
            JeepDust(WHEEL(self, 1), &self->mBody.mObject->mMatrix, 20, 48, 5, 1.0f);
            JeepDust(WHEEL(self, 2), &self->mBody.mObject->mMatrix, 20, 48, 5, 1.0f);
        }
        self->mWheelSpeed = 0;
        self->mSteer = EaseStep(self->mSteer, -400, 20);
        if (self->mStep.x == 0 && self->mStep.z == 0) {
            self->mState = 3;
            gJeepChase.mDriver &= ~(kDriverHolds | kDriverBrakes);
            gJeepChase.mDriver &= ~kDriverDrives;
            self->mTime = 0;
            JeepChaseSay(4);
        }
        break;
    }
    case 3:
        self->mTime++;
        self->mSteer = EaseStep(self->mSteer, -300, 10);
        if (self->mTime == sSayWait + 150) {
            JeepChaseSay(10);
        } else if (self->mTime == sSayWait + 300) {
            switch ((u32)Random() % 3) {
            case 0:
                JeepChaseSay(11);
                break;
            case 1:
                JeepChaseSay(13);
                break;
            case 2:
                JeepChaseSay(14);
                break;
            }
        }
        if (JeepIsToStart() == 1) {
            self->mState = 4;
            self->mTime = 0;
            fn_7F0940C8(1);
            if (!JeepChaseSpeaks()) {
                if (self->mSaid & 1) {
                    JeepChaseSay(5);
                } else {
                    JeepChaseSay(2);
                }
                self->mSaid |= 1;
            }
        }
        break;
    case 4:
        self->mTime++;
        if (self->mTime > 2) {
            self->mUpdate = JeepBreakThrough;
            self->mState = 0;
        }
        break;
    case 5:
        JeepFollowRoad(self);
        self->mLane = EaseStep(self->mLane, 250, 30);
        self->mSpeed = EaseStep(self->mSpeed, self->mSpeedTo, 5);
        if (fn_7F0939F8(control->mPosition.z, 13500) == kPieceBarrier) {
            if (!JeepChaseSpeaks()) {
                JeepChaseSay(0);
            }
            self->mState = 1;
            sSayWait = (u32)Random() % 120;
        }
        break;
    }
}

/* Backs away, turns, and drives through the barrier. */
static void JeepBreakThrough(Jeep* self) {
    Control* control = &self->mControl;
    Vec4 step;
    s32 lane, change;

    switch (self->mState) {
    case 0:
        self->mTime = 0;
        self->mState = 1;
        self->mSteer = -300;
        gJeepChase.mDriver |= kDriverHolds | kDriverBrakes;
        gJeepChase.mDriver |= kDriverDrives;
        SoundPlayVolume(&control->mPosition, 0x7A1, 63);
        NewPadVibration(sVibrateStart, kAdds | 1);
    case 1:
        self->mLane = EaseStep(self->mLane, 750, 50);
        step = lbl_7F493220;
        JeepSwing(&step, &self->mRotation.y, self->mSteer, self->mSpeed);
        self->mStep.x = step.x;
        self->mStep.z = step.z;
        self->mSpeed = EaseStep(self->mSpeed, -250, 10);
        self->mSteer = EaseStep(self->mSteer, -600, 20);
        if ((self->mRotation.y & 0xFFF) < 1800) {
            self->mState = 2;
        }
        break;
    case 2:
        self->mLane = EaseStep(self->mLane, 750, 50);
        step = lbl_7F493220;
        JeepSwing(&step, &self->mRotation.y, self->mSteer, self->mSpeed);
        self->mStep.x = step.x;
        self->mStep.z = step.z;
        self->mSpeed = EaseStep(self->mSpeed, 0, 20);
        self->mSteer = EaseStep(self->mSteer, 0, 7);
        if (self->mSpeed == 0) {
            self->mTime = 0;
            self->mState = 5;
            SoundPlayVolume(&control->mPosition, 0x79A, 63);
            SoundPlayVolume(&control->mPosition, 0x79F, 63);
            NewPadVibration(sVibrateStart, kAdds | 1);
            gJeepChase.mDriver &= ~(kDriverHolds | kDriverBrakes);
            gJeepChase.mDriver |= kDriverTurns;
        }
        break;
    case 3:
        if (++sLaneTime < 15) {
            lane = 1000;
            change = 100;
        } else {
            lane = 2620;
            change = 100;
        }
        JeepFollowRoad(self);
        self->mLane = EaseStep(self->mLane, lane / 2, change / 2);
        self->mSpeed = EaseStep(self->mSpeed, self->mSpeedTo, sSpeedStep);
        sSpeedStep += 2;
        self->mSteer = EaseStep(self->mSteer, 50, 10);
        if (fn_7F0939F8(control->mPosition.z, -3250) == kPieceBarrier) {
            self->mState = 4;
        }
        if (self->mSpeed < 200) {
            JeepDust(WHEEL(self, 1), &self->mBody.mObject->mMatrix, 20, 48, 5, 1.0f);
            JeepDust(WHEEL(self, 2), &self->mBody.mObject->mMatrix, 20, 48, 5, 1.0f);
        }
        break;
    case 4:
        JeepFollowRoad(self);
        self->mLane = EaseStep(self->mLane, 600, 50);
        self->mSpeed = EaseStep(self->mSpeed, 200, 5);
        self->mSteer = EaseStep(self->mSteer, 0, 7);
        if (fn_7F0939F8(control->mPosition.z, -6000) == kPieceBarrier) {
            SoundPlayAt(0x7A9, &control->mPosition, 1);
            self->mState = -1;
            self->mBreaks = 2;
            JeepBarrierBreaks();
            NewPadVibration(gVibrateBoards, kAdds | 1);
        }
        self->mSteer = EaseStep(self->mSteer, 0, 20);
        break;
    case 5:
        JeepDust(WHEEL(self, 1), &self->mBody.mObject->mMatrix, 20, 48, 5, 1.0f);
        JeepDust(WHEEL(self, 2), &self->mBody.mObject->mMatrix, 20, 48, 5, 1.0f);
        self->mSteer = EaseStep(self->mSteer, 100, 30);
        self->mTime++;
        if (self->mTime > 0) {
            self->mState = 3;
            self->mSpeed = 0;
            self->mLane = 750;
            sLaneTime = 0;
            sSpeedStep = 2;
            JeepEngineStart(self);
        }
        break;
    }
    if (self->mState == -1) {
        self->mUpdate = JeepDrive;
        self->mState = 0;
    }
}

/* Around what stands in the way. */
static void JeepKeepRight(Jeep* self) {
    JeepEaseSpeed(self);
    JeepFollowRoad(self);
    switch (self->mState) {
    case 0:
        self->mLane = EaseStep(self->mLane, 750, 50);
        if (fn_7F0939F8(self->mControl.mPosition.z, 2000) == 11) {
            self->mState = 1;
            fn_7F0DC244(3);
            SoundPlayVolume(NULL, 0x7A8, 63);
        }
        break;
    case 1:
        self->mLane = EaseStep(self->mLane, 1500, 50);
        if (fn_7F0939F8(self->mControl.mPosition.z, 3000) == 13) {
            self->mState = 2;
            fn_7F0DC244(1);
            SoundPlayVolume(NULL, 0x7A8, 63);
        }
        break;
    case 2:
        self->mLane = EaseStep(self->mLane, 750, 50);
        if (self->mLane == 750) {
            self->mUpdate = JeepDrive;
            self->mState = 0;
        }
        break;
    }
    if (gJeepChase.mEvent == 8 && sTurnDone != 0) {
        self->mUpdate = JeepKeepLeft;
    }
}

static void JeepKeepLeft(Jeep* self) {
    JeepEaseSpeed(self);
    JeepFollowRoad(self);
    switch (self->mState) {
    case 0:
        self->mLane = EaseStep(self->mLane, -750, 50);
        if (fn_7F0939F8(self->mControl.mPosition.z, 2000) == 12) {
            self->mState = 1;
            fn_7F0DC244(4);
        }
        break;
    case 1:
        self->mLane = EaseStep(self->mLane, -1350, 50);
        if (fn_7F0939F8(self->mControl.mPosition.z, 3000) == 14) {
            self->mState = 2;
            fn_7F0DC244(5);
        }
        if (++sSquealTime > 18) {
            sSquealTime = 0;
            SoundPlayVolume(NULL, 0x7A7, 63);
        }
        break;
    case 2:
        self->mLane = EaseStep(self->mLane, -750, 50);
        if (self->mLane == -750) {
            self->mUpdate = JeepRace;
            self->mState = 0;
        }
        break;
    }
}

/* Beside Liquid's jeep. */
static void JeepRace(Jeep* self) {
    JeepEaseSpeed(self);
    JeepFollowRoad(self);
    switch (self->mState) {
    case 0:
    case 1:
        self->mLaneTo = -1000;
        if (gJeepChase.mSnake & 4) {
            gJeepChase.mSnake &= ~4;
            self->mState = 2;
        }
        self->mLane = EaseStep(self->mLane, self->mLaneTo, 5);
        break;
    case 2:
        self->mLaneTo = -1125;
        if (gJeepChase.mSnake & 8) {
            gJeepChase.mSnake &= ~8;
            self->mState = 1;
        }
        if (gJeepChase.mSnake & 0x10) {
            self->mLaneTo = -1275;
            self->mLane = EaseStep(self->mLane, self->mLaneTo, 50);
        } else {
            self->mLane = EaseStep(self->mLane, self->mLaneTo, 30);
        }
        break;
    }
}

s32 JeepSpeed(void) {
    return sJeep->mSpeed;
}

s32 JeepPlace(s16* to) {
    FloatsToShorts((f32*)&sJeep->mControl.mPosition, to);
    return sJeep->mLane;
}

static s32 JeepIsToStart(void) {
    return gJeepChase.x114_ == 0;
}

/* One step of a jeep with its front wheels at an angle: the front goes along the wheels, the back follows. */
static void JeepSwing(Vec4* step, s16* yaw, s32 angle, s32 speed) {
    Vec4 frontNow;
    Vec4 front;
    Vec4 place;
    Vec4 back = {0.0f, 0.0f, 0.0f, 0.0f};
    Vec4 middle = {0.0f, 0.0f, 1125.0f, 0.0f};
    Angles angles;

    front = lbl_7F493220;
    front.z = speed;
    angles = gNoAngles;
    angles.y = *yaw;
    TransformMake(&lbl_7F493220, &angles);
    TransformPoints(&middle, &middle, 1);
    TransformPoints(&front, &back, 1);
    back.x = back.x * AngleCos(angle) / 4096.0f;
    back.z = back.z * AngleCos(angle) / 4096.0f;
    VecAdd(step, &back, step);
    angles.y = angle;
    TransformPoints(&lbl_7F493220, &place, 1);
    TransformMake(&place, &angles);
    TransformPoints(&front, &frontNow, 1);
    VecAdd(&middle, &frontNow, &frontNow);
    VecSubtract(&frontNow, &back, &middle);
    *yaw = YawOf(middle.x, middle.z);
}

static void JeepEngineStart(Jeep* self) {
    if (!fn_80051BB0(self->mEngine, 0, 0)) {
        self->mEngine = SoundStartWith(kSoundEngine, 63, NULL, 50, 0);
    }
}

static void JeepEngineStop(Jeep* self) {
    fn_800516D4(kSoundEngine, kSoundEngine, 2, 1, 0, 3);
    self->mEngine = 0;
}

Angles* JeepStep(s32 before) {
    if (before != 0) {
        return &sJeep->mStepBefore;
    }
    return &sJeep->mStep;
}

static void JeepEngineUpdate(Jeep* self) {
    if (fn_80051BB0(self->mEngine, 0, 0)) {
        u8 volume = SoundVolumePercent((u8)SoundVolumeAt(&self->mControl.mPosition, 1), 60);

        fn_800516D4(kSoundEngine, kSoundEngine, 8, 5, volume, 3);
    }
}

/* Exhaust: every 512 frames, and after each push. */
static void JeepSparks(Jeep* self, s32* time) {
    Vec4 at;

    if ((gFrames & 0x1FF) == 0) {
        *time = 10;
    }
    if (*time != 0) {
        TransformSet(&self->mBody.mObject->mMatrix);
        TransformDirections(&sSparks, &at, 1);
        at.x += WHEEL(self, 1)->mRow[3].x;
        at.y += WHEEL(self, 1)->mRow[3].y;
        at.z += WHEEL(self, 1)->mRow[3].z;
        fn_7F1D2D04(&at, 20, 72, 2, 0.35f);
        --*time;
    }
}
