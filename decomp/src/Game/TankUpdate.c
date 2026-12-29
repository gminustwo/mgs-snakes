#include "Engine/Actor.h"
#include "Engine/GameState.h"
#include "Engine/Memory.h"
#include "Engine/Pad.h"
#include "Engine/Script.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Effects.h"
#include "Game/GroundPrints.h"
#include "Game/SmokeStrip.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"
#include "Game/StatusSet.h"
#include "Game/Tank.h"
#include "Game/Walls.h"
#include "Runtime/String.h"
#include "Sound/Playing.h"

/* The tank, second part: its frame and its end (Game/Tank.c makes it). */

enum {                              /* Tank.mState, as far as it is known */
    kTankWaits = 1,
    kTankFights = 2,
    kTankHurt = 4,                  /* the gunner was hit */
    kTankBeaten = 5,
    kTankParked = 6                 /* only stands there, for a scene */
};

#define PI 3.1415927f
#define ABS(x) ((x) < 0 ? -(x) : (x))


void fn_7F249A50(void);                                     /* the usual values again */

static void TurnsToRadians(Tank* self) {
    s32 i, to;

    memcpy(self->mTurnsBefore, self->mTurns, sizeof(self->mTurns));
    for (i = 0; i < 17; i++) {
        to = self->x1b1c_[i];
        if (to >= 0) {
            if (i == 13) {
                self->mTurnsInRadians[to].x = 2.0f * (PI * self->mTurns[i].x) / 4096.0f;
                self->mTurnsInRadians[to].y = 0.0f;
                self->mTurnsInRadians[to].z = 2.0f * (PI * self->mTurns[i].z) / 4096.0f;
                self->mTurnsInRadians[self->x1ba4_].x = 0.0f;
                self->mTurnsInRadians[self->x1ba4_].y = 2.0f * (PI * self->mTurns[i].y) / 4096.0f;
                self->mTurnsInRadians[self->x1ba4_].z = 0.0f;
            } else {
                self->mTurnsInRadians[to].x = 2.0f * (PI * self->mTurns[i].x) / 4096.0f;
                self->mTurnsInRadians[to].y = 2.0f * (PI * self->mTurns[i].y) / 4096.0f;
                self->mTurnsInRadians[to].z = 2.0f * (PI * self->mTurns[i].z) / 4096.0f;
            }
        }
    }
}

static void FindSnakeWay(Tank* self) {
    Vec4 way;

    if (self->mMan != NULL) {
        way = self->mMan->mPlace;
    } else {
        way = self->mControl.mPosition;
    }
    way.x = (way.x - gSnakePosition.x) / 4.0f;
    way.y = (way.y - gSnakePosition.y) / 4.0f;
    way.z = (way.z - gSnakePosition.z) / 4.0f;
    self->mSnakeWay = YawOf(way.x, way.z);
    self->mSnakeWay -= gState->mFacing;
    while (self->mSnakeWay < -0x800) self->mSnakeWay += 0x1000;
    while (self->mSnakeWay > 0x800) self->mSnakeWay -= 0x1000;
}

static Vec4 sLeftDust = {-115.0f, 0.0f, 0.0f, 0.0f};
static Vec4 sRightDust = {125.0f, 0.0f, 0.0f, 0.0f};

#define COUNT_DOWN(timer) \
    if (--(timer) < 0) (timer) = 0

/* flags of a wall */
#define WALL_HURTS 0x10             /* a guess */

void TankUpdate(Tank* self) {
    Vec4 at;
    Vec4 light;
    Angles way;
    Angles turn;
    s32 i, share, life, stamina, force, angle;

    if (self->x1c04_ != NULL) {
        fn_7F1F541C((GroundPrints*)self->x1c04_, &sLeftDust);
    }
    if (self->x1c08_ != NULL) {
        fn_7F1F541C((GroundPrints*)self->x1c08_, &sRightDust);
    }
    fn_7F0B9990(0, 80, 90, 0);
    *(PlaceControl*)&self->mControlBefore = *(PlaceControl*)&self->mControl;
    self->mBodyBefore = self->mBody;
    self->mTurns[10].y = 284;
    fn_7F04291C(&self->mBody);
    self->mControl.mTurn.x += self->mLean.x;
    self->mControl.mTurn.y += self->mLean.y;
    self->mControl.mTurn.z += self->mLean.z;
    fn_7F023170(&self->mControl);
    fn_7F0429C4(&self->mBody);
    if (self->x1bfc_ > 0) {
        self->x1bfc_--;
    } else {
        self->x1c00_ = 1;
    }
    for (i = 0; i < 2; i++) {
        fn_7F04291C(&self->mLeft[i]);
        fn_7F04291C(&self->mRight[i]);
    }
    at = self->mControl.mPosition;
    at.y -= self->mSink;
    turn.x = self->mControl.mRotation.x - self->mLean.x;
    turn.y = self->mControl.mRotation.y - self->mLean.y;
    turn.z = self->mControl.mRotation.z - self->mLean.z;
    TransformMake(&at, &turn);
    for (i = 0; i < 2; i++) {
        fn_7F0429C4(&self->mLeft[i]);
        fn_7F0429C4(&self->mRight[i]);
    }
    LightsAt(&self->mControl.mPosition, &self->mLighting, &self->mBody.mObject->mLights);
    if (!self->mIsFirst) {
        self->mBody.mObject->mFlags &= ~0x3000;
        self->mLeft[0].mObject->mFlags &= ~0x3000;
        self->mRight[0].mObject->mFlags &= ~0x3000;
        self->mLeft[1].mObject->mFlags &= ~0x3000;
        self->mRight[1].mObject->mFlags &= ~0x3000;
    }
    COUNT_DOWN(self->xe84_[0]);
    COUNT_DOWN(self->xe84_[1]);
    COUNT_DOWN(self->xe84_[2]);
    COUNT_DOWN(self->xe84_[3]);
    COUNT_DOWN(self->xe84_[4]);
    COUNT_DOWN(self->mTiltTime);
    COUNT_DOWN(self->xe9c_[0]);
    COUNT_DOWN(self->mLeftTime);
    COUNT_DOWN(self->mRightTime);
    COUNT_DOWN(self->xe9c_[1]);
    COUNT_DOWN(self->xeac_);
    COUNT_DOWN(self->xeb0_);
    COUNT_DOWN(self->xeb4_[0]);
    COUNT_DOWN(self->xeb4_[1]);
    COUNT_DOWN(self->xeb4_[2]);
    COUNT_DOWN(self->xec4_[0]);
    if (self->xde4_ == 1) {
        self->xde8_++;
        self->xdec_ = 0;
    } else if (self->xde4_ == 2 && !(gSnakeStatus & 0x200) && !(gSnakeStatus & 0x400) && !(gSnakeStatus & 0x10000000000LL)) {
        self->xdec_++;
        if (self->xdec_ >= 3) {
            self->xdec_ = 0;
            if (rand() % 4 != 0) {
                SoundPlayVolume(&self->mControl.mPosition, 0x607, self->mVolume);
            }
        }
    } else if (self->xde4_ == 3) {
        self->xdec_ = 0;
    }
    if (gTank->xdf4_ == 0) {
        self->mSnake.x = gSnakePosition.x;
        self->mSnake.y = gSnakePosition.y;
        self->mSnake.z = gSnakePosition.z;
    }
    at.x = (self->mControl.mPosition.x - self->mSnake.x) / 4.0f;
    at.y = (self->mControl.mPosition.y - self->mSnake.y) / 4.0f;
    at.z = (self->mControl.mPosition.z - self->mSnake.z) / 4.0f;
    self->mDistance = 4.0f * SqrtAbs(at.x * at.x + at.y * at.y + at.z * at.z);
    self->mVolume = 31;
    if (self->mDistance <= 8000) {
        self->mVolume += 32;
    } else if (self->mDistance <= 30000) {
        self->mVolume += 32 - (self->mDistance - 8000) * 32 / 22000;
    }
    if (self->mState == kTankWaits && !self->mIsFirst && self->mDistance < self->mWakeDistance) {
        self->mState = kTankFights;
    }
    if (self->x4dc_ == 1) {
        if (self->xd0c_ <= 0) {
            if (self->mState != kTankBeaten) {
                self->mState = kTankBeaten;
                PadOff(0);
                HudWindowFlags |= 0xF;
                if (self->x1c20_ == 0) {
                    self->xec4_[0] = 30;
                    fn_7F1F3158(0, 0, 0, 0, 1, 0, 30, -1, &lbl_7F493220);
                } else {
                    self->xec4_[0] = 0;
                }
            }
        } else {
            self->mState = kTankHurt;
            self->xe84_[3] = self->xc74_;
            if (self->x1c18_ <= 0) {
                self->mMan = NewTankGunner(self);
                fn_7F042C94(&self->mMan->mBody, 0, 2, 0, 0, 40);
                self->x1c18_ = 0;
                self->xe68_ = 0;
                fn_7F22DA88(self->x1c14_, 0x40000000);
            } else {
                self->x1c18_--;
            }
        }
    }
    if (self->xd0c_ <= 0 && self->mState == kTankBeaten && self->xec4_[0] <= 0) {
        ActorEnd(self);
        return;
    }
    if (self->xe84_[3] <= 0 && self->mState == kTankHurt && self->mMan == NULL && self->xdf4_ == 0) {
        if (self->xc54_ == 0) {
            self->mState = kTankFights;
        } else {
            self->mState = 7;
        }
        self->xe9c_[1] = self->xd1c_;
    }
    if (self->mState != kTankWaits && self->mState != kTankParked) {
        life = self->mLife;
        share = life * 1024 / (self->xc70_ * self->xc6c_);
        if (share < 0) {
            share = 0;
        }
        if (life < 0) {
            life = 0;
        }
        if (self->mBar.mLife != life) {
            self->mBar.mLife = life;
        }
        self->mLifeShare = share;
        stamina = self->mStamina;
        if (stamina < 0) {
            stamina = 0;
        }
        if (self->mBar.mStamina != stamina) {
            self->mBar.mStamina = stamina;
        }
    }
    memset(&self->mLean, 0, sizeof(Angles));
    self->mSink = 0;
    TankCannonUpdate(self);
    TankGunUpdate(self);
    TankDrive(self);
    TankStandOnGround(self);
    TankLean(self);
    TankRecoil(self);
    self->mControl.mPosition.y += self->mSink;
    TankTargetsUpdate(self);
    TankTracksUpdate(self);
    TankWallsUpdate(self);
    TankHatchUpdate(self);
    TankFloorsMove(self);
    if (self->xdf4_ == 1) {
        self->xdf4_ = 0;
    }
    self->xde4_ = 0;
    self->mMoveBefore = self->mMove;
    self->mIsFirst = 0;
    if (self->mState == kTankParked) {
        self->mControl.mHeight = 1500.0f;
        self->mControl.mTurn.z = 196;
        TurnsToRadians(self);
        return;
    }
    if (self->xeb4_[2] <= 0) {
        TargetAdd(&self->mTargets[3].mTarget);
        TargetAdd(&self->mTargets[2].mTarget);
        TargetAdd(&self->mTargets[6].mTarget);
        self->mTargets[3].mDamage.mForce = self->xc9c_;
        self->mTargets[2].mDamage.mForce = self->xc9c_;
    }
    if (self->mSpeed == 0 && self->mTurn == 0) {
        force = 0;
        TargetSetKind(&self->mTargets[5].mTarget, 1);
        TargetSetKind(&self->mTargets[4].mTarget, 1);
        self->mTargets[0].mDamage.mForce = 0;
        self->mTargets[1].mDamage.mForce = 0;
        *(s32*)self->mWalls[0][1] &= ~WALL_HURTS;
        *(s32*)self->mWalls[0][3] &= ~WALL_HURTS;
        *(s32*)self->mWalls[0][0] &= ~WALL_HURTS;
        *(s32*)self->mWalls[0][2] &= ~WALL_HURTS;
    } else {
        force = self->mForce + self->mForceOf * self->mSpeed / self->mForcePart;
        TargetSetKind(&self->mTargets[5].mTarget, 0x203E0);
        TargetSetKind(&self->mTargets[4].mTarget, 0x203E0);
        self->mTargets[0].mDamage.mForce = force;
        self->mTargets[1].mDamage.mForce = force;
        *(s32*)self->mWalls[0][1] |= WALL_HURTS;
        *(s32*)self->mWalls[0][3] |= WALL_HURTS;
        *(s32*)self->mWalls[0][0] |= WALL_HURTS;
        *(s32*)self->mWalls[0][2] |= WALL_HURTS;
    }
    at.x = self->mParts[12]->mMatrix.mRow[3].x;
    at.y = self->mParts[12]->mMatrix.mRow[3].y;
    at.z = self->mParts[12]->mMatrix.mRow[3].z;
    at.y -= 200.0f;
    TargetSetPlace(&self->mTouch.mTarget, &at, gCurrentMap);
    if (self->xeb4_[2] <= 0 && force > 0) {
        way = self->mControl.mTurn;
        while (way.y < -0x800) way.y += 0x1000;
        while (way.y > 0x800) way.y -= 0x1000;
        /* nothing uses the angle */
        angle = ABS(way.y - YawOf(self->mVelocity.x, self->mVelocity.z));
    }
    if (self->xe84_[3] > 0 && self->xe84_[3] % 16 == 0) {
        TransformSet(&self->mParts[10]->mMatrix);
        at = lbl_7F493220;
        at.y -= 500.0f;
        fn_7F21DAD0(&self->mParts[10]->mMatrix, &at, 16, 1000.0f, 10.0f);
    }
    FindSnakeWay(self);
    if (self->mDistance <= self->mThrowDistance) {
        fn_7F249A20(self->x1bd8_, self->x1bec_, self->x1bf0_);
    } else {
        fn_7F249A50();
    }
    TurnsToRadians(self);
}

void TankEnd(Tank* self) {
    s32 values[5];
    ScriptArgs args;
    s32 i;

    fn_7F27E1C0(&self->mBar);
    fn_7F249A50();
    lbl_8057F958 = NULL;
    lbl_8057F95C = NULL;
    TargetEnd(&self->mTouch.mTarget);
    if (self->mMan != NULL) {
        ActorEnd(self->mMan);
    }
    if (self->x1c04_ != NULL) {
        ActorEnd(self->x1c04_);
    }
    if (self->x1c08_ != NULL) {
        ActorEnd(self->x1c08_);
    }
    if (self->x1c14_ != NULL) {
        ActorEnd(self->x1c14_);
    }
    if (self->mScriptEnd >= 0) {
        values[0] = self->mSpeedLimit / 10 * 30 / 100 * 60 / 1000 * 60;     /* kilometers an hour (a guess) */
        values[1] = self->mPower * 30;
        values[2] = self->xd0c_;
        values[3] = self->mLife;
        values[4] = self->xd18_;
        args.mValues = values;
        args.mCount = 5;
        ScriptCall(self->mScriptEnd, &args);
    }
    for (i = 0; i < 4; i++) {
        fn_7F10C3F0(self->mWalls[0][i]);
        fn_7F10C3F0(self->mWalls[1][i]);
        fn_7F10C3F0(self->mWalls[2][i]);
        fn_7F10C3F0(self->mWalls[4][i]);
        fn_7F10C3F0(self->mWalls[3][i]);
    }
    for (i = 0; i < 2; i++) {
        fn_7F10D51C(self->mFloors[0][i]);
        fn_7F10D51C(self->mFloors[1][i]);
        fn_7F10D51C(self->mFloors[2][i]);
        fn_7F10D51C(self->mFloors[3][i]);
        fn_7F10D51C(self->mFloors[4][i]);
        fn_7F10D51C(self->mFloorsBefore[0][i]);
        fn_7F10D51C(self->mFloorsBefore[1][i]);
        fn_7F10D51C(self->mFloorsBefore[2][i]);
        fn_7F10D51C(self->mFloorsBefore[3][i]);
        fn_7F10D51C(self->mFloorsBefore[4][i]);
    }
    for (i = 0; i < 13; i++) {
        fn_7F10D51C(self->x1030_[i]);
    }
    for (i = 0; i < 14; i++) {
        fn_7F10D51C(self->x1064_[i]);
    }
    fn_7F042AAC(&self->mBody);
    for (i = 0; i < 2; i++) {
        fn_7F042AAC(&self->mLeft[i]);
        fn_7F042AAC(&self->mRight[i]);
    }
    if (self->mEngineSound) {
        fn_80051688(self->mEngineSound, 7, 0, 0);
    }
    if (self->mDriveSound) {
        fn_80051688(self->mDriveSound, 7, 0, 0);
    }
    if (self->xe7c_) {
        fn_80051688(self->xe7c_, 7, 0, 0);
    }
    if (self->mTrackSound) {
        fn_80051688(self->mTrackSound, 7, 0, 0);
    }
    TargetEnd(&self->mTargets[6].mTarget);
    TargetEnd(&self->mTargets[4].mTarget);
    TargetEnd(&self->mTargets[5].mTarget);
    if (self->xde0_ != NULL) {
        ActorEnd(self->xde0_);
    }
    fn_7F023E10(&self->mControl);
    gTank = NULL;
    lbl_8055770C = NULL;
    if (self->x1bb4_ != NULL) {
        GV_FreeMemory(self->x1bb4_);
    }
    if (self->x1bb8_ != NULL) {
        GV_FreeMemory(self->x1bb8_);
    }
    if (self->mState == kTankBeaten && self->mScriptBeaten >= 0) {
        args.mCount = 0;
        args.mValues = NULL;
        ScriptCall(self->mScriptBeaten, &args);
    }
}
