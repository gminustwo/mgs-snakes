#include "Engine/GameState.h"
#include "Engine/Matrix.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Pad.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Engine/VectorWork.h"
#include "Game/Bullet.h"
#include "Game/Items.h"
#include "Game/LimbSnow.h"
#include "Game/SnakeActor.h"
#include "Game/Status.h"
#include "Sdk/MTX.h"

/* Snake stands and walks: two of the things he does by himself (SnakeActor.mAct). */

#define PI 3.1415927f

enum {                                              /* places in SnakeActor.mMotions, by where they are used here */
    kMotionStands = 0,
    kMotionStandsReady = 1,                         /* an enemy is near (a guess) */
    kMotionSquats = 2,                              /* he can't stand up here (a guess) */
    kMotionWalks = 3,
    kMotionRuns = 4,
    kMotionWalksSlope = 8,
    kMotionArmsUp = 9,                              /* his arms while he runs up a slope, */
    kMotionArmsDown = 10,                           /* and down */
    kMotionBox = 11                                 /* with the status 0x400000000000 (a guess: in a cardboard box) */
};

enum { kArmBones = 0x1FFE };

static f32 sSlopeSpeed = 1.5f;                     /* how much faster his motion goes on a slope with one of mStatus2 */

extern s8 lbl_80580788;                             /* a walk that somebody else sets (a guess) */
extern s8 lbl_80580789;                             /* 1: the walk begins from standing */
extern s8 lbl_8058078A;                             /* 1: his motion begins once more (a guess) */

u8 fn_7F29E238(SnakeActor* self) {
    Vec4 normal;
    Vec4 turned;
    Vec4 ahead = { 0.0f, 0.0f, 1.0f, 1.0f };
    Matrix matrix;
    f32 angle;

    WallNormal(&normal, self->mControl.mFloor);
    angle = gState->mFacing;
    angle = PI * (angle / 2048.0f);
    MatrixTurnY(&kIdentity, &matrix, angle);
    MatrixApply(&matrix, &ahead, &turned);
    gVuVec = normal;
    gVuVec3 = turned;
    if (PSVECDotProduct((Vec*)&gVuVec, (Vec*)&gVuVec3) > 0.0f) {
        return 0;
    }
    return 1;
}

void SnakeStandAct(SnakeActor* self, s32 time) {
    f32 distance;
    s32 leans;

    SnakeSharedSet(0x100000000000LL);
    if (time == 0) {
        SnakeSetPose(self, 0);
        self->mActName = 0x42D644;
        if (self->xa70_ == 0) {
            fn_7F28FD90(self->xfac_, 3);
        }
    }
    if (fn_7F296350(self)) {
        SnakeSetMotion(self, lbl_80580B64->mMotions[kMotionSquats], 0, 6);
    } else if (!fn_7F29718C(self)) {
        SnakeSetMotion(self, lbl_80580B64->mMotions[kMotionStands], 0, 6);
    } else if (gState->x13e_ == 1 && self->mWeapon == 0) {
        distance = SnakeNearestTarget();
        if (distance < 4000.0f || SnakeStatus(0, 0x8000000001000000LL)) {
            SnakeSetMotion(self, lbl_80580B64->mMotions[kMotionStandsReady], 0, 6);
        } else if (self->mLowMotion == lbl_80580B64->mMotions[kMotionStandsReady] && distance < 6000.0f) {
            SnakeSetMotion(self, lbl_80580B64->mMotions[kMotionStandsReady], 0, 6);
        } else {
            SnakeSetMotion(self, lbl_80580B64->mMotions[kMotionStands], 0, 6);
        }
    } else {
        SnakeSetMotion(self, lbl_80580B64->mMotions[kMotionStands], 0, 6);
    }
    if (SnakeSharedHas(0x400000000LL)) {
        return;
    }
    if (SnakeSharedHas(1)) {
        fn_7F2994D4(self);
        if ((self->mPad->mPressed & kPadCross) && !fn_7F03C214(&self->mControl, 0xD1F5E4)) {
            SnakeBeginAct(self, SnakeSquatAct);
            return;
        }
    } else if (self->mPad->mButtons & kPadDirections) {
        if (!SnakeSharedHas(0x400000000000LL) && lbl_80580B64->x3fc_ == 0
            && AngleBetween(lbl_80580B64->mLeanYaw, lbl_80580B64->mGoalYaw) < 0x100) {
            leans = 0;
            if (AngleBetween(lbl_80580B64->mLeanYaw, self->mControl.mRotation.y + 0x800) < 0x100) {
                leans = 1;
            } else if (++self->xa74_ >= 6 && lbl_80580B64->mStickPush > 190) {
                leans = 1;
            }
            if (leans) {
                self->xb50_ = self->mPad->mButtons & kPadDirections;
                SnakeBeginAct(self, SnakeLeanAct);
                return;
            }
        } else {
            self->xa74_ = 0;
        }
        if (self->xa70_ != 0) {
            self->xa70_--;
            return;
        }
        if (self->mUpperAct != NULL) {
            if ((self->mPad->mButtons & (kPadCross | kPadCircle)) || (gWeaponFlags[self->mWeapon] & 0x2000)) {
                SnakeBeginActNamed(self, SnakeMoveAct, "StandRun");
            } else {
                fn_7F29A03C(self);
            }
        } else {
            s32 turn = AngleBetween(self->mControl.mTurn.y, lbl_80580B64->mGoalYaw);

            if (turn > 0x100) {
                self->xa70_ = turn / 1024 + 1;
            } else {
                SnakeBeginActNamed(self, SnakeMoveAct, "StandRun");
                return;
            }
            if (lbl_80580B64->mGoalYaw >= 0) {
                self->mControl.mTurn.y = lbl_80580B64->mGoalYaw;
            }
        }
    } else if ((self->mPad->mPressed & kPadCross) && !fn_7F03C214(&self->mControl, 0xD1F5E4)) {
        SnakeBeginAct(self, SnakeSquatAct);
        return;
    }
    SnakeTakeButtons(self);
}

void fn_7F29E7F4(SnakeActor* self) {
    fn_7F296518(self);
    if (self->mHighMotion == lbl_80580B64->mMotions[kMotionArmsDown]
        || self->mHighMotion == lbl_80580B64->mMotions[kMotionArmsUp]) {
        SnakeSetHighMotionAt(self, -1, 0, 6, kArmBones, 0.0f);
    }
}

void SnakeMoveAct(SnakeActor* self, s32 time) {
    s32 yaw;
    s32 speed;
    s32 frames = 6;
    f32 part;
    f32 length;
    s32 up;
    s32 down;
    f32 front;
    f32 back;

    if (time % 150 == 0 && SnakeSharedHas(0x2000000000LL) && lbl_80580B64->mStickPush > 180) {
        s16 stage = gState->x15b0_;

        if (stage == 2 || stage == 10 || stage == 11 || stage == 19 || stage == 23 || stage == 24 || stage == 25
            || stage == 26 || stage == 29 || stage == 30) {
            if (self->x30_ > 0) {
                NewLimbSnow(0, 0xF6D542, 0, 0x20, 4, 0x20, 0x50505037, 0x40404030, 10.0f, 10.0f, 30, 40, 40, 2);
                self->x30_--;
            }
            self->x32_ = 0;
        }
    }
    if (gState->x15b0_ == 2 && lbl_80580B64->mStickPush > 180 && lbl_80580788) {
        frames = 6;
    }
    SnakeSharedSet(0x180000000000LL);
    if (time == 0) {
        SnakeSetPose(self, 0);
        fn_7F28FD0C(self->xfac_, 1, -1, -1);
        self->xa80_ = -1;
    }
    if (fn_7F296350(self)) {
        fn_7F296440(self, 3);
    } else {
        fn_7F296518(self);
    }
    if (SnakeSharedHas(1)) {
        SnakeBeginAct(self, SnakeStandAct);
        return;
    }
    if (self->mUpperAct != NULL && !(self->mPad->mButtons & (kPadCross | kPadCircle)) && !(gWeaponFlags[self->mWeapon] & 0x2000)
        && !SnakeOwnHas(0x80000000000LL)) {
        if (self->xf60_ != NULL) {
            self->mControl.mRotation.y += self->mTurns[0].y;
            self->mControl.mTurn.y = self->mControl.mRotation.y;
        }
        fn_7F29E7F4(self);
        SnakeBeginAct(self, SnakeStandAct);
        return;
    }
    if ((self->mPad->mPressed & kPadCross) && !fn_7F03C214(&self->mControl, 0xD1F5E4)) {
        if (self->mLowMotion != lbl_80580B64->mMotions[kMotionWalks] && self->mLowMotion != lbl_80580B64->mMotions[kMotionWalksSlope]
            && (!(SnakeWeaponFlags(self) & 0x2000) || self->mUpperAct == NULL) && (self->mControl.mOnGround & 1)
            && !SnakeInMapBox(self, 0xCAF155) && !(fn_7F297C04(self, &self->mControl.mRotation) & 4)) {
            SnakeStopTurning(self);
            SnakeBeginUpperAct(self, NULL);
            SnakeBeginAct(self, SnakeRollAct);
            SnakeOwnSet(0x2000000);
        } else {
            SnakeBeginAct(self, SnakeSquatAct);
            self->xa70_ = 1;
        }
        fn_7F29E7F4(self);
        return;
    }
    if (self->mPad->mButtons & kPadDirections) {
        if (!SnakeSharedHas(0x400000000000LL) && lbl_80580B64->x3fc_ == 0
            && AngleBetween(lbl_80580B64->mLeanYaw, lbl_80580B64->mGoalYaw) < 0x100) {
            self->xb68_ = -1;
            if (lbl_80580B64->mStickPush > 190) {
                self->xa70_ += 2;
            } else {
                self->xa70_++;
            }
            if (self->xa70_ >= 12) {
                self->xb50_ = self->mPad->mButtons & kPadDirections;
                SnakeBeginAct(self, SnakeLeanAct);
                fn_7F29E7F4(self);
                return;
            }
        } else {
            self->xa70_ = 0;
            if (lbl_80580B64->mStickPush > 180) {
                yaw = SnakeYawAlong(lbl_80580B64->mGoalYaw);
            } else {
                yaw = lbl_80580B64->mGoalYaw;
            }
            if (self->xa80_ >= 0 && AngleBetween(self->xa80_, yaw) < 0x100) {
                self->mControl.mTurn.y = yaw;
            }
            self->xa80_ = yaw;
            if (self->mLowMotion != lbl_80580B64->mMotions[kMotionWalks] && self->mLowMotion != lbl_80580B64->mMotions[kMotionBox]
                && self->mLowMotion != lbl_80580B64->mMotions[kMotionWalksSlope]
                && self->mLowMotion != lbl_80580B64->mMotions[kMotionArmsUp]
                && self->mLowMotion != lbl_80580B64->mMotions[kMotionArmsDown]) {
                SnakeTiltInTurn(self);
            } else {
                self->mControl.mTurn.z = 0;
            }
        }
    } else {
        SnakeBeginAct(self, SnakeStandAct);
        fn_7F29E7F4(self);
        lbl_80580789 = 1;
        return;
    }
    if (self->xa74_ == 0) {
        self->xa74_ = 1;
        part = 0.0f;
    } else {
        part = (self->mBody.mMotion->mLayers[0].mTime + self->mBody.mMotion->mLayers[0].mUnit)
            / self->mBody.mMotion->mLayers[0].mLength;
    }
    if (lbl_80580789 == 0) {
        fn_7F110BF4(self->mBody.mMotion, 5.0f);
        if (lbl_8058078A) {
            SnakeSetLayer(self, lbl_80580B64->mMotions[kMotionRuns], 1, 6, 0, 5.0f);
            lbl_8058078A = 0;
        }
    }
    if (SnakeSharedHas(0x400000000000LL)) {
        SnakeSetMotion(self, lbl_80580B64->mMotions[kMotionBox], 0, 6);
        if (gState->x13e_ == 1) {
            fn_7F110BF4(self->mBody.mMotion, 10.0f);
        }
        SnakeSharedSet(0x100000000000000LL);
        SnakeOwnSet(0x20);
        speed = 1;
    } else if ((speed = SnakePushStrength(self)) != 0) {
        if (!fn_7F29718C(self)) {
            if (speed == 1) {
                SnakeSetMotionAt(self, lbl_80580B64->mMotions[kMotionWalksSlope], 6, part);
            } else {
                if (self->mStatus2 & 0x10000) {
                    up = 0x2E;
                    down = 0x2F;
                    length = 5.0f * sSlopeSpeed;
                } else {
                    up = 0x2C;
                    down = 0x2D;
                    length = 5.0f;
                }
                if (fn_7F29E238(self)) {
                    if (self->mLowMotion != up) {
                        SnakeSetMotionAt(self, up, 6, part);
                    }
                    if (self->mHighMotion == -1 && self->mUpperAct != fn_7F2AB418
                        && lbl_80580B64->mMotions[kMotionArmsUp] != 0x2C) {
                        SnakeSetHighMotionAt(self, lbl_80580B64->mMotions[kMotionArmsUp],
                                    self->mBody.mMotion->mLayers[0].mLength * part / 5.0f, 6, kArmBones, 0.0f);
                        SnakeOwnSet(0x20000000000LL);
                    }
                } else {
                    if (self->mLowMotion != down) {
                        SnakeSetMotionAt(self, down, 6, part);
                    }
                    if (self->mHighMotion == -1 && self->mUpperAct != fn_7F2AB418
                        && lbl_80580B64->mMotions[kMotionArmsDown] != 0x2D) {
                        SnakeSetHighMotionAt(self, lbl_80580B64->mMotions[kMotionArmsDown],
                                    self->mBody.mMotion->mLayers[0].mLength * part / 5.0f, 6, kArmBones, 0.0f);
                        SnakeOwnSet(0x20000000000LL);
                    }
                }
                fn_7F110BF4(self->mBody.mMotion, length);
            }
        } else if (lbl_80580788) {
            if (speed == 1) {
                SnakeSetMotionAt(self, lbl_80580B64->mMotions[kMotionWalks], 6, part);
            } else {
                SnakeSetMotionAt(self, lbl_80580B64->mMotions[kMotionWalks], frames, part);
                self->mBody.mMotion->mLayers[0].mSpeed = 10.0f;
                if (lbl_80580789) {
                    SnakeSetLayer(self, lbl_80580B64->mMotions[kMotionRuns], 1, 6, kArmBones, 5.0f);
                    lbl_80580789 = 0;
                }
            }
        } else if (speed == 1) {
            SnakeSetMotionAt(self, lbl_80580B64->mMotions[kMotionWalks], 6, part);
        } else {
            SnakeSetMotionAt(self, lbl_80580B64->mMotions[kMotionRuns], 6, part);
        }
        if (speed == 1 || time < 60) {
            SnakeSharedSet(0x100000000000000LL);
        } else {
            SnakeSharedSet(0x200000000000000LL);
        }
    }
    if (!SnakeSharedHas(0x400000000000LL)) {
        if (speed == 1) {
            if (SnakeSharedHas(0x2000000000LL)) {
                fn_7F28FD0C(self->xfac_, 0, 13, 42);
            } else {
                fn_7F28FD0C(self->xfac_, 0, 16, 46);
            }
        } else if (speed == 2) {
            if (SnakeSharedHas(0x2000000000LL)) {
                fn_7F28FD0C(self->xfac_, 0, 30, 10);
            } else {
                fn_7F28FD0C(self->xfac_, 0, 37, 17);
            }
        }
    }
    SnakeTakeButtons(self);
    {
        Vec4 way = { 0.0f, 0.0f, 0.0f, 0.0f };
        Vec4 at;

        SnakeBonesReach(self, &front, &back, 0x1000);
        front += 250.0f;
        at = self->mControl.mPosition;
        at.y = SnakePartHeight(self, 12);
        if (SnakeFindWall(self->mControl.mMap, &at, &lbl_7F493220, &self->mControl.mRotation, 12, 0x10, 0, front)) {
            way.z = VecDistance(&at, &lbl_80580B64->mFacedAt) - front;
            TransformMake(&self->mControl.mPosition, &self->mControl.mRotation);
            TransformDirections(&way, &way, 1);
            fn_7F296FF4(self, &way);
        }
    }
}
