#include "Engine/GameState.h"
#include "Engine/Matrix.h"
#include "Engine/Memory.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Resource.h"
#include "Engine/Script.h"
#include "Game/Ground.h"
#include "Game/Map.h"
#include "Game/RayGlow.h"
#include "Game/Rex.h"
#include "Game/Situation.h"
#include "Game/Status.h"
#include "Game/Walls.h"

/* How Rex begins: what the script's options say, its body with all that hangs on it, its life bar and the walls around it. It is made
 * once for each part of the fight; what the options leave out stays as it was the time before. */

#define MODEL(n) (self->mBody.mObject->mParts[n].mModel)

/* The options are in seconds of 30 frames, meters, degrees and km. */
#define FRAMES(n) ((s32)(60.0f * ((f32)(n) / 30.0f)))
#define DEGREES(n) ((n) * 4096 / 360)
#define SPEED(n) ((n) * 1000000 / 60 / 60 / 30)
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define MIN(a, b) ((a) < (b) ? (a) : (b))

/* The option's next value, if there is one. */
#define NEXT(to, value) if ((at = ScriptMore()) != NULL) to = value;
#define VALUE ScriptValue(at)

enum { kRexBoxes = 37 };


static s32 sMissiles[3] = {0xC1A9C3, 0xC1A9C4, 0xC1A9C5};
static s32 sMissiles2[3] = {0xCDA9C3, 0xCDA9C4, 0xCDA9C5};
Rex gRexKept;

static s32 lbl_80558E90;
s32 lbl_80558E94;

s32 fn_7F06B69C(f32 y, f32 x) {
    return 4096.0f * Atan2F(y, x) / 3.1415927f / 2.0f;
}

static void RexSetupUpdate(Rex* self) {
    RexUpdate(self);
}

static void RexSetupEnd(Rex* self) {
    RexEnd(self);
}

static void RexReadOptions(Rex* self) {
    char* at;
    s32 value;

    self->mLighting.mX[3] = gRexKept.mLighting.mX[3];
    self->mLighting.mY[3] = gRexKept.mLighting.mY[3];
    self->mLighting.mZ[3] = gRexKept.mLighting.mZ[3];
    if (ScriptFind('a') != NULL) {
        self->mLighting.mZ[3] = self->mLighting.mY[3] = self->mLighting.mX[3] = 16.0f;
        NEXT(self->mLighting.mX[3], VALUE)
        NEXT(self->mLighting.mY[3], VALUE)
        NEXT(self->mLighting.mZ[3], VALUE)
    }
    self->mSeesFar = gRexKept.mSeesFar;
    self->mSeesAcross = gRexKept.mSeesAcross;
    self->mSeesUp = gRexKept.mSeesUp;
    self->x17a0_ = gRexKept.x17a0_;
    if (ScriptFind('e') != NULL) {
        NEXT(self->mSeesFar, VALUE * 1000)
        NEXT(self->mSeesAcross, DEGREES(VALUE))
        NEXT(self->mSeesUp, DEGREES(VALUE))
        NEXT(self->x17a0_, VALUE)
    }
    self->x17bc_ = gRexKept.x17bc_;
    self->x17c0_ = gRexKept.x17c0_;
    self->x17c4_ = gRexKept.x17c4_;
    self->x17c8_ = gRexKept.x17c8_;
    if (ScriptFind('c') != NULL) {
        NEXT(self->x17bc_, VALUE * 1000)
        NEXT(self->x17c0_, VALUE * 1000)
        NEXT(self->x17c4_, VALUE * 1000)
        NEXT(self->x17c8_, VALUE * 1000)
    }
    self->x17a4_ = gRexKept.x17a4_;
    self->x17a8_ = FRAMES(gRexKept.x17a8_);
    self->x17ac_ = gRexKept.x17ac_;
    self->x17b0_ = FRAMES(gRexKept.x17b0_);
    self->x17b4_ = gRexKept.x17b4_;
    self->x17b8_ = gRexKept.x17b8_;
    if (ScriptFind('d') != NULL) {
        NEXT(self->x17a4_, VALUE)
        NEXT(self->x17a8_, FRAMES(VALUE))
        NEXT(self->x17ac_, VALUE)
        NEXT(self->x17b0_, FRAMES(VALUE))
        NEXT(self->x17b4_, VALUE)
        NEXT(self->x17b8_, VALUE)
    }
    self->x17cc_ = gRexKept.x17cc_;
    self->x17d0_ = gRexKept.x17d0_;
    self->x17d4_ = gRexKept.x17d4_;
    if (ScriptFind('s') != NULL) {
        NEXT(self->x17cc_, VALUE)
        NEXT(self->x17d0_, DEGREES(VALUE))
        NEXT(self->x17d4_, DEGREES(VALUE))
    }
    self->mGunShots = gRexKept.mGunShots;
    self->mGunRest = gRexKept.mGunRest;
    self->mGunFrames = gRexKept.mGunFrames;
    self->mGunAngles[0] = gRexKept.mGunAngles[0];
    self->mGunAngles[1] = gRexKept.mGunAngles[1];
    self->mGunAngles[2] = gRexKept.mGunAngles[2];
    self->mGunAngles[3] = gRexKept.mGunAngles[3];
    self->mGunSpread[0] = gRexKept.mGunSpread[0];
    self->mGunSpread[1] = gRexKept.mGunSpread[1];
    self->x17fc_ = gRexKept.x17fc_;
    self->x1800_ = gRexKept.x1800_;
    self->mGunRange = gRexKept.mGunRange;
    self->mGunSpeed = gRexKept.mGunSpeed;
    self->x1814_ = gRexKept.x1814_;
    self->x1818_ = gRexKept.x1818_;
    self->x19e0_ = gRexKept.x19e0_;
    self->x180c_ = gRexKept.x180c_;
    self->x1810_ = gRexKept.x1810_;
    if (ScriptFind('g') != NULL) {
        NEXT(self->mGunShots, VALUE)
        NEXT(self->mGunRest, FRAMES(VALUE))
        NEXT(self->mGunFrames, FRAMES(VALUE) + 1)
        NEXT(self->mGunAngles[0], DEGREES(VALUE))
        NEXT(self->mGunAngles[1], DEGREES(VALUE))
        NEXT(self->mGunAngles[2], DEGREES(VALUE))
        NEXT(self->mGunAngles[3], DEGREES(VALUE))
        NEXT(self->mGunSpread[0], DEGREES(VALUE))
        NEXT(self->mGunSpread[1], DEGREES(VALUE))
        NEXT(self->x17fc_, VALUE)
        NEXT(self->x1800_, VALUE)
        NEXT(self->mGunRange, VALUE * 1000)
        NEXT(self->mGunSpeed, SPEED(VALUE))
        if ((at = ScriptMore()) != NULL) {
            self->x1814_ = VALUE;
            self->x1818_ = VALUE;
        }
        NEXT(self->x19e0_, VALUE / 100.0f)
        if ((at = ScriptMore()) != NULL) {
            if (VALUE == 1) {
                self->x180c_ = 0;
                self->x1810_ = 0;
            }
        }
    }
    self->x19e4_ = gRexKept.x19e4_;
    self->mRayRest = gRexKept.mRayRest;
    self->mRayAngles[0] = gRexKept.mRayAngles[0];
    self->mRayAngles[1] = gRexKept.mRayAngles[1];
    self->mRayAngles[2] = gRexKept.mRayAngles[2];
    self->mRaySpread[0] = gRexKept.mRaySpread[0];
    self->mRaySpread[1] = gRexKept.mRaySpread[1];
    self->x1a00_ = gRexKept.x1a00_;
    self->mRayForce = gRexKept.mRayForce;
    self->mRayRange = gRexKept.mRayRange;
    self->mRaySpeed = gRexKept.mRaySpeed;
    self->mRayTurn = gRexKept.mRayTurn;
    self->mRayColor[0] = gRexKept.mRayColor[0];
    self->mRayColor[1] = gRexKept.mRayColor[1];
    self->mRayColor[2] = gRexKept.mRayColor[2];
    self->x1678_ = gRexKept.x1678_;
    self->x1674_ = gRexKept.x1674_;
    self->x1760_ = gRexKept.x1760_;
    self->x1768_ = 0;
    self->x176c_ = 0;
    if (ScriptFind('l') != NULL) {
        NEXT(self->x19e4_, VALUE)
        NEXT(self->mRayRest, FRAMES(VALUE))
        NEXT(self->mRayAngles[0], DEGREES(VALUE))
        NEXT(self->mRayAngles[1], DEGREES(VALUE))
        NEXT(self->mRayAngles[2], DEGREES(VALUE))
        NEXT(self->mRaySpread[0], DEGREES(VALUE))
        NEXT(self->mRaySpread[1], DEGREES(VALUE))
        NEXT(self->x1a00_, VALUE)
        NEXT(self->mRayForce, VALUE)
        NEXT(self->mRayRange, VALUE * 1000)
        NEXT(self->mRaySpeed, SPEED(VALUE))
        NEXT(self->mRayTurn, DEGREES(VALUE))
        NEXT(self->mRayColor[0], MIN(MAX(VALUE, 0), 255))
        NEXT(self->mRayColor[1], MIN(MAX(VALUE, 0), 255))
        NEXT(self->mRayColor[2], MIN(MAX(VALUE, 0), 255))
        if ((at = ScriptMore()) != NULL) {
            self->x1678_ = VALUE;
            self->x1674_ = 0;
        }
        if ((at = ScriptMore()) != NULL) {
            if (VALUE == 1) {
                self->x1674_ = 0;
                self->x1760_ = gNoAngles;
            }
        }
    }
    self->x1a24_ = gRexKept.x1a24_;
    self->x1a28_ = gRexKept.x1a28_;
    self->mMissileRest = FRAMES(gRexKept.mMissileRest);
    self->mMissileAngles[0] = gRexKept.mMissileAngles[0];
    self->mMissileAngles[1] = gRexKept.mMissileAngles[1];
    self->x1a38_ = gRexKept.x1a38_;
    self->x1a3c_ = gRexKept.x1a3c_;
    self->mMissileRange = gRexKept.mMissileRange;
    self->mMissileSpeed = gRexKept.mMissileSpeed;
    self->mMissileGoal = gRexKept.mMissileGoal;
    if (ScriptFind('m') != NULL) {
        self->mMissileGoal = NULL;
        NEXT(self->x1a24_, VALUE)
        NEXT(self->x1a28_, VALUE)
        NEXT(self->mMissileRest, FRAMES(VALUE) + 1)
        NEXT(self->mMissileAngles[0], DEGREES(VALUE))
        NEXT(self->mMissileAngles[1], DEGREES(VALUE))
        NEXT(self->x1a38_, VALUE)
        NEXT(self->x1a3c_, VALUE)
        NEXT(self->mMissileRange, VALUE * 1000)
        NEXT(self->mMissileSpeed, SPEED(VALUE))
        if ((at = ScriptMore()) != NULL) {
            if (VALUE == 1) {
                self->mMissileGoal = &gSnakePosition;
            }
        }
    }
    self->mControl.mPosition = gRexKept.mControl.mPosition;
    self->mControl.mTurn = gRexKept.mControl.mTurn;
    self->x1a4c_ = gRexKept.x1a4c_;
    self->x1a5c_ = gRexKept.x1a5c_;
    self->mReturnPlace = gRexKept.mReturnPlace;
    self->mReturnTurn = gRexKept.mReturnTurn;
    self->x1a84_ = gRexKept.x1a84_;
    self->x1a94_ = gRexKept.x1a94_;
    if (ScriptFind('p') != NULL) {
        NEXT(self->mControl.mPosition.x, VALUE)
        NEXT(self->mControl.mPosition.y, VALUE)
        NEXT(self->mControl.mPosition.z, VALUE)
        NEXT(self->mControl.mTurn.x, DEGREES(VALUE))
        NEXT(self->mControl.mTurn.y, DEGREES(VALUE))
        NEXT(self->mControl.mTurn.z, DEGREES(VALUE))
        NEXT(self->x1a4c_.w, VALUE)
        NEXT(self->x1a4c_.x, VALUE * 1000)
        NEXT(self->x1a4c_.y, VALUE * 1000)
        NEXT(self->x1a4c_.z, VALUE * 1000)
        NEXT(self->x1a5c_.w, VALUE)
        NEXT(self->x1a5c_.x, DEGREES(VALUE))
        NEXT(self->x1a5c_.y, DEGREES(VALUE))
        NEXT(self->x1a5c_.z, DEGREES(VALUE))
        NEXT(self->mReturnPlace.w, VALUE)
        NEXT(self->mReturnPlace.x, VALUE * 1000)
        NEXT(self->mReturnPlace.y, VALUE * 1000)
        NEXT(self->mReturnPlace.z, VALUE * 1000)
        NEXT(self->mReturnTurn.w, VALUE)
        NEXT(self->mReturnTurn.x, DEGREES(VALUE))
        NEXT(self->mReturnTurn.y, DEGREES(VALUE))
        NEXT(self->mReturnTurn.z, DEGREES(VALUE))
        NEXT(self->x1a84_.w, VALUE)
        NEXT(self->x1a84_.x, VALUE * 1000)
        NEXT(self->x1a84_.y, VALUE * 1000)
        NEXT(self->x1a84_.z, VALUE * 1000)
        NEXT(self->x1a94_.w, VALUE)
        NEXT(self->x1a94_.x, DEGREES(VALUE))
        NEXT(self->x1a94_.y, DEGREES(VALUE))
        NEXT(self->x1a94_.z, DEGREES(VALUE))
    } else {
        if (self->mReturnPlace.w != 0.0f) {
            self->mControl.mPosition = gRexKept.mReturnPlace;
        }
        if (self->mReturnTurn.w != 0) {
            self->mControl.mTurn = gRexKept.mReturnTurn;
        }
    }
    if (ScriptFind('z') != NULL) {
        self->x26a0_ = -1;
        self->x26a4_ = -1;
        NEXT(self->x26a4_, VALUE)
        NEXT(self->x26a0_, VALUE)
    } else {
        self->x26a0_ = gRexKept.x26a0_;
        self->x26a4_ = gRexKept.x26a4_;
    }
    if (self->x17a4_ > 0) {
        self->x2a84_ = 0;
    } else {
        self->x2a84_ = 3;
    }
    if (ScriptFind('b') != NULL) {
        value = ScriptValue(ScriptMore());
        if (value == 0) {
            self->x2a84_ = 0;
        } else if (value == 1) {
            self->x2a84_ = 3;
        } else if (value == 2) {
            self->x2a84_ = 5;
        }
    }
    if (ScriptFind('f') != NULL) {
        self->x26a8_ = -1;
        self->x26ac_ = -1;
        NEXT(self->x26a8_, VALUE)
        NEXT(self->x26ac_, VALUE)
    } else {
        self->x26a8_ = gRexKept.x26a8_;
        self->x26ac_ = gRexKept.x26ac_;
    }
}

/* Snake himself runs into it. */
static void RexTouched(Target* attack, Target* target, void* data) {
    Rex* self = data;

    if (self->xd38_ == 0 && target == lbl_80580B44) {
        self->xd38_ = 1;
    }
}

/* A missile in its place on one of the sides. */
#define HANG_MISSILE(body, name, matrix)                                    \
    fn_7F04272C(&(body), name, 0x12);                                       \
    fn_7F042B20(&(body), &self->mLighting);                                 \
    (body).mObject->mParent = &(matrix);                                    \
    ObjectSetLighting((body).mObject, self->mBody.mObject->mLight);         \
    (body).mObject->mLights = self->mBody.mObject->mLights;

static void RexInitBody(Rex* self, s32 name, s32 map) {
    Vec4 position;
    Vec4 size, middle;
    Angles turn;
    Control* control = &self->mControl;
    Body* body = &self->mBody;
    Object* shadow;
    Model* model;
    s32 i;

    self->mName = name;
    self->mMap = map;
    position = self->mControl.mPosition;
    turn = self->mControl.mTurn;
    self->mWait = -1;
    self->mWaitBefore = -1;
    self->x1670_ = 0;
    self->x1671_ = 0;
    self->x2f40_ = 0;
    self->x2f44_ = 0;
    self->x2f48_ = 0;
    self->x2f4c_ = 0;
    fn_7F022FB4(control, (u32)name, map, 0x3010);
    ControlPlace(control, &position, &turn);
    fn_7F023E5C(control, body);
    fn_7F023F7C(control, 1000, 1000, 1000);
    fn_7F023FB4(control, 1000.0f, 1000.0f);
    fn_7F023FC0(control, 0, 0);
    fn_7F04272C(body, 0xA155F8, 0x1000120);
    fn_7F042B20(body, &self->mLighting);
    fn_7F042B6C(body, &control->mStep);
    fn_7F042C2C(body, 2, 0xA155F8, 0x80000);
    fn_7F042C94(body, 0, 10, 0, 0, 0);
    fn_7F04291C(body);
    control->mHeight = body->mHeight;
    fn_7F023170(control);
    fn_7F0429C4(body);
    control->mFlags |= 1;
    self->mControl.x30_ = 0;
    fn_7F024060(control, 3);
    self->x26c_ = 1;
    self->xd38_ = 0;
    self->x2f50_ = 0;
    self->x2f54_ = 0.0f;
    self->x2f58_ = 0;
    self->mControl.mRotation.x = self->mControl.mTurn.x;
    self->mControl.mRotation.y = self->mControl.mTurn.y;
    self->mControl.mRotation.z = self->mControl.mTurn.z;
    self->x1b20_ = 1;
    self->x1b70_[1] = self->mGunFrames / 2;
    self->x1b70_[2] = self->mGunFrames / 2;
    self->x1b80_ = self->mMissileRest / 2;
    self->x1b90_[0] = self->mGunShots;
    self->x1b90_[1] = self->mGunShots;
    self->mLeastRange = self->mGunRange;
    self->mLeastRange = MIN(self->mLeastRange, self->mRayRange);
    self->mLeastRange = MIN(self->mLeastRange, self->mMissileRange);
    self->mMostRange = self->mGunRange;
    self->mMostRange = MAX(self->mMostRange, self->mRayRange);
    self->mMostRange = MAX(self->mMostRange, self->mMissileRange);
    self->mMiddleRange = (self->mLeastRange + self->mMostRange) / 2;
    self->mLeastNear = self->mGunRange - self->x17c0_;
    self->mLeastNear = MIN(self->mLeastNear, self->mRayRange - self->x17c4_);
    self->mLeastNear = MIN(self->mLeastNear, self->mMissileRange - self->x17c8_);
    self->mMostNear = self->mGunRange - self->x17c0_;
    self->mMostNear = MAX(self->mMostNear, self->mRayRange - self->x17c4_);
    self->mMostNear = MAX(self->mMostNear, self->mMissileRange - self->x17c8_);
    self->mMiddleNear = (self->mLeastNear + self->mMostNear) / 2;

    self->mPartWidth = (MODEL(26)->mMax.z - MODEL(26)->mMin.z) / 2.0f;
    size.x = self->mPartWidth;
    size.y = self->mPartWidth + 500;
    size.z = self->mPartWidth;
    PSVEC4Subtract(&self->mBody.mObject->mParts[41].mMax, &self->mBody.mObject->mParts[41].mMin, &size);
    size.x *= 0.35f;
    size.y *= 0.35f;
    size.z *= 0.45f;
    PSVEC4Add(&self->mBody.mObject->mParts[41].mMax, &self->mBody.mObject->mParts[41].mMin, &middle);
    PSVEC4Scale(&middle, &middle, 0.5f);
    TargetInit(&self->xe10_, 0x1004025, self->mMap, 1, &size, &middle);
    TargetSetKind(&self->xe10_, 1);
    TargetSetDamage(&self->xe10_, &self->xef0_, 1, 0, 0, 0, &lbl_7F493220);
    TargetSetFunc(&self->xe10_, RexTouched, self);
    PSVEC4Subtract(&self->mBody.mObject->mParts[25].mMax, &self->mBody.mObject->mParts[25].mMin, &size);
    size.x *= 0.35f;
    size.y *= 0.35f;
    size.z *= 0.45f;
    PSVEC4Add(&self->mBody.mObject->mParts[25].mMax, &self->mBody.mObject->mParts[25].mMin, &middle);
    PSVEC4Scale(&middle, &middle, 0.5f);
    TargetInit(&self->xd50_, 0x1004025, self->mMap, 1, &size, &middle);
    TargetSetKind(&self->xd50_, 1);
    TargetSetDamage(&self->xd50_, &self->xed0_, 1, 0, 0, 0, &lbl_7F493220);
    TargetSetFunc(&self->xd50_, RexTouched, self);
    self->xef0_.mForce = 0xFF;
    self->xe10_.mKind |= 0x300000000000000ULL;
    self->xed0_.mForce = 0xFF;
    self->xd50_.mKind |= 0x300000000000000ULL;
    size.y = self->mPartWidth * 2;
    TargetInit(&self->xf10_, 4, self->mMap, 0, &size, &lbl_7F493220);
    TargetSetDamage(&self->xf10_, &self->x1090_, 3, 0xFFFF, 0, 0, &lbl_7F493220);
    TargetInit(&self->xfd0_, 4, self->mMap, 0, &size, &lbl_7F493220);
    TargetSetDamage(&self->xfd0_, &self->x10b0_, 3, 0xFFFF, 0, 0, &lbl_7F493220);

    self->x1aa4_ = 5.0f * (MODEL(2)->mMax.x - MODEL(2)->mMin.x) / 16.0f;
    self->x1aa8_ = (MODEL(2)->mMax.y - MODEL(2)->mMin.y) / 5.0f;
    self->x1ab4_ = -1.0f * (5.0f * (MODEL(2)->mMax.x - MODEL(2)->mMin.x) / 16.0f);
    self->x1ab8_ = (MODEL(2)->mMax.y - MODEL(2)->mMin.y) / 5.0f;
    self->mGunLimits[0] = self->mGunAngles[0] + self->mGunSpread[0];
    self->mGunLimits[1] = self->mGunAngles[1] + self->mGunSpread[0];
    self->mGunLimits[2] = self->mGunAngles[2];
    self->mGunLimits[3] = self->mGunAngles[3] + self->mGunSpread[1];
    self->x1ad8_ = -(MODEL(14)->mMax.y - MODEL(14)->mMin.y) / 2.0f;
    self->x1adc_ = 3.0f * (MODEL(14)->mMax.z - MODEL(14)->mMin.z) / 4.0f;
    self->x1ad8_ = -(MODEL(14)->mMax.y - MODEL(14)->mMin.y) / 2.0f;
    self->x1adc_ = 3.0f * (MODEL(14)->mMax.z - MODEL(14)->mMin.z) / 4.0f;
    self->mRayLimits[0] = self->mRayAngles[0] + self->mRaySpread[0];
    self->mRayLimits[1] = self->mRayAngles[1] + self->mRaySpread[0];
    self->mRayLimits[2] = self->mRayAngles[2] + self->mRaySpread[1];
    self->x1af4_ = -((MODEL(15)->mMax.y - MODEL(15)->mMin.y) / 5.0f);
    self->x1af8_ = 6.0f * (MODEL(15)->mMax.z - MODEL(15)->mMin.z) / 7.0f;
    self->x1b04_ = -((MODEL(31)->mMax.y - MODEL(31)->mMin.y) / 5.0f);
    self->x1b08_ = 6.0f * (MODEL(31)->mMax.z - MODEL(31)->mMin.z) / 7.0f;
    for (i = 0; i < kRexParts; i++) {
        self->mBody.mObject->mParts[i].mMatrix = lbl_7F471C90;
    }
    self->x2d7c_ = MODEL(4)->x20_.y;

    if (self->x2a84_ == 0) {
        self->x2a79_ = 1;
        self->mWanted = -1;
        fn_7F071314(self, 0, 0);
        fn_7F042C94(&self->mBody, 0, 1, 0, 0, 0);
        self->mFullLife = self->mLifeShown = self->mLife = self->x17a4_;
        self->mGunUp = 0;
        self->mGunDown = 150;
    } else if (self->x2a84_ == 3) {
        fn_7F071314(self, 0, 0);
        fn_7F042C94(&self->mBody, 0, 1, 0, 0, 0);
        self->mFullLife = self->mLifeShown = self->mLife = self->x17ac_;
        self->mGunUp = -350;
        self->mGunDown = -200;
    } else {
        self->x2a79_ = 1;
        self->mWanted = -1;
        fn_7F071314(self, 13, 0);
        fn_7F042C94(&self->mBody, 0, 14, 0, 0, 0);
    }
    if (self->x2a84_ == 3 || self->x2a84_ == 5) {
        fn_7F04272C(&self->x26e0_, 0xB98D6F, 0x1000012);
        fn_7F042B74(&self->x26e0_, &self->mBody, 4);
        fn_7F042B20(&self->x26e0_, &self->mLighting);
        fn_7F04272C(&self->x26b4_, 0x49F170, 0x1000012);
        fn_7F042B20(&self->x26b4_, &self->mLighting);
        fn_7F042B74(&self->x26b4_, &self->mBody, 2);
    }
    if (self->x2a84_ == 5) {
        gGameStatus |= 0x20000000;
    }
    if (self->x2a84_ == 0) {
        fn_7F04272C(&self->x2738_, 0xF3A7B9, 0x1000012);
        self->mEye = &self->x2738_.mObject->mParts[0].mMatrix;
    } else if (self->x2a84_ == 3 || self->x2a84_ == 5) {
        fn_7F04272C(&self->x2738_, 0x85F970, 0x1000012);
        self->mEye = &self->x26e0_.mObject->mParts[0].mMatrix;
    }
    fn_7F042B20(&self->x2738_, &self->mLighting);
    fn_7F042B74(&self->x2738_, &self->mBody, 8);
    ObjectAttach(self->mBody.mObject, self->x2738_.mObject);
    if (self->x2a84_ == 0 || self->x2a84_ == 3) {
        self->mRayGlow = NewRayGlow(0xFF8040);
    }
    self->mWantedYaw = self->mControl.mRotation.y;
    self->mWantedPlace = self->mControl.mPosition;
    fn_7F022FB4(&self->x2b40_, (u32)name, map, 0);
    fn_7F024060(&self->x2b40_, 0);
    self->x2b40_.x40_ = -2;
    RadarAdd(&self->mMark, &self->x2b40_.mPosition, 0x20A, self->mControl.mMapBit);
    fn_7F03C1DC(&self->mMark, 3000.0f, -3000.0f);
    fn_7F041A9C(&self->mMark, self->x2b40_.mRotation.y, 0, 8128.0f, 1);

    if (self->x2a84_ == 0) {
        self->mShots[0] = 0;
        self->mShots[1] = 0;
        self->mAims[0] = 0;
        self->mAims[1] = 0;
    } else {
        self->mShots[0] = gRexKept.mShots[0];
        self->mShots[1] = gRexKept.mShots[1];
        self->mAims[0] = gRexKept.mAims[0];
        self->mAims[1] = gRexKept.mAims[1];
    }
    for (i = 0; i < 3; i++) {
        self->x286c_[i] = kIdentity;
        self->x292c_[i] = kIdentity;
    }
    switch (self->mShots[0]) {      /* those that it has left */
    case 0:
        HANG_MISSILE(self->mMissiles[0], sMissiles[1], self->x286c_[0])
    case 1:
        HANG_MISSILE(self->mMissiles[1], sMissiles[0], self->x286c_[1])
    case 2:
        HANG_MISSILE(self->mMissiles[2], sMissiles[2], self->x286c_[2])
    }
    switch (self->mShots[1]) {
    case 0:
        HANG_MISSILE(self->mMissiles2[0], sMissiles2[1], self->x292c_[0])
    case 1:
        HANG_MISSILE(self->mMissiles2[1], sMissiles2[0], self->x292c_[1])
    case 2:
        HANG_MISSILE(self->mMissiles2[2], sMissiles2[2], self->x292c_[2])
    }
    gRexKept = *self;

    model = ResourceGet(ResourceId(0xFDDB72, 'k'));
    if (model != NULL) {
        shadow = self->mShadow = ObjectNew(model, 0x20, 0);
        ObjectSetShadow(self->mBody.mObject, shadow);
        if (self->mBody.mObject->mShadow == NULL) {
            ObjectFree(shadow);
            self->mShadow = NULL;
        }
    }
    model = ResourceGet(ResourceId(0xDE849B, 'k'));
    if (model != NULL) {
        shadow = self->mHeadShadow = ObjectNew(model, 0x20, 0);
        ObjectSetShadow(self->x2738_.mObject, shadow);
        if (self->x2738_.mObject->mShadow == NULL) {
            ObjectFree(shadow);
            self->mHeadShadow = NULL;
        }
    }
    SituationFlagsClear(0x8000);
}

static void RexInitLifeBar(Rex* self) {
    LifeBar* bar = &self->mLifeBar;

    fn_7F27E314(bar, "MG-REX", 16, 180, 3, self->mFullLife, self->mFullLife, 0, 30, 10);
    fn_7F27E4C4(bar, 2);
    fn_7F27E0C8(bar);
    fn_7F27E638(bar);
}

static void RexInitWalls(Rex* self) {
    s32 from[4], to[4];
    s32 map = MapBit(MapNumber(MapsGrounds(self->mMap)));
    s32 i;

    self->mBoxes = GV_AllocMemory(kRexBoxes * sizeof(RexBox));
    fn_7F0A23D0(self, self->mBoxes);
    from[3] = 1;
    to[3] = 1;
    for (i = 0; i < kRexBoxes; i++) {
        s32* wall;

        from[0] = self->mBoxes[i].mFrom[0];
        from[1] = self->mBoxes[i].mFrom[3];
        from[2] = self->mBoxes[i].mFrom[1];
        to[0] = self->mBoxes[i].mTo[0];
        to[1] = self->mBoxes[i].mTo[3];
        to[2] = self->mBoxes[i].mTo[1];
        wall = fn_7F10C1C8(map, from, to, 0xF3FFF0);
        *wall &= ~0x850;            /* its flags */
        self->mBoxWalls[i] = wall;
    }
    fn_7F0A1CC0(self);
    fn_7F0A1FDC(self);
}

static s32 RexInit(Rex* self, s32 name, s32 map) {
    self->mName = name;
    self->mMap = map;
    RexReadOptions(self);
    RexInitBody(self, name, map);
    if (self->x2a84_ == 0 || self->x2a84_ == 3) {
        RexInitLifeBar(self);
    }
    RexInitWalls(self);
    RexLegsInit(self);
    fn_7F071314(self, 0, 0);
    RexSetTask(self, 0);
    self->x2adc_ = 1;
    self->x2ae0_ = 510;
    self->x2cd4_ = gSnakePosition;
    self->x1b10_ = 2;
    self->x2a7c_ = 0;
    self->x26b0_ = self->mTurnStep;
    self->mHeadFlags = 3;
    lbl_80558E94 = 0;
    lbl_80558E90 = 0;
    gGameStatus &= ~0x10000000;
    return 0;
}

void* NewRex(s32 name, s32 map) {
    Rex* self = ActorNew(6, 0x2000, sizeof(Rex), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)RexSetupUpdate, (ActorFunc)RexSetupEnd);
        if (RexInit(self, name, map) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
