#include "Engine/Ease.h"
#include "Engine/GameState.h"
#include "Engine/Matrix.h"
#include "Engine/Pad.h"
#include "Engine/System.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/CameraWork.h"
#include "Game/Effects.h"
#include "Game/GameTask.h"
#include "Game/Ground.h"
#include "Game/HudFlags.h"
#include "Game/LimbSnow.h"
#include "Game/MerylAlly.h"
#include "Game/SnakeActor.h"
#include "Game/SnakeLook.h"
#include "Game/SnakeOrder.h"
#include "Game/Status.h"

/* Snake's actor, a part of its file: what happens to him. A hit makes him stagger or throws him down, he gets up again or lies dead, and a script
 * makes him do something (SnakeActor.x420_). The parts before and after this one are other units. */

enum {                                              /* places in SnakeActor.mMotions, as in Game/SnakeStand.c */
    kMotionStands = 0,
    kMotionWalks = 3,
    kMotionRuns = 4,
    kMotionRuns5 = 5,                               /* a guess */
    kMotionWalksSlope = 8,
    kMotionRunsUp = 9,
    kMotionRunsDown = 10,
    kMotionBox = 11
};

enum {                                              /* places in SnakeActor.x410_, by what they are used for here */
    kHitStaggers6 = 6, kHitStaggers7 = 7,           /* one or the other */
    kHitBack = 8, kHitFront = 9,                    /* he falls (which way is a guess) */
    kHitFront10 = 10, kHitBack11 = 11,
    kHitDies = 12,
    kHitFalls = 13, kHitFalls14 = 14,
    kHitLiesOnBack = 15, kHitUpFromBack = 16,       /* SnakeActor.mCrawls 0, */
    kHitLiesOnFront = 17, kHitUpFromFront = 18,     /* and 1 (guesses) */
    kHitWhileLying = 19,
    kHitDiesOnBack = 22, kHitDiesOnFront = 23,
    kHitWall = 24, kHitWallSquat = 25,              /* he leans on a wall */
    kHitDiesAtWall = 26, kHitDiesAtWallSquat = 27,
    kHitDiesLow = 28                                /* there is no room above him */
};

#define kHitArms 29                                 /* and these two in turn; the compiler's code says they are no enum */
#define kHitArms30 30

enum {                                              /* SnakeActor.mHitFlags */
    kHitOnlyArms = 0x10,                            /* he goes on walking */
    kHitMirrored = 0x80,
    kHitOther = 0x100
};

enum { kArmBones = 0x1FFE };
enum { kHead = 12 };                                /* a part of his body (a guess) */


#define SNOW_FALLS_OFF(pieces, time) \
    NewLimbSnow(0, 0xF6D542, 0, 0x20, pieces, 0x20, 0x50505037, 0x40404030, 10.0f, 10.0f, 30, 40, time, 2)

void fn_7F2B2438(SnakeActor* self, s32 time) {
    SnakeOwnSet(0x400122);
    SnakeSharedSet(0x4000);
    lbl_80580A90.y = self->mControl.x38_[1] + lbl_7F485D64[1];
    if (time == 0) {
        SnakeEyesOff(self);
        SnakeSetPose(self, 0);
        SnakeSetMotion(self, lbl_80580B64->x410_[53], 0, 6);
    }
    fn_7F298744(self);
    fn_7F02407C(&self->mControl, 248.0f);
    self->mItemState = self->mSlope;
    if (self->mPad->mButtons & kPadDirections) {
        SnakePutItemAway(self);
        SnakeBeginActNamed(self, SnakeStandAct, "StandStill");
    }
}

void fn_7F2B2530(SnakeActor* self, s32 time) {
    if (time == 0) {
        SnakeEyesOn(self);
        FirstPersonPitch[0].x = self->mLook.x = self->mSlope;
        SnakeSetMotion(self, SnakePoseMotion(self->xf40_), 0, 6);
        self->xa80_ = -1;
    }
    SnakeOwnSet(0x2002);
    SnakeSharedSet(0x40000000);
    fn_7F2994D4(self);
    if (self->mItem == 14) {
        SnakeSetMotionByPose(self, 0xCB, -1, 0xCC);
    } else {
        SnakeSetMotionByPose(self, 0xCD, -1, 0xCE);
    }
    if (self->xf40_ == 2) {
        SnakeOwnSet(0x20000001);
        fn_7F293E9C(self);
    }
}

/* He is hit and stays on his feet. xa70_: 0: he can go on walking */
void SnakeHitAct(SnakeActor* self, s32 time) {
    s32 place;

    SnakeOwnSet(0x4302);
    SnakeSharedSet(0x6000000);
    fn_7F02407C(&self->mControl, 248.0f);
    if (time == 0) {
        if (SnakeSharedHas(HAS_WINTER_SUIT)) {
            s16 stage = gState->x15b0_;

            if (IS_SNOWY(stage)) {
                if (self->x30_ > 0) {
                    SNOW_FALLS_OFF(4, 20);
                    self->x30_--;
                }
                self->x32_ = 0;
            }
        }
        if (self->mHitFlags & kHitOnlyArms) {
            if (self->mLowMotion == lbl_80580B64->mMotions[kMotionWalks] || self->mLowMotion == lbl_80580B64->mMotions[kMotionRuns]
                || self->mLowMotion == lbl_80580B64->mMotions[kMotionRuns5] || self->mLowMotion == lbl_80580B64->mMotions[kMotionBox]) {
                SnakeSetMotion(self, self->mLowMotion, 0, 6);
            } else if (self->mLowMotion == lbl_80580B64->mMotions[kMotionWalksSlope]
                       || self->mLowMotion == lbl_80580B64->mMotions[kMotionRunsUp]
                       || self->mLowMotion == lbl_80580B64->mMotions[kMotionRunsDown]) {
                SnakeSetMotion(self, self->mLowMotion, 0, 6);
            } else {
                SnakeSetMotion(self, lbl_80580B64->mMotions[kMotionWalks], 0, 6);
            }
            SnakeSetHighMotion(self, lbl_80580B64->x410_[self->mHighMotion == lbl_80580B64->x410_[kHitArms] ? kHitArms30 : kHitArms], 6,
                        kArmBones);
            self->xa70_ = 0;
        } else {
            place = self->mHitFlags & kHitOther ? 31 : 32;
            if (SnakeStatus(0, 0x8000000000000002LL)) {
                if (self->mHitFlags & kHitMirrored) {
                    if (place == 31) {
                        place = 24;
                    } else {
                        place = 26;
                    }
                }
                SnakeSetMotion(self, lbl_80580B64->x410_[place], 0, 6);
            } else {
                SnakeSetMotion(self, lbl_80580B64->x410_[place], 0, 6);
                if (self->mHitFlags & kHitMirrored) {
                    self->mBody.mMotion->mFlags |= kMotionMirrorLow | kMotionMirrorHigh;
                }
            }
            self->xa70_ = 1;
        }
        self->mHitFlags &= ~0x3F0;
    }
    if (self->xa70_ == 0) {
        f32 part = self->mBody.mMotion->mLayers[0].mTime / self->mBody.mMotion->mLayers[0].mLength;
        s32 push = lbl_80580B64->mStickPush;

        if (push != 0) {
            if (push > 180) {
                self->mControl.mTurn.y = SnakeYawAlong(lbl_80580B64->mGoalYaw);
            } else {
                self->mControl.mTurn.y = lbl_80580B64->mGoalYaw;
            }
            if (SnakeSharedHas(0x400000000000LL)) {
                SnakeSetMotionAt(self, lbl_80580B64->mMotions[kMotionBox], 6, part);
            } else if (self->xf48_ & 0x8000) {
                if (push < 180) {
                    SnakeSetMotionAt(self, lbl_80580B64->mMotions[kMotionWalksSlope], 6, part);
                } else if (fn_7F29E238(self)) {
                    SnakeSetMotionAt(self, lbl_80580B64->mMotions[kMotionRunsUp], 6, part);
                } else {
                    SnakeSetMotionAt(self, lbl_80580B64->mMotions[kMotionRunsDown], 6, part);
                }
            } else if (push < 180) {
                SnakeSetMotionAt(self, lbl_80580B64->mMotions[kMotionWalks], 6, part);
            } else if (push < 252) {
                SnakeSetMotionAt(self, lbl_80580B64->mMotions[kMotionWalks], 6, part);
            } else {
                SnakeSetMotionAt(self, lbl_80580B64->mMotions[kMotionRuns], 6, part);
            }
            SnakeSharedSet(0x80000000000LL);
        } else {
            SnakeSetMotion(self, lbl_80580B64->mMotions[kMotionStands], 0, 6);
        }
    }
    if (self->xa70_ == 1) {
        SnakeOwnSet(0x1000000);
    }
    if ((self->xa70_ == 1 && (self->mBody.mMotion->mLayers[0].mFlags & 4))
        || (self->xa70_ == 0 && (self->mBody.mMotion->mLayers[1].mFlags & 4))) {
        if (self->xa70_ == 1) {
            self->xf4e_ = 32;
        }
        SnakeSetHighMotion(self, -1, 6, kArmBones);
        SnakeBeginAct(self, lbl_7F485D9C[self->xf40_]);
    } else if (self->mWeapon == 0) {
        SnakeTakeButtons(self);
        if (self->mAct != SnakeHitAct) {
            SnakeSetHighMotion(self, -1, 6, kArmBones);
        }
    }
}

/* The same, but harder: he can do nothing else until it is over, and can't be hurt (a guess). */
void SnakeHitHardAct(SnakeActor* self, s32 time) {
    SnakeOwnSet(0x4302);
    fn_7F02407C(&self->mControl, 248.0f);
    if (time == 0) {
        s32 motion;

        if (SnakeSharedHas(HAS_WINTER_SUIT)) {
            s16 stage = gState->x15b0_;

            if (IS_SNOWY(stage)) {
                if (self->x30_ > 0) {
                    SNOW_FALLS_OFF(4, 30);
                    self->x30_--;
                }
                self->x32_ = 0;
            }
        }
        self->mLowMotion = -1;
        if (self->xf40_ == 2) {
            motion = lbl_80580B64->x410_[kHitWhileLying];
        } else if (gFrames & 1) {
            motion = lbl_80580B64->x410_[kHitStaggers6];
        } else {
            motion = lbl_80580B64->x410_[kHitStaggers7];
        }
        SnakeSetMotion(self, motion, 0, 6);
        SnakeSetUnhurt(self, 0);
    }
    if (self->xf40_ == 2) {
        MatrixGetPlace(SnakePartMatrix(self, kHead), &self->mEye);
        fn_7F29800C(self, 500.0f);
        SnakeOwnSet(1);
        self->mEye.y += 250.0f;
    }
    if (self->mBody.mMotion->mLayers[0].mFlags & 4) {
        SnakeSetUnhurt(self, 60);
        SnakeSharedClear(0x200);
        SnakeBeginAct(self, lbl_7F485D9C[self->xf40_]);
    }
}

/* He is hit while he leans on a wall. */
void SnakeHitLeaningAct(SnakeActor* self, s32 time) {
    SnakeOwnSet(0x2004302);
    SnakeSharedSet(0x20000006000000LL);
    fn_7F02407C(&self->mControl, 248.0f);
    if (time == 0) {
        s32 motion;

        SnakeSharedSet(0x40);
        self->xf44_ = 249;
        if (self->xf40_ == 1) {
            motion = lbl_80580B64->x410_[kHitWallSquat];
        } else {
            motion = lbl_80580B64->x410_[kHitWall];
        }
        SnakeSetMotion(self, motion, 0, 6);
        SnakeSetUnhurt(self, 0);
    }
    if (self->mBody.mMotion->mLayers[0].mFlags & 4) {
        SnakeSetUnhurt(self, 60);
        SnakeSharedClear(0x200);
        if (self->xf40_ == 1) {
            SnakeBeginAct(self, SnakeLeanSquatAct);
        } else {
            SnakeBeginAct(self, SnakeLeanAct);
        }
    }
}

/* He is hit again while he lies there. */
void SnakeHitLyingAct(SnakeActor* self, s32 time) {
    SnakeOwnSet(0x4322);
    if (time == 0) {
        if (self->mCrawls == 0) {
            SnakeSetMotion(self, lbl_80580B64->x410_[20], 0, 6);
        } else {
            SnakeSetMotion(self, lbl_80580B64->x410_[21], 0, 6);
        }
        SnakeSetUnhurt(self, 0);
        self->mHeight = lbl_7F485D54[0];
        SnakeOwnSet(0x2000000000LL);
    }
    fn_7F02407C(&self->mControl, 248.0f);
    fn_7F29800C(self, 500.0f);
    if (self->mBody.mMotion->mLayers[0].mFlags & 4) {
        SnakeBeginAct(self, fn_7F2B37C4);
        SnakeSetUnhurt(self, 60);
        SnakeSharedClear(0x200);
    }
}

/* He is thrown to the ground. xa70_: 0: he flies, 1: he needs a way to lie, 2: he turns to it, 3: he lies; xa74_: frames in a wall */
void SnakeThrownAct(SnakeActor* self, s32 time) {
    s32 getsUp = 0;
    s32 walls;
    s32 yaw;

    SnakeOwnSet(0x1004322);
    if (time == 0) {
        if (SnakeSharedHas(HAS_WINTER_SUIT)) {
            s16 stage = gState->x15b0_;

            if (IS_SNOWY(stage)) {
                s16 pieces = self->x30_ * 4;

                if (pieces > 0) {
                    SNOW_FALLS_OFF(pieces, 70);
                    self->x30_ = 0;
                }
                self->x32_ = 0;
            }
        }
        SnakeEyesOff(self);
        SnakeSetUnhurt(self, 0);
        SnakeSharedClear(0x10);
        SnakeSetPose(self, 0);
        SnakeOwnSet(0x2000000000LL);
        if (self->xa70_ == 1) {
            SnakeSetMotion(self, lbl_80580B64->x410_[kHitFalls14], 0, 6);
            if (SnakeStatus(0, 0x8000000000000002LL)) {
                self->mCrawls = 0;
            } else {
                self->mCrawls = 1;
            }
            self->xa70_ = 0;
        } else {
            if (self->mHitFlags & 0x4000) {
                SnakeSetMotion(self, lbl_80580B64->x410_[kHitFront], 0, 6);
                self->mCrawls = 0;
            } else if (self->mHitFlags & 0x2000) {
                SnakeSetMotion(self, lbl_80580B64->x410_[kHitBack], 0, 6);
                self->mCrawls = 1;
            } else if (self->mHitFlags & 0x10000) {
                SnakeSetMotion(self, lbl_80580B64->x410_[kHitFront10], 0, 6);
                self->mCrawls = 0;
            } else if (self->mHitFlags & 0x20000) {
                SnakeSetMotion(self, lbl_80580B64->x410_[kHitBack11], 0, 6);
                self->mCrawls = 1;
            } else if (self->mHitFlags & 0x100000) {
                SnakeSetMotionFile(self, 0x30FE2E);
                SnakeSetMotion(self, 0, 0, 6);
                self->mCrawls = 1;
            } else if (self->mHitFlags & 0x200000) {
                SnakeSetMotionFile(self, 0x30FE2E);
                SnakeSetMotion(self, 1, 0, 6);
                self->mCrawls = 0;
            } else {
                SnakeSetMotion(self, lbl_80580B64->x410_[kHitFalls], 0, 6);
                self->mCrawls = 0;
            }
            self->mHitFlags &= ~0x336000;
        }
        if (fn_7F297C04(self, &self->mControl.mRotation) & 7) {
            self->xa74_ = 17;
        }
        self->xa80_ = 0;
    }
    lbl_80580A90.y = self->mControl.mPosition.y;
    self->mControl.mBoxOffset = NULL;
    fn_7F02407C(&self->mControl, 248.0f);
    fn_7F29800C(self, 500.0f);
    SnakeOwnSet2(0x4000);
    switch (self->xa70_) {
    case 0:
        walls = fn_7F297DBC(self, 200.0f, 0.0f);
        if (walls != 0) {
            self->xa74_++;
        } else if (time != 0) {
            self->xa74_ = 0;
        }
        if (self->xa74_ <= 16 && !(walls & 4) && (walls & 3) != 3) {
            break;
        }
        SnakeStopTurning(self);
        self->xa70_ = 1;
    case 1:
    turns:
        if (self->xa80_ == 0 || self->xa74_ <= 16) {
            yaw = fn_7F297C78(self);
        } else {
            yaw = -1;
        }
        if (self->xa74_ > 16) {
            self->xa80_ = 1;
        }
        self->xa74_ = 0;
        if (yaw != -1) {
            self->mControl.mTurn.y = yaw;
            self->mControl.x30_ = 8;
            self->xa70_ = 2;
            SnakeOwnSet(0x2000000);
        } else {
            SnakeOwnSet(0x2040010);
        }
        break;
    case 2:
        if (self->mControl.x30_ == 0) {
            self->xa70_ = 3;
        }
        break;
    case 3:
        walls = fn_7F297DBC(self, 200.0f, 0.0f);
        if (walls != 0) {
            self->xa74_++;
        } else {
            self->xa74_ = 0;
        }
        if (self->xa74_ > 16 || (walls & 4) || (walls & 3) == 3) {
            SnakeStopTurning(self);
            goto turns;
        }
        break;
    }
    if (!SnakeOwnHas(0x2000000)) {
        self->mControl.mStep.x += self->mPush.x;
        self->mControl.mStep.z += self->mPush.z;
        EaseFAllBy8(&self->mPush, &lbl_7F493220, 3);
    }
    if (((self->mPad->mButtons & kPadDirections) || (self->mPad->mPressed & (kPadTriangle | kPadCircle | kPadCross | kPadSquare)))
        && time >= 280) {
        getsUp = 1;
    }
    if ((self->mBody.mMotion->mLayers[0].mFlags & 4) || getsUp) {
        fn_7F290F68(self);
        SnakeSharedSet(0x420);
        SnakeSharedClear(0x200);
        SnakeSetUnhurt(self, 60);
        if (self->mDamage.mLife <= 0) {
            SnakeBeginAct(self, SnakeDieAct);
        } else {
            SnakeBeginAct(self, fn_7F2B37C4);
        }
    }
}

void fn_7F2B3704(SnakeActor* self, s32 time) {
    SnakeOwnSet(0x4302);
    if (time == 0) {
        SnakeSetPose(self, 2);
        SnakeSharedSet(0x400);
        self->mHeight = lbl_7F485D54[0];
        SnakeOwnSet(0x2000000000LL);
    }
    fn_7F02407C(&self->mControl, 248.0f);
    fn_7F29800C(self, 500.0f);
    if (self->mBody.mMotion->mLayers[0].mFlags & 4) {
        self->mCrawls = 1;
        SnakeBeginAct(self, fn_7F2B37C4);
    }
}

void fn_7F2B37C4(SnakeActor* self, s32 time) {
    SnakeOwnSet(0x4302);
    if (time == 0) {
        SnakeSetPose(self, 2);
        SnakeSharedSet(0x400);
        if (self->mCrawls == 0) {
            SnakeSetMotion(self, lbl_80580B64->x410_[kHitLiesOnBack], 0, 6);
        } else {
            SnakeSetMotion(self, lbl_80580B64->x410_[kHitLiesOnFront], 0, 6);
        }
        self->mHeight = lbl_7F485D54[0];
        SnakeOwnSet(0x2000000000LL);
    }
    fn_7F02407C(&self->mControl, 248.0f);
    fn_7F29800C(self, 500.0f);
    if (self->xa70_ == 0) {
        if (fn_7F297DBC(self, 200.0f, 0.0f) == 0) {
            self->xa70_ = 1;
        }
    }
    self->xa70_++;
    if ((self->mPad->mButtons & kPadDirections) || (self->mPad->mPressed & (kPadTriangle | kPadCircle | kPadCross | kPadSquare))) {
        self->xa70_ += 4;
        SnakeSetUnhurt(self, 0);
        if (SnakeHasRoomAbove(self, 2000.0f) == 0) {
            SnakeBeginAct(self, SnakeLieAct);
            SnakeSetUnhurt(self, 60);
        } else {
            SnakeBeginAct(self, SnakeGetUpAct);
        }
    }
}

/* He gets up. */
void SnakeGetUpAct(SnakeActor* self, s32 time) {
    SnakeOwnSet(0x4322);
    if (time == 0) {
        SnakeSharedClear(0x10);
        SnakeSetPose(self, 0);
        SnakeOwnSet(0x2000000000LL);
        if (self->mCrawls == 0) {
            if (self->mWeapon == 6 || self->mWeapon == 15 || self->mWeapon == 5 || self->mWeapon == 18) {
                SnakeSetMotion(self, 0x164, 0, 6);
            } else {
                SnakeSetMotion(self, lbl_80580B64->x410_[kHitUpFromBack], 0, 6);
            }
        } else {
            if (self->mWeapon == 6 || self->mWeapon == 15 || self->mWeapon == 5 || self->mWeapon == 18) {
                SnakeSetMotion(self, 0x165, 0, 6);
            } else {
                SnakeSetMotion(self, lbl_80580B64->x410_[kHitUpFromFront], 0, 6);
            }
        }
    }
    fn_7F02407C(&self->mControl, 248.0f);
    fn_7F29800C(self, 300.0f);
    if (self->mBody.mMotion->mLayers[0].mFlags & 4) {
        SnakeSharedClear(0x400);
        SnakeBeginAct(self, SnakeStandAct);
        SnakeSetUnhurt(self, 60);
        self->mCrawls = 0;
    }
}

/* xa80_: 1: he has looked for a way to lie */
void fn_7F2B3B08(SnakeActor* self) {
    if (!SnakeSharedHas(0x40)) {
        SnakeOwnSet2(0x4000);
        if (!SnakeSharedHas(0x420)) {
            fn_7F29800C(self, 400.0f);
        } else {
            fn_7F29800C(self, 600.0f);
        }
        if (self->xa80_ == 0 && self->mControl.x30_ == 0) {
            s32 walls = fn_7F297F08(self, 248.0f, 750.0f, 1100.0f, 1900.0f);

            if ((walls & 4) || (walls & 3)) {
                if (!SnakeSharedHas(0x420) || (walls & 4) || (walls & 3) == 3) {
                    s32 yaw = fn_7F297C78(self);

                    if (yaw >= 0) {
                        if (AngleBetween(self->mControl.mRotation.y, yaw) > 1200) {
                            yaw += 0x800;
                        }
                        self->mControl.mTurn.y = yaw;
                        self->mControl.x30_ = 60;
                    }
                    self->xa80_ = 1;
                } else if (fn_7F2971E0(self, self->mControl.mRotation.y, 500.0f)) {
                    SnakeOwnSet(0x2000000);
                }
            } else if (walls == 0) {
                if (fn_7F2971E0(self, self->mControl.mRotation.y, 500.0f)) {
                    SnakeOwnSet(0x2000000);
                }
            }
        } else if (self->xa80_ == 1 || fn_7F2971E0(self, self->mControl.mRotation.y, 500.0f)) {
            SnakeOwnSet(0x2000000);
        }
    }
    if (self->xf40_ == 0) {
        fn_7F02407C(&self->mControl, 248.0f);
    }
}

/* He dies. xa70_: 1: he lies still, xa74_: 1: the player no longer looks through his eyes */
void SnakeDieAct(SnakeActor* self, s32 time) {
    f32 heights[2];
    Vec4 at;
    s32 isHidden;

    HudFlagsSet(3);
    fn_7F290FF0(self);
    if (time == 0) {
        self->xa80_ = 0;
        if (!SnakeSharedHas(3)) {
            if (SnakeWeaponFlags(self) & 0x40) {
                SnakePutWeaponAway(self);
            }
            if (SnakeItemFlags(self) & 0xC) {
                SnakePutItemAway(self);
            }
        }
        if (SnakeSharedHas(2)) {
            SnakeSetMotion(self, lbl_80580B64->x410_[kHitDiesLow], 0, 6);
        } else if (SnakeSharedHas(0x420)) {
            if (self->mCrawls == 0) {
                heights[1] = 1000000.0f;
                SnakePartPlace(self, kHead, &at);
                if (fn_7F106A30(self->mControl.mMap, &at, 15, 0x10) & 2) {
                    fn_7F106FC0(heights);
                }
                if (heights[1] - self->mBody.mObject->mParts[kHead].mMatrix.mRow[3].y < 1500.0f) {
                    SnakeSetMotion(self, lbl_80580B64->x410_[kHitDiesLow], 0, 6);
                } else if (self->mControl.mAbove - self->mBody.mObject->mParts[0].mMatrix.mRow[3].y < 1500.0f) {
                    SnakeSetMotion(self, lbl_80580B64->x410_[kHitDiesLow], 0, 6);
                } else {
                    SnakeSetMotion(self, lbl_80580B64->x410_[kHitDiesOnBack], 0, 6);
                }
            } else {
                SnakeSetMotion(self, lbl_80580B64->x410_[kHitDiesOnFront], 0, 6);
            }
        } else if (SnakeInMapBox(self, 0x47BFE3)) {
            SnakeSharedSet(0x40);
            self->xf44_ = 249;
            self->mControl.mFlags |= 1;
            if (self->xf40_ == 1) {
                SnakeSetMotion(self, lbl_80580B64->x410_[kHitDiesAtWallSquat], 0, 6);
            } else {
                SnakeSetMotion(self, lbl_80580B64->x410_[kHitDiesAtWall], 0, 6);
            }
        } else {
            SnakeSetMotion(self, lbl_80580B64->x410_[kHitDies], 0, 6);
        }
        SnakeSetUnhurt(self, 0);
        if (SnakeSharedHas(3)) {
            ActorLink(self, fn_7F21E1A0(0, 0));
        }
    }
    fn_7F2B3B08(self);
    if (self->mBody.mHeight < 500.0f) {
        self->mLook.x = self->mSlope;
        SnakeOwnSet(1);
        self->mEye.y += 250.0f;
    }
    lbl_80580A90.y = self->mControl.mPosition.y;
    isHidden = 0;
    if (lbl_805577E8 != 0) {
        isHidden = 1;
    }
    if (SnakeSharedHas(3)) {
        if (fn_7F10B744(self->mControl.mMap, &self->mControl.mPosition, &self->mEye, 15, 0, 0)) {
            isHidden = 1;
        }
    }
    if (self->xa74_ == 0) {
        if (SnakeMotionPart(self) > 0.8f || isHidden == 1) {
            if (SnakeSharedHas(3)) {
                SnakeOwnSet2(2);
                if (SnakeWeaponFlags(self) & 0x40) {
                    SnakePutWeaponAway(self);
                }
                if (SnakeItemFlags(self) & 0xC) {
                    SnakePutItemAway(self);
                }
                SnakeOwnClear2(2);
            }
            SnakeEyesOff(self);
            if (!SnakeSharedHas(2)) {
                fn_7F21E1A0(-1, 0);
            }
            self->xa74_ = 1;
        }
    }
    if (!SnakeSharedHas(0x460)) {
        EaseFAllBy8(&self->mPush, &lbl_7F493220, 3);
    }
    if (self->xa70_ == 0) {
        if (self->mBody.mMotion->mLayers[0].mFlags & 4) {
            self->mBody.mMotion->mLayers[0].mFlags |= 2;
            self->mBody.mMotion->mLayers[1].mFlags |= 2;
            VibrationControlStart(&self->mVibration, -1, 0);
            PlayOverContinue(self);
            self->xa70_ = 1;
        }
    }
}

/* Four things that his arms do in one go (mUpperAct); xa78_: 1: what fn_7F29B468 looks for is there, 2: frame 35 is over. */
void fn_7F2B4264(SnakeActor* self, s32 time) {
    if (time == 0) {
        if (self->xf40_ == 1) {
            SnakeSetHighMotion(self, lbl_80580B64->mMotions[51], 4, kArmBones);
        } else {
            SnakeSetHighMotion(self, lbl_80580B64->mMotions[48], 4, kArmBones);
        }
    }
    fn_7F07AA5C(0, 0x8000000000000800LL);
    if (fn_7F29B468(self)) {
        self->xa78_ = 1;
    }
    if (SnakeHighFramePassed(self, 35)) {
        self->xa78_ = 2;
    }
    if ((self->mBody.mMotion->mLayers[1].mFlags & 4) || !SnakeSharedHas(0x40) || SnakeSharedHas(1)) {
        SnakeBeginUpperAct(self, NULL);
    }
}

void fn_7F2B438C(SnakeActor* self, s32 time) {
    if (time == 0) {
        SnakeSetHighMotion(self, lbl_80580B64->mMotions[47], 4, kArmBones);
    }
    fn_7F07AA5C(0, 0x8000000000000800LL);
    if (fn_7F29B468(self)) {
        self->xa78_ = 1;
    }
    if (SnakeHighFramePassed(self, 35)) {
        self->xa78_ = 2;
    }
    if ((self->mBody.mMotion->mLayers[1].mFlags & 4) || !SnakeSharedHas(0x40) || SnakeSharedHas(1)) {
        SnakeBeginUpperAct(self, NULL);
    }
}

void fn_7F2B4484(SnakeActor* self, s32 time) {
    if (time == 0) {
        SnakeSetHighMotion(self, lbl_80580B64->mMotions[49], 4, kArmBones);
    }
    fn_7F07AA5C(0, 0x8000000000000800LL);
    if (fn_7F29B468(self)) {
        self->xa78_ = 1;
    }
    if ((self->mBody.mMotion->mLayers[1].mFlags & 4) || !SnakeSharedHas(0x40) || SnakeSharedHas(1)) {
        SnakeBeginUpperAct(self, NULL);
    }
}

void fn_7F2B4560(SnakeActor* self, s32 time) {
    if (time == 0) {
        if (self->xf40_ == 1) {
            SnakeSetHighMotion(self, lbl_80580B64->mMotions[52], 4, kArmBones);
        } else {
            SnakeSetHighMotion(self, lbl_80580B64->mMotions[50], 4, kArmBones);
        }
    }
    fn_7F07AA5C(0, 0x8000000000000800LL);
    if (fn_7F29B468(self)) {
        self->xa78_ = 1;
    }
    if ((self->mBody.mMotion->mLayers[1].mFlags & 4) || !SnakeSharedHas(0x40) || SnakeSharedHas(1)) {
        SnakeBeginUpperAct(self, NULL);
    }
}

/* x424_: how many times the motion still plays, x430_: what he does afterwards, x434_: how it goes. */
void fn_7F2B466C(SnakeActor* self, s32 time) {
    SnakeActor* snake = lbl_80580B64;
    s32 isDone = 0;
    s32 number = 0;
    f32 kind;
    s32 frames;
    f32 highest, lowest;

    if (snake->x430_ == 4) {
        number = 5;
    }
    kind = number;
    if (time == 0) {
        SnakeNameAct(self, "ForceAct");
        SnakeEyesOff(self);
        self->mControl.mRotation.x = 0;
        self->mControl.mTurn.x = 0;
        if (!(snake->x434_ & 0x100)) {
            SnakeSetMotionFile(self, snake->mMotionFile);
        } else if (self->xfb4_ != self->xf80_) {
            SnakeSetMotionFile(self, self->xf80_);
        }
        if (SnakeWeaponFlags(self) & 0x40) {
            SnakePutWeaponAway(self);
        }
        if (SnakeItemFlags(self) & 0xC) {
            if (!(SnakeItemFlags(self) & 8) || !(snake->x434_ & 0x8000)) {
                SnakePutItemAway(self);
            }
        }
        if (snake->x434_ & 1) {
            self->mControl.mFlags |= 1;
        }
        if (snake->x434_ & 2) {
            self->mControl.mFlags |= 2;
        }
        if (snake->x434_ & 4) {
            self->mControl.mFlags |= 0x10;
        }
        if (snake->x434_ & 0x1000) {
            SnakeOwnSet(0x10000140000LL);
        }
        frames = 6;
        if (snake->x434_ & 0x400) {
            frames = 0;
        }
        if (snake->x434_ & 0x800) {
            SnakeOwnSet(0x10000040000LL);
            if (!(snake->x434_ & 2)) {
                self->mControl.mFlags |= 0x80;
            }
        }
        snake->x434_ &= ~0x400;
        if (snake->x428_ >= 0) {
            if (AngleBetween(self->mControl.mRotation.y, snake->x428_) > 0x400) {
                frames = 0;
            }
            SnakeSetMotion(self, snake->x420_, 0, frames);
            self->mControl.mRotation.y = self->mControl.mTurn.y = snake->x428_;
        } else {
            SnakeSetMotion(self, snake->x420_, 0, frames);
        }
        TransformMake(&self->mControl.mPosition, &self->mControl.mRotation);
        TransformToObject(self->mBody.mObject);
        if (SnakeSharedHas(HAS_WINTER_SUIT)) {
            s16 stage = gState->x15b0_;

            if (IS_SNOWY(stage)) {
                s16 pieces = self->x30_ * 4;

                if (pieces > 0) {
                    SNOW_FALLS_OFF(pieces, 60);
                    self->x30_ = 0;
                }
                self->x32_ = 0;
            }
        }
    }
    if ((SnakeItemFlags(self) & 8) && (snake->x434_ & 0x8000)) {
        SnakeSharedSet(0x4000);
    }
    if (!(snake->x434_ & 0x40000)) {
        self->mControl.mStep.y = 0.0f;
    }
    if (!(snake->x434_ & 0x800) || time > 0) {
        BoneHeights(self, &highest, &lowest);
        self->xaf8_ = lowest - self->mControl.x38_[1];
        self->xafc_ = self->mControl.mPosition.y - lowest - self->mBody.mHeight;
    }
    if (snake->x434_ & 2) {
        SnakeFindGround(self);
    }
    if (snake->x434_ & 0x200) {
        SnakeSharedSet(0x40000000);
    }
    SnakeOwnSet(0x1000362);
    SnakeSharedSet(0x6000000);
    if (self->mBody.mMotion->mLayers[0].mFlags & 4) {
        snake->x424_--;
    }
    if (snake->x424_ <= 0 || (snake->x434_ & 0x80000000)) {
        if (snake->x434_ & 0x20000) {
            lbl_80580B24 = self->mControl.mPosition;
        }
        isDone = 1;
        snake->x434_ &= 0x7FFFFFFF;
        SnakeOwnSet(0x80);
        SnakeSetUnhurt(self, 4);
        if (snake->x430_ == 4) {
            SnakeSharedSet(0x1000);
            SnakeSharedClear(0x2000);
            SnakeOwnClear(0x80);
            SnakeSetUnhurt(self, 0);
            SnakeBeginAct(self, fn_7F2B5EE8);
            HudFlagsSet(3);
        } else if (snake->x430_ == 5) {
            self->mCrawls = 0;
            SnakeSharedSet(0x420);
            SnakeBeginAct(self, fn_7F2B37C4);
        } else if (snake->x430_ == 6) {
            self->mCrawls = 1;
            SnakeSharedSet(0x420);
            SnakeBeginAct(self, fn_7F2B37C4);
        } else if (snake->x430_ > 6) {
            SnakeOrder* found = NULL;
            SnakeOrder* order;

            for (order = lbl_80580ADC.mNext; order != NULL; order = order->mNext) {
                if (snake->x430_ == order->mNumber) {
                    found = order;
                    break;
                }
            }
            found->mRun(self, NULL, 0);
            if (found->mAct != NULL) {
                SnakeBeginAct(self, found->mAct);
            }
        } else if (snake->x430_ >= 0) {
            SnakeBeginAct(self, lbl_7F485D9C[snake->x430_]);
            SnakeOwnSet2(0x800);
            SnakeSetPose(self, snake->x430_ == 3 ? 2 : snake->x430_);
            SnakeOwnClear2(0x800);
        } else {
            SnakeBeginAct(self, lbl_7F485D9C[self->xf40_]);
        }
        SnakeFindPlace(self);
    }
    SnakeTellScript(self, kind, time, isDone);
}
