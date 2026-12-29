#include "Engine/Ease.h"
#include "Engine/GameState.h"
#include "Engine/Math.h"
#include "Engine/System.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Effects.h"
#include "Game/Ground.h"
#include "Game/Motion.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"
#include "Game/Tower.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* What a guard of the tower does, by the orders that TowerGuardThink.c gives him every frame; see Game/AmbusherActs.c. */

enum {                              /* GuardActs.mOrders, guesses */
    kOrderAimWalking = 0x10000,     /* the other of the two ways to aim */
    kOrderAim = 0x30000,
    kOrderShoot = 0x40000,
    kOrderSpray = 0x80000,
    kOrderKick = 0x200000
};

enum {                              /* TowerDoes.mMotion */
    kMotionStands = 0,
    kMotionWalks = 1,
    kMotionAims = 63,
    kMotionRuns = 105
};

enum { kFullTurn = 0xFFF, kTooHigh = 2000, kFelt = 500, kSomethingBetween = 0x7FFFFFFF };

static s16 sKicks[2] = {88, 89};
static Vec4 sMuzzle = {17.26f, -470.23f, 68.968f, 0.0f};    /* seen from his hand (part 6) */
static Vec4 sBarrel = {17.26f, -528.25f, 68.968f, 0.0f};
static f32 sStepTime = 8.0f;
static Vec4 sKickPush = {0.0f, -100.0f, 100.0f, 0.0f};
static Vec4 sKickSize = {500.0f, 500.0f, 500.0f, 0.0f};
Vec4 gTowerNowhere = {30000.0f, 30000.0f, 30000.0f, 0.0f};
s32 gTowerLookLength = 4000;

static void TowerGuardStands(GuardActs* acts, s32 time);
static void TowerGuardWalk(GuardActs* acts, s32 time);
static void TowerGuardAims(GuardActs* acts, s32 time);
static void TowerGuardShoots(GuardActs* acts, s32 time);
static void TowerGuardSprays(GuardActs* acts, s32 time);
static void TowerGuardKicks(GuardActs* acts, s32 time);
static void TowerGuardMark(TowerGuard* self);
static void TowerGuardRunActs(TowerGuard* self);
static s32 TowerGuardAttack(TowerGuard* self, s32 motion);
static void TowerGuardFire(TowerGuard* self, s32 r4, Vec4* to);
static void TowerGuardSetMotion(TowerGuard* self, s32 motion, s32 frames);

static void TowerGuardHear(TowerGuard* self) {
    self->x1c9c_[6] = 0;
}

static void TowerGuardNotice(TowerGuard* self) {
    switch (self->mSees) {
    case 0:
        if (self->mAlarm != 255 || !(gSnakeStatus & 2) || self->mLookLength == 0) {
            self->mAlarm -= 4;
            self->x1c94_ = 0;
        }
        break;
    case 1:
        self->mAlarm -= 1;
        self->x1c94_ = 1;
        break;
    case 2:
        self->mAlarm += 1;
        self->x1c94_ = 2;
        break;
    }
    if (self->mAlarm < 0) {
        self->mAlarm = 0;
    } else if (self->mAlarm > 255) {
        self->mAlarm = 255;
    }
}

static void TowerGuardLook(TowerGuard* self) {
    Vec4 to;
    Vec4 from;
    Vec4 flat;
    Vec4 way;
    f32 height;
    s32 above;

    from = self->mBody.mObject->mParts[12].mMatrix.mRow[3];
    to = lbl_80580A90;
    VecSubtract(&to, &from, &way);
    flat = way;
    flat.y = 0.0f;
    self->mSnakeYaw = VecYaw(&way);
    self->mSnakeDistance = VecLength(&flat);
    height = to.y - from.y;
    if (height < 0.0f) {
        height = -height;
    }
    above = height;
    self->mSnakeAt = to;
    self->mSnakePitch = VecPitch(&way);
    to.y += 500.0f;
    if (fn_7F10B744(self->mControl.mMap, &to, &self->mControl.mPosition, 15, 0x40, 0)) {
        self->mSnakeDistance = kSomethingBetween;
    }
    /* They take turns to look */
    if (self->mNumber == gTower.mFrames % gTower.mCount) {
        if (self->mSnakeDistance > gTowerLookLength + 2000 || above > kTooHigh) {
            self->mSees = 0;
        } else if (self->mSnakeDistance < kFelt || AngleBetween(self->mLookYaw, self->mSnakeYaw) < self->mLookWidth) {
            if (fn_7F10B744(self->mControl.mMap, &gSnakePosition, &self->mControl.mPosition, 15, 0x40, 0)) {
                self->mSees = 0;
            } else if (self->mSnakeDistance > self->mLookLength) {
                self->mSees = 1;
            } else {
                self->mSees = 2;
            }
        } else {
            self->mSees = 0;
        }
    }
}

void TowerGuardAct(TowerGuard* self) {
    TowerGuardMark(self);
    TowerGuardLook(self);
    TowerGuardHear(self);
    TowerGuardNotice(self);
    TowerGuardThink(self);
    TowerGuardRunActs(self);
}

static void TowerGuardMark(TowerGuard* self) {
    if (self->mIsShown) {
        fn_7F041A9C(&self->mMark, self->mLookYaw, self->mLookWidth, self->mLookLength, 1);
    }
}

/* As he was when his actor was made */
static void TowerGuardReset(TowerGuard* self) {
    self->mControl.mPosition.x = 30000.0f;
    self->mControl.mPosition.y = 30000.0f;
    self->mControl.mPosition.z = 30000.0f;
    self->mIsShown = 0;
    self->x1c7e_ = 1;
    self->mThink = 0;
    self->mThinkNow = 0;
    self->mThinkStep = 1;
    self->mThinkTime = 0;
    self->x1c34_ = self->mPointCount - 1;
    self->mGoalPlace = self->mStartPlace;
    self->mGoal = self->mStart;
    self->mGoalMap = self->mStartMap;
    self->mAlarm = 0;
    self->mLookYaw = 0;
    self->mLookWidth = 0x200;
    self->mLookLength = gTowerLookLength;
    self->x1c44_ = 0;
    self->x1c38_ = 1;
    self->x1d90_ = 0;
    self->mWayPoint = self->mStart;
    self->mWayGoal = self->mWayPlace = self->mStartPlace;
}

static void TowerGuardHoldAim(TowerGuard* self) {
    self->mActs.mFlags |= 0x100;
}

s32 TowerGuardIsReady(GuardActs* acts) {
    if (acts->mOrders & kOrderAim) {
        GuardSetFunc(acts, TowerGuardAims);
        return 1;
    }
    return 0;
}

static void TowerGuardStands(GuardActs* acts, s32 time) {
    TowerGuard* self = acts->mActor;
    s16 goal;

    if (acts->x1128_ >= 0) {
        return;
    }
    self->mLookLength = gTowerLookLength;
    if (time == 0) {
        TowerGuardSetMotion(self, kMotionStands, 40);
    }
    if (acts->mCheck(acts)) {
        return;
    }
    if (acts->mObey(acts)) {
        return;
    }
    goal = self->mActs.mWantedYaw;
    if (goal >= 0) {
        if (AngleBetween(self->mControl.mRotation.y, goal) < 0x100) {
            if (self->x1c38_ & 1) {
                TowerGuardSetMotion(self, kMotionRuns, 40);
            } else {
                TowerGuardSetMotion(self, kMotionWalks, 40);
            }
            GuardSetFunc(&self->mActs, TowerGuardWalk);
        } else {
            self->mControl.mTurn.y = self->mActs.mWantedYaw;
        }
    }
    self->mLookYaw = self->mControl.mRotation.y;
}

static void TowerGuardWalk(GuardActs* acts, s32 time) {
    s32 goal;
    s32 wall;
    s32 other;
    TowerGuard* self = acts->mActor;
    s32 away;
    s32 motion;
    s32 count;
    Vec4* walls;
    f32 speed;

    self->mLookLength = gTowerLookLength;
    if (acts->mCheck(acts)) {
        return;
    }
    if (acts->mObey(acts)) {
        return;
    }
    walls = self->mControl.mToWalls;
    motion = self->mDoing.mMotion;
    wall = -1;
    goal = self->mActs.mWantedYaw;
    if ((self->x1c38_ & 1) && motion != kMotionRuns) {
        TowerGuardSetMotion(self, kMotionRuns, 40);
    }
    if (goal >= 0) {
        count = self->mControl.mWallCount;
        if (count > 0) {
            wall = VecYaw(walls);
            if (count > 1) {
                other = VecYaw(&self->mControl.mToWalls[1]);
                away = AngleBetween(goal, wall);
                if (AngleBetween(goal, other) < away) {
                    wall = other;
                }
            }
        }
    }
    if (goal < 0) {
        GuardSetFunc(&self->mActs, TowerGuardStands);
        return;
    }
    switch (AngleSide(goal, wall)) {
    case 1:
        goal = (wall - 0x400) & kFullTurn;
        break;
    case 2:
        goal = (wall + 0x400) & kFullTurn;
        break;
    }
    if (self->mBody.mObject->x60_ == 0) {
        self->mControl.mTurn.y = self->mControl.mRotation.y = goal;
    } else {
        self->mControl.mTurn.y = goal;
    }
    speed = 0.0f;
    if (motion == kMotionWalks) {
        speed = 50.0f;
    } else if (motion == kMotionRuns) {
        if (self->mNumber % 2) {
            speed = 130.0f;
        } else {
            speed = 110.0f;
        }
    }
    speed /= sStepTime;
    self->mControl.mStep.x = speed * AngleSin(goal) / 4096.0f;
    self->mControl.mStep.z = speed * AngleCos(goal) / 4096.0f;
    self->mLookYaw = self->mControl.mRotation.y;
}

static void TowerGuardAims(GuardActs* acts, s32 time) {
    TowerGuard* self = acts->mActor;
    s32 orders;
    s32 away;

    orders = acts->mOrders;
    self->mLookLength = gTowerLookLength;
    if (time == 0) {
        if (orders & kOrderAimWalking) {
            TowerGuardSetMotion(self, kMotionAims, 40);
        } else {
            TowerGuardSetMotion(self, kMotionAims, 40);
        }
    }
    TowerGuardHoldAim(self);
    if (acts->mCheck(acts)) {
        return;
    }
    if (!(orders & kOrderAim)) {
        GuardSetFunc(acts, TowerGuardStands);
        return;
    }
    if (!fn_7F0F1DD0(self->mSnakeYaw)) {
        if (orders & kOrderShoot) {
            GuardSetFuncStop(acts, TowerGuardShoots);
            return;
        }
        if (orders & kOrderSpray) {
            GuardSetFuncStop(acts, TowerGuardSprays);
            return;
        }
    }
    if (orders & kOrderKick) {
        GuardSetFuncStop(acts, TowerGuardKicks);
        return;
    }
    self->x1d94_ = 1;
    self->mAimYaw = self->mSnakeYaw;
    self->mAimAt = self->mSnakeAt;
    self->mAimPitch = self->mSnakePitch;
    away = AngleBetween(self->mControl.mRotation.y, self->mAimYaw);
    if (away > 50 || away < -50) {
        self->mControl.mTurn.y = EaseAngleBy4(self->mControl.mTurn.y, self->mAimYaw);
    }
    self->mLookYaw = self->mControl.mRotation.y;
}

/* The second guard stops following Snake half of the time. */
static void TowerGuardShoots(GuardActs* acts, s32 time) {
    TowerGuard* self = acts->mActor;
    s32 away;

    self->mLookLength = gTowerLookLength;
    if (time == 0) {
        if (acts->mOrders & kOrderAimWalking) {
            TowerGuardSetMotion(self, kMotionAims, 0);
        } else {
            TowerGuardSetMotion(self, kMotionAims, 0);
        }
        TowerGuardFire(self, 0, &self->mSnakeAt);
    }
    TowerGuardHoldAim(self);
    if (self->mNumber != 1 || !(gFrames & 0x200)) {
        self->mAimYaw = self->mSnakeYaw;
        self->mAimAt = self->mSnakeAt;
        self->mAimPitch = self->mSnakePitch;
    }
    away = AngleBetween(self->mControl.mRotation.y, self->mAimYaw);
    if (away > 0x2D8 || away < -0x2D8) {
        self->mControl.mTurn.y = EaseAngleBy4(self->mControl.mTurn.y, self->mAimYaw);
    }
    if (acts->mCheck(acts)) {
        return;
    }
    GuardSetFuncStop(acts, TowerGuardAims);
}

/* He turns to and fro while he shoots. */
static void TowerGuardSprays(GuardActs* acts, s32 time) {
    TowerGuard* self = acts->mActor;
    s32 away;

    self->mLookLength = gTowerLookLength;
    if (time == 2 || time == 14) {
        self->mControl.mRotation.y -= 0x100;
        self->mControl.mRotation.y &= kFullTurn;
    }
    if (time == 6 || time == 10) {
        self->mControl.mRotation.y += 0x100;
        self->mControl.mRotation.y &= kFullTurn;
    }
    if (time == 4 || time == 8 || time == 12) {
        Vec4 at;

        TowerGuardSetMotion(self, kMotionAims, 0);
        MatrixReadPlace(self->mWork.mAim.mMatrix, &at);
        TowerGuardFire(self, 0, &at);
    }
    TowerGuardHoldAim(self);
    if (acts->mCheck(acts)) {
        return;
    }
    if (self->mNumber != 1 || !(gFrames & 0x200)) {
        self->x1d94_ = 1;
        self->mAimYaw = self->mSnakeYaw;
        self->mAimAt = self->mSnakeAt;
        self->mAimPitch = self->mSnakePitch;
    }
    away = AngleBetween(self->mControl.mRotation.y, self->mAimYaw);
    if (away > 0x2D8 || away < -0x2D8) {
        self->mControl.mTurn.y = EaseAngleBy4(self->mControl.mTurn.y, self->mAimYaw);
    }
    if (self->mBody.mMotion->mLayers->mFlags & 4) {
        GuardSetFunc(&self->mActs, TowerGuardAims);
    }
}

static void TowerGuardKicks(GuardActs* acts, s32 time) {
    TowerGuard* self = acts->mActor;

    self->mLookLength = gTowerLookLength;
    if (time == 0) {
        s32 which = rand();

        TowerGuardSetMotion(self, sKicks[which & 1], 40);
    }
    if (time == 6) {
        /* The game's mistake: mMotion is the motion here, not its index as in Game/AmbusherActs.c, so this reads far behind sKicks. */
        TowerGuardAttack(self, sKicks[self->mDoing.mMotion]);
    }
    self->mControl.mTurn.y = self->mSnakeYaw;
    if (acts->mCheck(acts)) {
        return;
    }
    if (self->mBody.mMotion->mLayers->mFlags & 4) {
        fn_7F110AA0(self->mBody.mMotion, 1);
        GuardSetFunc(&self->mActs, TowerGuardAims);
    }
}

/* isGone 0: he goes first. Then, once the squad says so, he comes as somebody new. */
void TowerGuardReturn(TowerGuard* self, s32 isGone) {
    Control* control = &self->mControl;

    self->mDoes |= 0x40;
    if (!isGone) {
        self->mIsShown = 0;
        control->mPosition = gTowerNowhere;
        gTower.mSlots[self->mNumber].mState = kSlotOut;
    }
    if (gTower.mSlots[self->mNumber].mState != kSlotLives) {
        return;
    }
    TowerGuardReset(self);
    fn_7F0E98DC(&self->mActs.mHits, self->mLifeFull, self->mFaintFull, self->x1c79_);
    fn_7F023E10(control);
    fn_7F022FB4(control, control->mName, 0, 0);
    control->x38_[0] = 750.0f;
    control->mHeight = 1049.0f;
    fn_7F023F7C(control, 1200, 450, 500);
    fn_7F023FEC(control);
    fn_7F024034(control);
    fn_7F023FDC(control);
    fn_7F023FCC(control);
    control->x9c_ |= 0x20;
    control->mFlags |= 4;
    control->xb4_ |= 0x2000000;
    fn_7F024060(control, 4);
    fn_7F042C2C(&self->mBody, 2, 0x1A8B3, 0x20000);
    fn_7F042B6C(&self->mBody, &control->mStep);
    fn_7F042C94(&self->mBody, 0, 0, 0, 0xFFFFF, 40);
    fn_7F023E5C(control, &self->mBody);
    fn_7F0E986C(&self->mWork);
    GuardSetFunc(&self->mActs, TowerGuardStands);
}

static void TowerGuardRunActs(TowerGuard* self) {
    GuardWork* work = &self->mWork;

    self->x1c54_ = 0;
    self->x1c50_ = 0;
    self->mLookLength = 0;
    self->x1d88_ = 0;
    fn_7F0E82D0(work);
    GuardActsRun(&self->mActs);
    fn_7F0E8418(work);
    fn_7F0E8234(work);
    if (self->mActs.xf0c_ & 3) {
        self->mActs.xf0c_ &= ~1;
        self->mActs.xf0c_ &= ~2;
    }
    if (self->x1c6c_ > 0) {
        self->x1c6c_--;
    }
}

static void TowerGuardFire(TowerGuard* self, s32 r4, Vec4* to) {
    Matrix* hand = &self->mBody.mObject->mParts[6].mMatrix;
    Matrix gun = *hand;
    Vec4 from;
    Vec4 back;
    Vec4 way;
    Angles angles;

    TransformSet(hand);
    TransformPoints(&sMuzzle, &from, 1);
    TransformPoints(&sBarrel, &back, 1);
    if (to != NULL) {
        PSVEC4Subtract(&from, &back, &way);
        fn_7F174234(&way, &angles);
        TransformMake(&from, &angles);
        TransformGet2(&gun);
    } else {
        fn_7F173EC4(&from, &gun);
    }
    TransformSet(&gun);
    angles.x = fn_7F173B8C(8);
    angles.y = fn_7F173B8C(32);
    angles.z = fn_7F173B8C(32);
    TransformTurn(&angles);
    TransformGet2(&gun);
    fn_7F27727C(&gun, 0x2603, 1, 25, self->mShotSpread, 20000, 500, 15);
    SoundPlayAt(0x2D, &self->mControl.mPosition, 1);
    fn_7F26ED88(hand, &self->mBody, &self->mControl.mPosition);
    fn_7F2615E8(hand, 0, 0);
}

static s32 TowerGuardAttack(TowerGuard* self, s32 motion) {
    Vec4* size = &sKickSize;
    Vec4* push = &sKickPush;
    Target* target = &self->mKnife;
    TargetDamage* damage = &self->mKnifeDamage;
    s32 part = 15;
    u64 kind = 1ULL << 32;
    Vec4 way;

    switch (motion) {
    case 0x55:
        part = 14;
        break;
    case 0x84:
    case 0x85:
    case 0x86:
    case 0x87:
    case 0x177:
        kind = 1ULL << 54;
        push = &lbl_7F493220;
        part = 0;
        break;
    case 0x56:
        part = 16;
        break;
    case 0x57:
        part = 20;
        break;
    case 0x58:
        part = 6;
        break;
    case 0x59:
        part = 10;
        break;
    case 0x4E:
        part = 16;
        break;
    case 0xFA:
        part = 10;
        break;
    case 0xF7:
        part = 16;
        break;
    }
    TargetInit(target, kTargetAttacks, 0, 1, size, &lbl_7F493220);
    TargetSetKind(target, kind | 1ULL << 60);
    TargetSetMatrixPlace(target, &self->mBody.mObject->mParts[part].mMatrix, gCurrentMap);
    TransformMake(&self->mControl.mPosition, &self->mControl.mRotation);
    TransformDirections(push, &way, 1);
    TargetSetDamage(target, damage, 0, 255, 0, 5, &way);
    TargetAdd(target);
    return 0;
}

static void TowerGuardSetMotion(TowerGuard* self, s32 motion, s32 frames) {
    self->mDoing.mMotion = motion;
    fn_7F0EAC3C(&self->mActs, 0, motion, 0, 0xFFFFFF, frames);
}
