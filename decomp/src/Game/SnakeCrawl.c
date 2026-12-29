#include "Engine/Ease.h"
#include "Engine/GameState.h"
#include "Engine/NameHash.h"
#include "Engine/Prim.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Ground.h"
#include "Game/LimbSnow.h"
#include "Game/PadVibration.h"
#include "Game/QuickChange.h"
#include "Game/Snake.h"
#include "Game/SnakeActor.h"
#include "Game/SnakeLook.h"
#include "Game/SnakeOrder.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"
#include "Game/Torture.h"
#include "Game/Walls.h"
#include "Sdk/MTX.h"

/* Snake rolls, squats, lies down, crawls and gets up: things he does by himself (SnakeActor.mAct). A piece of the same source file as
 * Game/SnakeStand.c before it and Game/SnakeLean.c behind it. */

enum {                                              /* places in SnakeActor.mMotions, by where they are used here */
    kMotionSquat = 12,
    kMotionLie = 13,
    kMotionCrawl = 14,
    kMotionCrawlBack = 15,
    kMotionCrawlFast = 16,
    kMotionLieDown = 53,
    kMotionGetUp = 54,
    kMotionLieDownLow = 55,                         /* under something low */
    kMotionGetUpLow = 56,
    kMotionSquatFront = 57,                         /* from lying: forward, */
    kMotionSquatBack = 58                           /* and backward */
};

enum {                                              /* places in SnakeActor.x410_: the roll */
    kRollStarts = 0,
    kRollLies = 2,                                  /* he stays down, */
    kRollStands = 3,                                /* or gets up again */
    kRollFalls = 5                                  /* it ends over an edge (a guess) */
};

enum { kPartHead = 12 };
enum { kGroundSlides = 0x8000 };                    /* Control.mGroundKinds: he lies there after a roll (a guess) */

#define kStatusEyes 1                               /* he looks through his own eyes */

/* fn_7F297C04, fn_7F297F08 */
#define NO_ROOM(found) (((found) & 4) || ((found) & 3) == 3)

#define MOTION_IS_OVER(self) ((self)->mBody.mMotion->mLayers[0].mFlags & 4)

#define SNOW_FALLS_OFF(pieces, maxFrames, time, kind)                                                                           \
    NewLimbSnow(0, 0xF6D542, 0, 0x20, pieces, 0x20, 0x50505037, 0x40404030, 10.0f, 10.0f, 30, maxFrames, time, kind)

#define VIBRATE(first, second)                                                                                                  \
    NewPadVibration(first, 1);                                                                                                  \
    NewPadVibration(second, 2)

#define TURN_TO_ROOM(self)                                                                                                      \
    yaw = fn_7F297C78(self);                                                                                                    \
    if (yaw != 1) {                                 /* the game's mistake: it returns -1 when there is none */                  \
        (self)->mControl.mTurn.y = yaw;                                                                                         \
        (self)->mControl.x30_ = 8;                                                                                              \
    }

#define ROLL_ENDS(self)                                                                                                         \
    if (!SnakeSharedHas(HAS_WINTER_SUIT) && (self)->xa90_ == 0 && ((self)->mControl.mOnGround & 1)) {                                  \
        if ((self)->mFallFrom - (self)->mControl.mGround > 3000.0f) {                                                           \
            VIBRATE(sHardLanding1, sHardLanding2);                                                                                \
        } else {                                                                                                                \
            NewPadVibrationTimed(NameHash("rai_tumble_end"), 0);                                                                \
        }                                                                                                                       \
        (self)->xa90_ = 1;                                                                                                      \
    }

/* PadVibration tables for the two motors: he comes down from high above. */
static u8 sHardLanding1[] = { 0x7F, 0x02, 0x00, 0x00 };
static u8 sHardLanding2[] = { 0x40, 0x06, 0x1C, 0x14, 0x40, 0x06, 0x00, 0x00 };


/* What he hits by rolling into it. */
static void RollHits(Target* attack, Target* target, void* data) {
    if (target->mFlags & 0x120) {
        TargetForgetKind(attack, target);
        attack->mHit &= ~1;
    }
}

/* He rolls. xa70_: 0: on the way, 1: stays down, 2: gets up, 3, 4: over an edge. */
void SnakeRollAct(SnakeActor* self, s32 time) {
    s32 found;
    s32 yaw;

    if (time == 0) {
        SnakeEyesOff(self);
        SnakeSetPose(self, 0);
        SnakeStopTurning(self);
        SnakeSetMotion(self, lbl_80580B64->x410_[kRollStarts], 0, 6);
        self->xa80_ = 0;
        self->mFallFrom = self->mControl.mGround;
        self->mControl.mStep.y = 0.0f;
        self->xa90_ = 0;
        gItemsBarred2 |= 0x8000000;
    }
    SnakeSharedSet(0x10080000000000LL);
    SnakeOwnSet(0x1000322);
    self->mControl.mBoxOffset = NULL;
    if (self->xa4c_ < 0x18) {
        Vec4 way;
        Target* blow = &self->mBlow;

        TargetInit(blow, 0x5010001, gTextureSet, 2, &lbl_7F493220, &lbl_7F493220);
        TargetSetLine(blow, &self->x500_, &self->mControl.mPosition, gTextureSet);
        TargetSetKind(blow, 0x200000000LL);
        PSVEC4Subtract(&self->mControl.mPosition, &self->x500_, &way);
        TargetSetDamage(blow, &self->mBlowDamage, 3, 0xFF, 2, 0, &way);
        TargetSetFunc(blow, RollHits, self);
        TargetAdd(blow);
    }
    if (SnakeSharedHas(HAS_WINTER_SUIT)) {
        found = fn_7F297F08(self, 248.0f, 900.0f, 1090.0f, 1999.0f);
    } else if ((self->mControl.mOnGround & 1) || self->mControl.x38_[1] - self->mControl.mGround < 500.0f) {
        if (self->xa70_ == 0 || self->xa70_ == 2) {
            found = fn_7F297F08(self, 748.0f, 950.0f, 1040.0f, 1999.0f);
        } else {
            found = fn_7F297F08(self, 248.0f, 950.0f, 1040.0f, 1999.0f);
        }
    } else {
        found = 0;
    }
    switch (self->xa70_) {
        case 0:
            if (!SnakeSharedHas(HAS_WINTER_SUIT)) {
                SnakeOwnSet(0x200000);
                if (!(self->mControl.mOnGround & 1)) {
                    SnakeOwnSet(0x100000);
                } else if (self->mControl.mGround - self->mFallFrom > 250.0f) {
                    SnakeOwnSet(0x100000);
                }
                self->mControl.mStep.y = EaseFBy(self->mControl.mStep.y, -96.0f, 64.0f);
                if (AbsF(lbl_805809BC) > 0.1f) {
                    Vec4 way;

                    self->mControl.mStep.y += lbl_805809BC;
                    way.x = self->mBody.mMotion->mStep.x;
                    way.z = self->mBody.mMotion->mStep.z;
                    way.y = 0.0f;
                    VecSetLength(&way, &way, 0.0f, 12.0f * lbl_805809BC);
                    self->mControl.mStep.x += way.x;
                    self->mControl.mStep.z += way.z;
                }
                fn_7F02407C(&self->mControl, 748.0f + self->mFallFrom - self->mControl.x38_[1]);
            }
            fn_7F29800C(self, 800.0f);
            if (found & 1) {
                self->xa80_ |= 2;
            }
            if (self->xa80_ & 2) {
                SnakeOwnSet(0x2040000);
            }
            if (self->mControl.x30_ == 0 && NO_ROOM(found)) {
                self->xa80_ |= 1;
            }
            if (SnakeFramePassed(self, 1) && SnakeSharedHas(HAS_WINTER_SUIT)) {
                s16 stage = gState->x15b0_;

                if (IS_SNOWY(stage)) {
                    s16 pieces = 0;

                    if (fn_7F2A528C((ControlZones*)&self->mControl) == 1 && !(gState->x15b0_ == 2 && fn_7F03C214(&self->mControl, 0x1D52BA))
                        && !fn_7F03C214(&self->mControl, 0x3EEBF9)) {
                        pieces = 7;
                    } else if (self->x30_ > 0) {
                        pieces = 2;
                    }
                    if (pieces > 0) {
                        pieces += self->x30_ * 4;
                        SNOW_FALLS_OFF(pieces, 40, 60, 2);
                        self->x30_ = 0;
                        self->x32_ = 0;
                    }
                }
            }
            if (SnakeFramePassed(self, 0x11)) {
                if ((SnakeSharedHas(HAS_WINTER_SUIT) || self->mFallFrom < self->mControl.mGround)
                    && (self->mControl.mGroundKinds[0] & kGroundSlides)) {
                    SnakeSetPose(self, 2);
                    SnakeSetMotion(self, lbl_80580B64->x410_[kRollFalls], 0, 6);
                    SnakeOwnSet(0x10);
                    self->xa70_ = 4;
                    self->xa74_ = 0;
                    break;
                }
            }
            if (SnakeFramePassed(self, 0x24)) {
                if (SnakeSharedHas(HAS_WINTER_SUIT)) {
                    if ((self->mControl.mGroundKinds[0] & kGroundSlides)
                        || (self->mFallFrom - self->mControl.mGround > 2000.0f && self->mFallFrom - self->mControl.mGround < 4000.0f)) {
                        self->mCrawls = 1;
                        VIBRATE(lbl_7F485D74, lbl_7F485D78);
                        SoundPlayAt(0x33, &self->mControl.mPosition, 1);
                        SnakeOwnSet(0x10);
                        SnakeBeginAct(self, SnakeHitLyingAct);
                        break;
                    }
                } else if ((self->mControl.mGroundKinds[0] & kGroundSlides) && self->mFallFrom < self->mControl.mGround) {
                    if (SnakeStatus(0, 0x8000000000000002ULL)) {
                        self->mCrawls = 0;
                    } else {
                        self->mCrawls = 1;
                    }
                    VIBRATE(lbl_7F485D74, lbl_7F485D78);
                    SoundPlayAt(0x33, &self->mControl.mPosition, 1);
                    SnakeOwnSet(0x10);
                    SnakeBeginAct(self, SnakeHitLyingAct);
                    break;
                }
            }
            if (MOTION_IS_OVER(self)) {
                if (!(self->xa80_ & 1) && (self->mPad->mButtons & kPadCross) && (self->mControl.mOnGround & 1)
                    && !SnakeSharedHas(0x400000000000LL)) {
                    SnakeSetPose(self, 2);
                    SnakeSetMotion(self, lbl_80580B64->x410_[kRollLies], 0, 6);
                    self->xa70_ = 1;
                    if (!SnakeSharedHas(HAS_WINTER_SUIT) && (self->mControl.mOnGround & 1)) {
                        NewPadVibrationTimed(NameHash("rai_tumble_end"), 0);
                        self->xa90_ = 1;
                    }
                } else {
                    SnakeSetMotion(self, lbl_80580B64->x410_[kRollStands], 0, 6);
                    self->xa70_ = 2;
                    if (!SnakeSharedHas(HAS_WINTER_SUIT) && (self->mControl.mOnGround & 1)) {
                        NewPadVibrationTimed(NameHash("rai_tumble_end"), 0);
                        self->xa90_ = 1;
                    }
                }
            }
            break;
        case 1:
            fn_7F02407C(&self->mControl, 748.0f);
            fn_7F29800C(self, 800.0f);
            if (self->mControl.x30_ == 0 && (NO_ROOM(found) || ((self->mControl.mOnGround & 1) && (found & 0xF0)))) {
                TURN_TO_ROOM(self);
            }
            ROLL_ENDS(self);
            if (MOTION_IS_OVER(self)) {
                SnakeBeginAct(self, SnakeLieAct);
            }
            break;
        case 2:
            fn_7F29800C(self, 300.0f);
            if (found) {
                self->xa80_ |= 2;
            }
            if (self->xa80_ & 2) {
                SnakeOwnSet(0x2040000);
            }
            ROLL_ENDS(self);
            if (MOTION_IS_OVER(self)) {
                SnakeBeginAct(self, SnakeStandAct);
            }
            break;
        case 3:
            fn_7F29800C(self, 300.0f);
            if (self->mControl.x30_ == 0 && (NO_ROOM(found) || (found & 0xF0))) {
                TURN_TO_ROOM(self);
            }
            self->mCrawls = 1;
            if (SnakeFramePassed(self, 0x34)) {
                VIBRATE(lbl_7F485D74, lbl_7F485D78);
            }
            if (MOTION_IS_OVER(self)) {
                SnakeBeginAct(self, fn_7F2B37C4);
            }
            break;
        case 4:
            fn_7F29800C(self, 800.0f);
            if (self->mControl.x30_ == 0 && (NO_ROOM(found) || (found & 0xF0))) {
                TURN_TO_ROOM(self);
            }
            if (SnakeSharedHas(HAS_WINTER_SUIT)) {
                self->mCrawls = 0;
            } else {
                self->mCrawls = 1;
            }
            if (SnakeFramePassed(self, 0x16)) {
                VIBRATE(lbl_7F485D74, lbl_7F485D78);
            }
            if (MOTION_IS_OVER(self)) {
                SnakeBeginAct(self, fn_7F2B37C4);
            }
            break;
    }
}

/* He squats. xa74_ 1: he turns to where he can lie down. */
void SnakeSquatAct(SnakeActor* self, s32 time) {
    s32 turn;
    s32 found;
    s32 yaw;

    if (lbl_805594B8) {
        self->mBody.mObject->mFlags |= 0x3000;
        return;
    }
    if (!fn_7F03C214(&self->mControl, 0x3D2A8A)) {
        SnakeSharedSet(0x100000000000LL);
        SnakeOwnSet(0x20000000);
    }
    if (time == 0) {
        SnakeSetPose(self, 1);
        SnakeSetMotion(self, lbl_80580B64->mMotions[kMotionSquat], 0, 6);
        self->mActName = 0x407324;
        self->mHeight = self->mControl.x38_[0] = lbl_7F485D54[0];
        if (self->xa70_ == 1) {
            fn_7F28FD90(self->xfac_, 3);
        }
        self->xa70_ = 0;
    }
    if (self->xa4c_ == 1) {
        self->mHeight = lbl_7F485D54[1];
    }
    if (self->mControl.x38_[0] < 450.0f && lbl_80580B64->x3fc_ != -1) {
        SnakeSharedClear(0x400000000LL);
    }
    if (SnakeSharedHas(0x400000000LL)) {
        return;
    }
    if (self->mControl.x38_[0] >= 500.0f) {
        return;
    }
    switch (self->xa74_) {
        case 0:
            if (self->mPad->mPressed & kPadCross) {
                SnakeBeginAct(self, SnakeStandAct);
                self->xa70_ = 1;
                return;
            }
            if (SnakeSharedHas(kStatusEyes)) {
                fn_7F2994D4(self);
                break;
            }
            if (self->xa70_ != 0) {
                self->xa70_--;
                return;
            }
            if (self->mPad->mButtons & kPadDirections) {
                if (!SnakeSharedHas(0x400000000000LL) && lbl_80580B64->x3fc_ != -1) {
                    self->xb50_ = self->mPad->mButtons & kPadDirections;
                    SnakeBeginAct(self, SnakeLeanSquatAct);
                    return;
                }
                if (self->mUpperAct != NULL) {
                    fn_7F29A03C(self);
                    break;
                }
                turn = AngleBetween(self->mControl.mRotation.y, lbl_80580B64->mGoalYaw);
                if (turn > 0x100) {
                    self->xa70_ = turn / 1024 + 1;
                    self->mControl.mTurn.y = lbl_80580B64->mGoalYaw;
                } else {
                    self->mControl.mTurn.y = lbl_80580B64->mGoalYaw;
                    if (!SnakeInMapBox(self, 0xCAF155) && !SnakeSharedHas(0x400000000000LL)) {
                        found = fn_7F297C04(self, &self->mControl.mTurn);
                        if (!(found & 0xF4) && (found & 3) != 3) {
                            self->mControl.x30_ = 4;
                            self->xa74_ = 1;
                        } else {
                            yaw = fn_7F297C78(self);
                            if (yaw >= 0) {
                                self->mControl.mTurn.y = yaw;
                                self->mControl.x30_ = 16;
                                self->xa74_ = 1;
                            }
                        }
                    }
                }
            }
            break;
        case 1:
            if (self->mControl.x30_ == 0) {
                self->mControl.mRotation.y = self->mControl.mTurn.y;
                SnakeOwnSet(0x10);
                SnakeBeginAct(self, SnakeLieDownAct);
                SnakeBeginUpperAct(self, NULL);
            }
            return;
    }
    if (self->xa74_ != 1) {
        SnakeTakeButtons(self);
    }
}

/* He lies down. */
void SnakeLieDownAct(SnakeActor* self, s32 time) {
    if (time == 0) {
        s32 motion;
        Vec4 to;
        Vec4 at;
        f32 heights[2];

        SnakeEyesOff(self);
        SnakeSetPose(self, 2);
        SnakeStopTurning(self);
        motion = lbl_80580B64->mMotions[kMotionLieDown];
        at = self->mControl.mPosition;
        at.y = 150.0f + self->mControl.mGround;
        PointAt(&to, &at, &self->mControl.mRotation, 0.0f, 0.0f, 750.0f);
        self->mFallFrom = 0.0f;
        if (!fn_7F10B744(self->mControl.mMap, &at, &to, 0xF, 0x10, 0x4010)
            && (fn_7F106A30(self->mControl.mMap, &to, 0xF, 0x4010) & 2)) {
            fn_7F106FC0(heights);
            if (heights[1] - to.y < 1500.0f) {
                motion = lbl_80580B64->mMotions[kMotionLieDownLow];
                if (!SnakeSharedHas(HAS_WINTER_SUIT)) {
                    self->mFallFrom = -64.0f;
                }
            }
        }
        SnakeSetMotion(self, motion, 0, 6);
        if (SnakeFramePassed(self, 1) && SnakeSharedHas(HAS_WINTER_SUIT)) {
            s16 stage = gState->x15b0_;

            if (IS_SNOWY(stage)) {
                s16 pieces = self->x30_ * 4;

                if (pieces > 0) {
                    SNOW_FALLS_OFF(pieces, 40, 60, 2);
                    self->x30_ = 0;
                }
                self->x32_ = 0;
            }
        }
    }
    if (!SnakeSharedHas(HAS_WINTER_SUIT) && self->mFallFrom < 0.0f) {
        Vec4 way;

        way = (Vec4){ 0.0f, 0.0f, self->mFallFrom, 0.0f };
        self->mFallFrom = EaseFBy4(self->mFallFrom, 0.0f);
        TransformSet(&self->mBody.mObject->mMatrix);
        TransformDirections(&way, &way, 1);
        self->mControl.mStep.x += way.x;
        self->mControl.mStep.z += way.z;
    }
    SnakeOwnSet(0x322);
    MatrixGetPlace(&self->mBody.mObject->mParts[kPartHead].mMatrix, &self->mEye);
    fn_7F29800C(self, 750.0f);
    fn_7F297DBC(self, 248.0f, 0.0f);
    switch (self->xa70_) {
        case 0:
            if (MOTION_IS_OVER(self)) {
                SnakeSetMotion(self, lbl_80580B64->mMotions[kMotionLie], 0, 6);
                self->xa70_++;
            }
            break;
        case 1:
            SnakeOwnSet(0x10);
            if (fn_7F29ADE0(self)) {
                SnakeForcedEyesOn(self);
                SnakeSetMotion(self, lbl_80580B64->mMotions[kMotionCrawl], 0, 6);
                SnakeBeginAct(self, fn_7F2A41E4);
            } else {
                SnakeBeginAct(self, SnakeLieAct);
            }
            break;
    }
}

/* He lies there. */
void SnakeLieAct(SnakeActor* self, s32 time) {
    s32 pressed;
    s32 turn;
    s32 found;
    Angles angles;

    SnakeSharedSet(0x100000000000LL);
    SnakeOwnSet(0x20000001);
    self->mEye.y += 250.0f;
    pressed = self->mPad->mPressed;
    if (time == 0) {
        SnakeSetPose(self, 2);
        SnakeSetMotion(self, lbl_80580B64->mMotions[kMotionLie], 0, 6);
        self->mActName = 0x1E7764;
        self->xa80_ = -1;
    }
    fn_7F29800C(self, 500.0f);
    if ((pressed & kPadCross) && SnakeHasRoomAbove(self, 2000.0f)) {
        SnakeStopTurning(self);
        SnakeOwnSet(0x10);
        SnakeBeginAct(self, SnakeRiseAct);
        SnakeArmsMotion(self, 0);
        SnakeBeginUpperAct(self, NULL);
        return;
    }
    if (fn_7F29ADE0(self)) {
        SnakeOwnSet(0x10);
        SnakeForcedEyesOn(self);
        SnakeBeginAct(self, fn_7F2A41E4);
        SnakeSetUnhurt(self, 0);
        return;
    }
    if (SnakeSharedHas(2)) {
        SnakeForcedEyesOff(self);
    }
    if (SnakeStatus(0, 0x8000000000001000ULL) && SnakeSharedHas(0x400000000000LL) && SnakeHasRoomAbove(self, 2000.0f)) {
        SnakeStopTurning(self);
        SnakeOwnSet(0x10);
        SnakeBeginAct(self, SnakeRiseAct);
        SnakeArmsMotion(self, 0);
        SnakeBeginUpperAct(self, NULL);
        return;
    }
    if (SnakeSharedHas(kStatusEyes)) {
        fn_7F2994D4(self);
    } else if (self->mUpperAct != NULL) {
        fn_7F29A03C(self);
    } else if (self->mPad->mButtons & kPadDirections) {
        turn = AngleBetween(self->mControl.mRotation.y, lbl_80580B64->mGoalYaw);
        if (turn <= 0x220) {
            SnakeBeginAct(self, SnakeCrawlAct);
            return;
        }
        if (turn >= 0x5E0) {
            SnakeBeginAct(self, SnakeCrawlBackAct);
            return;
        }
        self->mControl.mTurn.y += AngleWay(self->mControl.mTurn.y, lbl_80580B64->mGoalYaw) > 0 ? 32 : -32;
    }
    angles = self->mControl.mTurn;
    if (time == 0) {
        fn_7F297DBC(self, 248.0f, 0.0f);
        found = 0;
    } else {
        found = fn_7F297C04(self, &angles);
        self->xa80_ = self->mControl.mRotation.y;
    }
    if (found) {
        if (self->xa80_ != -1) {
            self->mControl.mTurn.y = self->mControl.mRotation.y = self->xa80_;
        } else {
            self->mControl.mTurn.y = self->mControl.mRotation.y = self->x522_;
        }
        if ((found & 3) != 3 && !(found & 4) && !(found & 0xF0)) {
            if (!SnakeSharedHas(kStatusEyes) && self->mUpperAct == NULL) {
                if (found & 1) {
                    SnakeOwnSet(0x2040000);
                    PSVEC4Add(&self->mControl.mStep, &self->mPushes[0], &self->mControl.mStep);
                    if (SnakeHasRoomAbove(self, 2000.0f)) {
                        SnakeOwnSet(0x10);
                        SnakeBeginAct(self, SnakeToSquatAct);
                    }
                    return;
                }
                self->xa70_ = 16;
                self->xa74_ = 0;
                SnakeSetMotion(self, lbl_80580B64->mMotions[kMotionCrawl], 0, 6);
            }
        } else if (!SnakeSharedHas(kStatusEyes) && (found & 0xF0)) {
            self->mControl.mTurn.y = self->x522_;
        } else if (!SnakeSharedHas(kStatusEyes) && self->mUpperAct == NULL && ++self->xa74_ >= 16 && SnakeHasRoomAbove(self, 2000.0f)) {
            SnakeStopTurning(self);
            SnakeOwnSet(0x10);
            if (!(found & 8)) {
                SnakeBeginAct(self, SnakeToSquatAct);
                SnakeArmsMotion(self, 0);
                SnakeBeginUpperAct(self, NULL);
                return;
            }
        }
    } else {
        self->xa74_ = 0;
    }
    if (self->xa70_ > 0 && --self->xa70_ == 0) {
        SnakeSetMotion(self, lbl_80580B64->mMotions[kMotionLie], 0, 6);
    }
    SnakeTakeButtons(self);
}

/* He crawls forward. */
void SnakeCrawlAct(SnakeActor* self, s32 time) {
    s32 turn;
    s32 found;

    SnakeSharedSet(0x180000000000LL);
    if (lbl_80580924 == 0 && time % 200 == 0 && SnakeSharedHas(HAS_WINTER_SUIT) && fn_7F2A528C((ControlZones*)&self->mControl) == 1
        && !fn_7F03C214(&self->mControl, 0x3EEBF9)) {
        if ((gState->x15b0_ == 2 && !fn_7F03C214(&self->mControl, 0x1D52BA)) || gState->x15b0_ == 10 || gState->x15b0_ == 11
            || gState->x15b0_ == 19 || gState->x15b0_ == 23 || gState->x15b0_ == 24 || gState->x15b0_ == 25
            || gState->x15b0_ == 26 || gState->x15b0_ == 29 || gState->x15b0_ == 30) {
            SNOW_FALLS_OFF(12, 40, 30, 2);
            lbl_80580924 = 60;
        }
    }
    if (time == 0) {
        SnakeSetMotion(self, lbl_80580B64->mMotions[kMotionCrawl], 0, 6);
        self->mActName = 0x168CDA;
    }
    if (lbl_80580B64->mStickPush > 0) {
        if (lbl_80580B64->mStickPush < 252) {
            SnakeSetMotion(self, lbl_80580B64->mMotions[kMotionCrawl], 0, 6);
        } else {
            SnakeSetMotion(self, lbl_80580B64->mMotions[kMotionCrawlFast], 0, 6);
        }
    }
    fn_7F29800C(self, 500.0f);
    if (fn_7F29ADE0(self)) {
        SnakeOwnSet(0x10);
        SnakeForcedEyesOn(self);
        SnakeBeginAct(self, fn_7F2A41E4);
        SnakeSetUnhurt(self, 0);
        return;
    }
    if (SnakeSharedHas(2)) {
        SnakeForcedEyesOff(self);
    }
    if ((self->mPad->mPressed & kPadCross) && SnakeHasRoomAbove(self, 2000.0f)) {
        SnakeStopTurning(self);
        SnakeOwnSet(0x10);
        SnakeBeginAct(self, SnakeRiseAct);
        return;
    }
    MatrixGetPlace(&self->mBody.mObject->mParts[kPartHead].mMatrix, &self->mEye);
    if (!(self->mPad->mButtons & kPadDirections) || SnakeSharedHas(kStatusEyes)) {
        SnakeOwnSet(0x10);
        SnakeBeginAct(self, SnakeLieAct);
        return;
    }
    if (SnakeStatus(0, 0x8000000000001000ULL) && SnakeSharedHas(0x400000000000LL)) {
        SnakeOwnSet(0x10);
        SnakeBeginAct(self, SnakeLieAct);
        return;
    }
    turn = AngleBetween(self->mControl.mRotation.y, lbl_80580B64->mGoalYaw);
    if (turn <= 0x320) {
        if (self->mControl.x30_ == 0) {
            self->mControl.mTurn.y += AngleWay(self->mControl.mTurn.y, lbl_80580B64->mGoalYaw) > 0 ? 32 : -32;
        }
    } else if (turn >= 0x4DE) {
        SnakeBeginAct(self, SnakeCrawlBackAct);
    } else {
        SnakeBeginAct(self, SnakeLieAct);
    }
    found = fn_7F297C04(self, &self->mControl.mTurn);
    if (found & 3) {
        self->mControl.mTurn.y = self->x522_;
        found = fn_7F297C04(self, &self->mControl.mTurn);
        if (found & 4) {
            SnakeStopTurning(self);
            SnakeOwnSet(0x2040000);
            PSVEC4Subtract(&self->x500_, &self->mControl.mPosition, &self->mControl.mStep);
        } else if (found & 3) {
            SnakeStopTurning(self);
            if (found & 1) {
                SnakeOwnSet(0x2040000);
                PSVEC4Add(&self->mControl.mStep, &self->mPushes[0], &self->mControl.mStep);
            } else {
                SnakeOwnSet(0x2040000);
                PSVEC4Add(&self->mControl.mStep, &self->mPushes[1], &self->mControl.mStep);
            }
        }
    } else if (self->mControl.x30_ == 0 && (found & 0xF0)) {
        self->mControl.mTurn.y = self->x522_;
        if (found & 0x10) {
            SnakeOwnSet(0x10);
        }
        SnakeStopTurning(self);
    }
    if (found & 1) {
        self->xa74_ = 4;
        if (++self->xa70_ >= 4 && SnakeHasRoomAbove(self, 2000.0f)) {
            SnakeOwnSet(0x10);
            SnakeBeginAct(self, SnakeToSquatAct);
        }
    } else if (self->xa74_ > 0 && --self->xa74_ == 0) {
        self->xa70_ = 0;
    }
}

/* He crawls backward. */
void SnakeCrawlBackAct(SnakeActor* self, s32 time) {
    s32 turn;
    s32 found;

    SnakeSharedSet(0x180000000000LL);
    if (lbl_80580924 == 0 && time % 200 == 0 && SnakeSharedHas(HAS_WINTER_SUIT) && fn_7F2A528C((ControlZones*)&self->mControl) == 1
        && !fn_7F03C214(&self->mControl, 0x3EEBF9)) {
        if ((gState->x15b0_ == 2 && !fn_7F03C214(&self->mControl, 0x1D52BA)) || gState->x15b0_ == 10 || gState->x15b0_ == 11
            || gState->x15b0_ == 19 || gState->x15b0_ == 23 || gState->x15b0_ == 24 || gState->x15b0_ == 25
            || gState->x15b0_ == 26 || gState->x15b0_ == 29 || gState->x15b0_ == 30) {
            SNOW_FALLS_OFF(12, 40, 30, 2);
            lbl_80580924 = 60;
        }
    }
    if (time == 0) {
        SnakeSetMotion(self, lbl_80580B64->mMotions[kMotionCrawlBack], 0, 6);
        self->mActName = 0x2E6EE0;
    }
    fn_7F29800C(self, 500.0f);
    if (fn_7F29ADE0(self)) {
        SnakeOwnSet(0x10);
        SnakeForcedEyesOn(self);
        SnakeBeginAct(self, fn_7F2A41E4);
        SnakeSetUnhurt(self, 0);
        return;
    }
    if (SnakeSharedHas(2)) {
        SnakeForcedEyesOff(self);
    }
    if ((self->mPad->mPressed & kPadCross) && SnakeHasRoomAbove(self, 2000.0f)) {
        SnakeStopTurning(self);
        SnakeOwnSet(0x10);
        SnakeBeginAct(self, SnakeRiseAct);
        return;
    }
    MatrixGetPlace(&self->mBody.mObject->mParts[kPartHead].mMatrix, &self->mEye);
    if (!(self->mPad->mButtons & kPadDirections) || SnakeSharedHas(kStatusEyes)) {
        SnakeOwnSet(0x10);
        SnakeBeginAct(self, SnakeLieAct);
        return;
    }
    if (SnakeStatus(0, 0x8000000000001000ULL) && SnakeSharedHas(0x400000000000LL)) {
        SnakeOwnSet(0x10);
        SnakeBeginAct(self, SnakeLieAct);
        return;
    }
    turn = AngleBetween(self->mControl.mRotation.y, lbl_80580B64->mGoalYaw);
    if (turn <= 0x320) {
        SnakeBeginAct(self, SnakeCrawlAct);
    } else if (turn >= 0x4E0) {
        if (self->mControl.x30_ == 0) {
            self->mControl.mTurn.y += AngleWay(self->mControl.mTurn.y, lbl_80580B64->mGoalYaw) > 0 ? -32 : 32;
        }
    } else {
        SnakeBeginAct(self, SnakeLieAct);
    }
    found = fn_7F297C04(self, &self->mControl.mTurn);
    if (found & 3) {
        self->mControl.mTurn.y = self->x522_;
        found = fn_7F297C04(self, &self->mControl.mTurn);
        if (found & 4) {
            SnakeOwnSet(0x10);
            ControlSetPosition(&self->mControl, &self->x500_);
        }
        if (found & 3) {
            SnakeStopTurning(self);
            if (found & 1) {
                SnakeOwnSet(0x2040000);
                PSVEC4Add(&self->mControl.mStep, &self->mPushes[0], &self->mControl.mStep);
            } else {
                SnakeOwnSet(0x2040000);
                PSVEC4Add(&self->mControl.mStep, &self->mPushes[1], &self->mControl.mStep);
            }
        }
    } else if (self->mControl.x30_ == 0 && (found & 0xF0)) {
        self->mControl.mTurn.y = self->x522_;
        if (found & 0x20) {
            SnakeOwnSet(0x10);
        }
        SnakeStopTurning(self);
    }
    if (found & 2) {
        self->xa74_ = 4;
        if (++self->xa70_ >= 4 && SnakeHasRoomAbove(self, 2000.0f)) {
            SnakeOwnSet(0x10);
            SnakeBeginAct(self, SnakeToSquatBackAct);
        }
    } else if (self->xa74_ > 0 && --self->xa74_ == 0) {
        self->xa70_ = 0;
    }
    fn_7F02705C(self->mView);
}

/* He gets up. */
void SnakeRiseAct(SnakeActor* self, s32 time) {
    if (time == 0) {
        s32 motion;
        Vec4 at;
        f32 heights[2];

        SnakeSetPose(self, 0);
        SnakeOwnSet(0x2000000000LL);
        motion = lbl_80580B64->mMotions[kMotionGetUp];
        SnakePartPlace(self, kPartHead, &at);
        at.y += self->mTurns[22].y + self->mTurns[23].y;
        if (fn_7F106A30(self->mControl.mMap, &at, 0xF, 0x10) & 2) {
            fn_7F106FC0(heights);
            if (heights[1] - at.y < 500.0f) {
                self->mControl.x40_ = 8;
                motion = lbl_80580B64->mMotions[kMotionGetUpLow];
            }
        }
        SnakeSetMotion(self, motion, 0, 6);
        if (SnakeFramePassed(self, 1) && SnakeSharedHas(HAS_WINTER_SUIT)) {
            s16 stage = gState->x15b0_;

            if (IS_SNOWY(stage)) {
                s16 pieces = 0;

                if (fn_7F2A528C((ControlZones*)&self->mControl) == 1 && !(gState->x15b0_ == 2 && fn_7F03C214(&self->mControl, 0x1D52BA))
                    && !fn_7F03C214(&self->mControl, 0x3EEBF9)) {
                    pieces = 2;
                }
                pieces += self->x30_ * 4;
                if (pieces > 0) {
                    SNOW_FALLS_OFF(pieces, 40, 60, 4);
                    self->x30_ = 0;
                }
                self->x32_ = 0;
            }
        }
    }
    SnakeOwnSet(0x320);
    SnakeOwnSet(2);
    fn_7F29800C(self, 650.0f);
    MatrixGetPlace(&self->mBody.mObject->mParts[kPartHead].mMatrix, &self->mEye);
    if (MOTION_IS_OVER(self)) {
        SnakeBeginAct(self, SnakeStandAct);
    }
}

/* He comes up to squatting: forward, */
void SnakeToSquatAct(SnakeActor* self, s32 time) {
    if (time == 0) {
        SnakeSetPose(self, 1);
        self->mHeight = lbl_7F485D54[0];
        SnakeOwnSet(0x2000000000LL);
        SnakeSetMotion(self, lbl_80580B64->mMotions[kMotionSquatFront], 0, 6);
        if (!SnakeSharedHas(HAS_WINTER_SUIT)) {
            self->mFallFrom = 120.0f;
        } else {
            self->mFallFrom = 0.0f;
        }
    }
    SnakeOwnSet(0x320);
    fn_7F02407C(&self->mControl, 248.0f);
    if (SnakeFrame(self) > 0x24 && self->mFallFrom > 0.0f) {
        Vec4 way;
        f32 step = EaseFBy4(0.0f, self->mFallFrom);

        self->mFallFrom -= step;
        way.y = way.x = 0.0f;
        way.z = step;
        TransformMake(&lbl_7F493220, &self->mControl.mRotation);
        TransformDirections(&way, &way, 1);
        self->mControl.mStep.x += way.x;
        self->mControl.mStep.z += way.z;
    }
    fn_7F29800C(self, 300.0f);
    MatrixGetPlace(&self->mBody.mObject->mParts[kPartHead].mMatrix, &self->mEye);
    if (MOTION_IS_OVER(self)) {
        SnakeBeginAct(self, SnakeSquatAct);
        SnakeSharedSet(0x400000000LL);
    }
}

/* and backward. */
void SnakeToSquatBackAct(SnakeActor* self, s32 time) {
    if (time == 0) {
        SnakeSetPose(self, 1);
        self->mHeight = lbl_7F485D54[0];
        SnakeOwnSet(0x2000000000LL);
        self->mControl.x38_[0] = self->mHeight;
        SnakeSetMotion(self, lbl_80580B64->mMotions[kMotionSquatBack], 0, 6);
    }
    SnakeOwnSet(0x320);
    fn_7F02407C(&self->mControl, 248.0f);
    fn_7F29800C(self, 300.0f);
    MatrixGetPlace(&self->mBody.mObject->mParts[kPartHead].mMatrix, &self->mEye);
    if (MOTION_IS_OVER(self)) {
        SnakeBeginAct(self, SnakeSquatAct);
        SnakeSharedSet(0x400000000LL);
    }
}
