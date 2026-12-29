#include "Engine/Ease.h"
#include "Engine/Math.h"
#include "Engine/Matrix.h"
#include "Engine/Pad.h"
#include "Engine/System.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/AimTarget.h"
#include "Game/Bullet.h"
#include "Game/CameraWork.h"
#include "Game/Ground.h"
#include "Game/HudFlags.h"
#include "Game/Items.h"
#include "Game/MapBoxes.h"
#include "Game/SnakeActor.h"
#include "Game/SnakeOrder.h"
#include "Game/Status.h"
#include "Sdk/MTX.h"

/* Snake leans on a wall and looks round its end, steps out to shoot, or throws a grenade from there; standing and squatting. Parts of one
 * long source file with what is before and after them. */

enum { kLeft, kRight };             /* SnakeActor.mCornerSide (a guess which is which) */

enum {                              /* places in the lists of motions below, by where they are used here */
    kLeans = 0,                     /* he only turns his head (a guess) */
    kCameraOnly = 1,
    kNoLook = 2,
    kLooks = 3,
    kStays = 4,
    kComesBack = 5,
    kStepsOut = 6,
    kStepsBack = 8
};

enum {                              /* SnakeActor.xa70_ while he looks round the corner */
    kPhaseOut = 0,
    kPhaseThere = 1,
    kPhaseBack = 2,
    kPhaseCamera = 3,
    kPhaseNothing = 4,
    kPhaseLeans = 5
};

enum { kAimOut = 0, kAimAims = 1, kAimBack = 2, kAimHit = 3 };      /* and while he shoots from there */

enum { kThrowDraws = 0, kThrowHolds = 1, kThrowThrows = 2 };        /* SnakeActor.xa78_ of the grenade */

enum {                              /* places in SnakeActor.mMoreMotions */
    kMoreAims = 0,
    kMoreRight = 8,                 /* a grenade to the right: he draws it, */
    kMoreRightNear = 9,             /* throws it, */
    kMoreRightFar = 10,
    kMoreRightHolds = 11,           /* holds it */
    kMoreLeft = 12,                 /* and to the left */
    kMoreLeftNear = 13,
    kMoreLeftFar = 14,
    kMoreLeftHolds = 15
};

enum { kMotionSquatsAims = 12 };    /* of SnakeActor.mMotions */
enum { kLayerDone = 4 };            /* MotionLayer.mFlags */
enum { kArmBones = 0x1FFE, kAllBones = 0xFFFFFF };
enum { kWeaponMagazine = 16 };      /* of gWeaponNames: an empty one, to throw */
enum { kWeaponRound = 0x2000 };     /* SnakeWeapon.mFlags: he shoots round corners with it */
enum { kSnakeHead = 12 };

static void fn_7F2A6D10(SnakeActor* self, s32 time);               /* throws a grenade to the right, */
static void fn_7F2A71FC(SnakeActor* self, s32 time);               /* and to the left */

/* The places in SnakeActor.mMotions for each corner */
static s32 sLeft[9] = { 17, 23, 19, 24, 25, 26, 31, 0, 32 };
static s32 sRight[9] = { 17, 27, 20, 28, 29, 30, 33, 0, 34 };
static s32 sLeftSquats[9] = { 18, 35, 21, 37, 38, 39, 43, 0, 44 };
static s32 sRightSquats[9] = { 18, 36, 22, 40, 41, 42, 45, 0, 46 };

static s32* sCornerMotions[4] = { sLeft, sRight, sLeftSquats, sRightSquats };
static SnakeAct sCornerAims[4] = { fn_7F2A6C18, fn_7F2A6C54, fn_7F2A6C94, fn_7F2A6CD4 };

static void CornerMotion(SnakeActor* self, s32 which, s32 frames, f32 part) {
    SnakeSetMotionAt(self, lbl_80580B64->mMotions[sCornerMotions[lbl_80580B64->mCornerSide + lbl_80580B64->mCornerSquats * 2][which]], frames,
                part);
}

static s32 CornerCanAim(SnakeActor* self) {
    if (lbl_80580B64->mMotions[sCornerMotions[lbl_80580B64->mCornerSide + lbl_80580B64->mCornerSquats * 2][kStepsOut]] != 371
        && lbl_80580B64->mFacedBox != NULL && !(lbl_80580B64->mFacedBox->mFlags & 2 << lbl_80580B64->mCornerSide)) {
        return 1;
    }
    return 0;
}

/* The button that looks to that side. */
static s32 CornerButton(SnakeActor* self, s32 isNew) {
    s32 button = 0x400000;

    if (lbl_80580B64->mCornerSide == kLeft) {
        button = 0x200000;
    }
    if (isNew) {
        return self->mPad->mPressed & button;
    }
    return self->mPad->mButtons & button;
}

static void CornerAim(SnakeActor* self) {
    SnakeBeginAct(self, sCornerAims[lbl_80580B64->mCornerSide + lbl_80580B64->mCornerSquats * 2]);
}

static void CornerLook(SnakeActor* self, s32 time) {
    Vec4 way;
    f32 height;
    f32 length;
    s32 can;
    s32 pose = self->xf40_;
    s32 walls;

    if (pose == 0) {
        height = 1248.0f;
    } else {
        height = 748.0f;
    }
    SnakeOwnSet(0x1002);
    if (pose == 1) {
        SnakeOwnSet(0x20000000);
    }
    if (time == 0) {
        HudFlagsSet(0x1000000);
        SnakeEyesOff(self);
        if (self->xa70_ > 0) {
            self->xa80_ = self->xa70_;
        } else {
            s32 flags;

            can = CornerHasView(lbl_80580B64->mCornerSide);
            SnakeCornerReset(self);
            length = fn_7F295BFC(self, lbl_80580B64->mCornerSide, &way);
            fn_7F295E98(self, &way, lbl_80580B64->mCornerSide, length);
            if (can && lbl_80580B64->mFacedBox != NULL) {
                flags = lbl_80580B64->mFacedBox->mFlags;
                if (lbl_80580B64->mCornerSide == kLeft) {
                    flags >>= 2;
                }
                if (flags & 0x300) {
                    if (flags & 0x100) {
                        self->xa70_ = kPhaseCamera;
                        CornerMotion(self, kCameraOnly, 6, 0.0f);
                    } else if (length <= 450.0f) {
                        self->xa70_ = kPhaseOut;
                        CornerMotion(self, kLooks, 6, 0.0f);
                        lbl_80580B64->mCornerAt = self->mControl.mPosition;
                    } else {
                        self->xa70_ = kPhaseNothing;
                        CornerMotion(self, kNoLook, 6, 0.0f);
                    }
                    goto ready;
                }
            }
            self->xa70_ = kPhaseOut;
            self->xa80_ = 0;
            self->xa74_ = fn_7F295CC8(self, lbl_80580B64->mCornerSide, 450.0f, height);
            if (self->xa74_ == 0) {
                if (!can) {
                    if (length <= 450.0f) {
                        self->xa70_ = kPhaseLeans;
                        CornerMotion(self, kLeans, 6, 0.0f);
                    } else {
                        self->xa70_ = kPhaseNothing;
                        CornerMotion(self, kNoLook, 6, 0.0f);
                    }
                } else {
                    if (length > 462.0f) {
                        self->xb20_.w = 0.0f;
                    }
                    self->xa70_ = kPhaseOut;
                    CornerMotion(self, kLooks, 6, 0.0f);
                    lbl_80580B64->mCornerAt = self->mControl.mPosition;
                }
            } else if (length <= 450.0f) {
                if (!can) {
                    self->xa70_ = kPhaseLeans;
                    CornerMotion(self, kLeans, 6, 0.0f);
                } else {
                    self->xa70_ = kPhaseCamera;
                    CornerMotion(self, kCameraOnly, 6, 0.0f);
                }
            } else if (fn_7F295CC8(self, lbl_80580B64->mCornerSide, length, height)) {
                if (!can) {
                    self->xa70_ = kPhaseNothing;
                    CornerMotion(self, kNoLook, 6, 0.0f);
                } else {
                    self->xa70_ = kPhaseCamera;
                    CornerMotion(self, kCameraOnly, 6, 0.0f);
                }
            } else {
                self->xa70_ = kPhaseNothing;
                CornerMotion(self, kNoLook, 6, 0.0f);
            }
        }
    }
ready:
    switch (self->xa70_) {
    case kPhaseOut:
        if (SnakeMotionPart(self) < 0.8f) {
            if (lbl_80580B64->mCornerSide == kLeft) {
                if (self->mPad->mPressures[10] > 0xA0) {
                    fn_7F110BF4(self->mBody.mMotion, 10.0f);
                } else {
                    fn_7F110BF4(self->mBody.mMotion, 5.0f);
                }
            } else {
                if (self->mPad->mPressures[11] > 0xA0) {
                    fn_7F110BF4(self->mBody.mMotion, 10.0f);
                } else {
                    fn_7F110BF4(self->mBody.mMotion, 5.0f);
                }
            }
        }
        if (lbl_80580B64->mCornerSide == kLeft && (SnakeWeaponFlags(self) & kWeaponRound) && SnakeFrame(self) > 20) {
            self->mWeaponState |= 0x60000;
        }
        if (self->mBody.mMotion->mLayers[0].mFlags & kLayerDone) {
            CornerMotion(self, kStays, 6, 0.0f);
            self->xa70_++;
            self->xa74_ = 0;
        }
        if (self->xa4c_ > 16) {
            CornerViewMove(self, lbl_80580B64->mCornerSide);
        }
        if ((self->mPad->mPressed & kPadSquare) && CornerCanAim(self) && !fn_7F295DD0(self, lbl_80580B64->mCornerSide)) {
            CornerAim(self);
            return;
        }
        break;
    case kPhaseThere:
        if (self->xa4c_ > 16 || self->xa80_ != 0) {
            CornerViewMove(self, lbl_80580B64->mCornerSide);
        }
        if (lbl_80580B64->mCornerSide == kRight) {
            SnakeOwnSet(0x400000000LL);
        } else {
            SnakeOwnSet(0x800000000LL);
        }
        if (lbl_80580B64->mCornerSide == kLeft && (SnakeWeaponFlags(self) & kWeaponRound)) {
            self->mWeaponState |= 0x60000;
        }
        if (++self->xa74_ > 16) {
            fn_7F290C50(kSnakeHead);
        }
        if ((self->mPad->mPressed & kPadSquare) && CornerCanAim(self) && !fn_7F295DD0(self, lbl_80580B64->mCornerSide)) {
            CornerAim(self);
            return;
        }
        if ((SnakeWeaponFlags(self) & kWeaponRound) && (self->mPad->mPressed & kPadSquare) && AmmoCount(self->mWeapon) > 0) {
            if (lbl_80580B64->mCornerSide == kRight) {
                SnakeBeginAct(self, fn_7F2A6D10);
            } else {
                SnakeBeginAct(self, fn_7F2A71FC);
            }
            return;
        }
        break;
    case kPhaseBack:
        if (self->xa4c_ > 16 || self->xa80_ != 0) {
            CornerViewBack(self);
        }
        if (lbl_80580B64->mCornerSide == kLeft && (SnakeWeaponFlags(self) & kWeaponRound) && SnakeFrame(self) < 14) {
            self->mWeaponState |= 0x60000;
        }
        SnakeOwnSet(0x2000000);
        {
            Vec4 back = self->mControl.mPosition;

            EaseFAllBy8(&back, &lbl_80580B64->mCornerAt, 3);
            PSVEC4Subtract(&back, &self->mControl.mPosition, &back);
            self->mControl.mStep.x = back.x;
            self->mControl.mStep.z = back.z;
        }
        if ((self->mBody.mMotion->mLayers[0].mFlags & kLayerDone)
            || (!CornerButton(self, 0) && !(self->mPad->mButtons & kPadDirections))) {
            SnakeOwnClear(0x1000);
            SnakeOwnSet(0x100000000000LL);
            if (lbl_80580B64->mCornerSquats == 0) {
                SnakeBeginAct(self, SnakeLeanAct);
            } else {
                SnakeBeginAct(self, SnakeLeanSquatAct);
            }
            HudFlagsClear(0x1000000);
            self->mControl.mStep.x = lbl_80580B64->mCornerAt.x - self->mControl.mPosition.x;
            self->mControl.mStep.z = lbl_80580B64->mCornerAt.z - self->mControl.mPosition.z;
        }
        break;
    case kPhaseCamera:
        if (self->xa4c_ > 16 || self->xa80_ != 0) {
            CornerViewMove(self, lbl_80580B64->mCornerSide);
        }
        break;
    case kPhaseNothing:
        self->mActTime = 0;
        self->xa70_ = kPhaseNothing;
        walls = fn_7F2972BC(self, &self->mControl.mRotation, 440.0f, 440.0f, 750.0f);
        if (walls & 1) {
            SnakeOwnSet(0x2040000);
            EaseFAllBy4(&self->mControl.mStep, &self->mSidePushes[1], 3);
        } else if (walls & 2) {
            SnakeOwnSet(0x2040000);
            EaseFAllBy4(&self->mControl.mStep, &self->mSidePushes[0], 3);
        }
        break;
    case kPhaseLeans:
        break;
    }
    if (!CornerButton(self, 0) || !SnakeSharedHas(0x40000000000LL)) {
        if (self->xa70_ >= kPhaseCamera) {
            SnakeOwnClear(0x1000);
            SnakeOwnSet(0x100000000000LL);
            if (lbl_80580B64->mCornerSquats == 0) {
                SnakeBeginAct(self, SnakeLeanAct);
            } else {
                SnakeBeginAct(self, SnakeLeanSquatAct);
            }
            HudFlagsClear(0x1000000);
        } else if (self->xa70_ == kPhaseOut) {
            MotionLayer* layer = self->mBody.mMotion->mLayers;

            CornerMotion(self, kComesBack, 6, 1.0f - (layer->mTime + layer->mUnit) / layer->mLength);
            fn_7F110BF4(self->mBody.mMotion, 10.0f);
            self->xa70_ = kPhaseBack;
        } else if (self->xa70_ == kPhaseThere) {
            CornerMotion(self, kComesBack, 6, 0.0f);
            fn_7F110BF4(self->mBody.mMotion, 10.0f);
            self->xa70_++;
        }
    }
    if (self->xa70_ == kPhaseNothing) {
        self->xa70_ = -1;
    }
}

void fn_7F2A5FD0(SnakeActor* self, s32 time) {
    lbl_80580B64->mCornerSide = kLeft;
    lbl_80580B64->mCornerSquats = 0;
    CornerLook(self, time);
}

void fn_7F2A600C(SnakeActor* self, s32 time) {
    lbl_80580B64->mCornerSide = kRight;
    lbl_80580B64->mCornerSquats = 0;
    CornerLook(self, time);
}

void fn_7F2A604C(SnakeActor* self, s32 time) {
    lbl_80580B64->mCornerSide = kLeft;
    lbl_80580B64->mCornerSquats = 1;
    CornerLook(self, time);
}

void fn_7F2A608C(SnakeActor* self, s32 time) {
    lbl_80580B64->mCornerSide = kRight;
    lbl_80580B64->mCornerSquats = 1;
    CornerLook(self, time);
}

/* While he steps out he turns to the enemy he aims at, or along a wall that is in front of him there. */
static void CornerTurnOut(SnakeActor* self) {
    Angles turn;
    s16 yaw, goal;

    if (SnakeFrame(self) <= 10) {
        return;
    }
    yaw = self->mControl.mRotation.y;
    goal = self->mControl.mTurn.y;
    self->mControl.mRotation.y = yaw + 0x800;
    fn_7F2AACF8(self, self->xa92_);
    turn.x = turn.z = 0;
    turn.y = AngleWay(self->mControl.mRotation.y, self->mControl.mTurn.y);
    self->mControl.mRotation.y = yaw;
    self->mControl.mTurn.y = goal;
    if (self->xf60_ != NULL) {
        fn_7F297100(self, &turn, 0);
        if (!(self->mBody.mMotion->mLayers[0].mFlags & kLayerDone)) {
            self->mTurnGoals[12].x *= -1;
            self->mTurnGoals[4].x *= -1;
            self->mTurnGoals[8].x *= -1;
        } else {
            self->mTurns[12].x *= -1;
            self->mTurns[4].x *= -1;
            self->mTurns[8].x *= -1;
        }
        self->xa92_ = 0;
    } else if (AbsF(self->xb20_.w) > 0.1f) {
        ControlWall wall;
        Vec4 from;
        Vec4 normal;
        Vec4 way;
        Vec4 to = { 0.0f, 0.0f, 2000.0f, 0.0f };
        Angles angles;

        from = self->xb20_;
        from.y = self->mBody.mObject->mParts[kSnakeHead].mMatrix.mRow[3].y;
        angles.x = 0;
        angles.y = self->mControl.mRotation.y + 0x800;
        angles.z = 0;
        TransformMake(&from, &angles);
        TransformPoints(&to, &to, 1);
        if (fn_7F10B744(self->mControl.mMap, &from, &to, 0xC, 0x84, 0)) {
            fn_7F10B784(&wall, NULL);
            fn_7F10B7A4(&way);
            WallNormal(&normal, &wall);
            VecNormalize(&normal, &normal);
            PSVEC4Scale(&normal, &normal, PSVECDotProduct(&normal, &way));
            PSVEC4Subtract(&way, &normal, &way);
            PSVEC4Add(&from, &way, &to);
            turn.x = turn.z = 0;
            turn.y = AngleWay(angles.y, VecYaw(&way));
            if (turn.y > -0x300 && turn.y < 0x300) {
                fn_7F297100(self, &turn, 0);
            }
        }
    }
}

/* He is out and begins to aim. */
static void CornerBeginAim(SnakeActor* self) {
    SnakeWeapon* kind = self->mWeaponKind;
    SnakeAct act = kind->xc_;

    if (!(kind->mFlags & 0x400)) {
        SnakeBeginUpperAct(self, act);
    }
    self->xb20_.w = 0.0f;
    if (self->xf40_ == 0) {
        SnakeSetMotion(self, lbl_80580B64->mMoreMotions[kMoreAims], 0, 6);
    } else {
        SnakeSetMotion(self, lbl_80580B64->mMotions[kMotionSquatsAims], 0, 6);
        SnakeSetHighMotion(self, lbl_80580B64->mMoreMotions[kMoreAims], 6, kArmBones);
    }
    self->xa74_ = self->mControl.mTurn.y - self->mTurns[0].y;
    self->mTurnGoals[0] = gNoAngles;
    self->mTurns[0] = gNoAngles;
}

/* Back again: his body turns to where he stood at once, and the pose he comes from is turned the other way. */
static void CornerTurnBack(SnakeActor* self) {
    Vec4 way;
    Angles turn;
    Vec4* pose;
    s32 i;

    turn.x = turn.z = 0;
    turn.y = AngleWay(self->xa74_, self->mControl.mRotation.y);
    self->mTurnGoals[0] = turn;
    self->mTurns[0] = turn;
    self->mBody.mMotion->mTurnedBones |= 1;
    self->mControl.mTurn.y = self->xa74_;
    self->mControl.mRotation.y = self->xa74_;
    AnglesToTurn(&turn, &way);
    pose = self->mBody.mMotion->x38_;
    for (i = self->mBody.mMotion->mBoneCount; i > 0; i--) {
        fn_7F113AB0(pose, &way, pose);
        pose++;
    }
    self->mBody.mMotion->x20_ = 0;
    self->mBody.mMotion->mLayers[0].x14_ = 0;
    self->mBody.mMotion->mLayers[1].x14_ = 0;
}

static void CornerShoot(SnakeActor* self, s32 time) {
    SnakeOwnSet(0x21300);
    SnakeOwnSet2(2);
    SnakeSharedSet(0x4000000000000LL);
    if (time == 0) {
        SnakeEyesOff(self);
        HudFlagsSet(0x1000000);
        CornerMotion(self, kStepsOut, 6, 0.0f);
        SnakeSetUnhurt(self, 0);
        self->xa90_ = self->mWeapon;
        self->xa92_ = 1;
    }
    if (self->mWeapon != self->xa90_) {
        SnakeEndUnhurt(self);
        SnakeLeanReset(self);
        if (lbl_80580B64->mCornerSquats == 0) {
            SnakeBeginAct(self, SnakeStandAct);
        } else {
            SnakeBeginAct(self, SnakeSquatAct);
        }
        SnakeBeginUpperAct(self, NULL);
        return;
    }
    switch (self->xa70_) {
    case kAimOut:
        SnakeSharedSet(0x80000000000LL);
        CornerViewMove(self, lbl_80580B64->mCornerSide);
        SnakeOwnSet(2);
        if (AbsF(self->xb20_.w) > 0.1f) {
            f32 x, z;

            SnakeOwnSet(0x2040000);
            x = EaseFBy16(self->mControl.mPosition.x, self->xb20_.x);
            z = EaseFBy16(self->mControl.mPosition.z, self->xb20_.z);
            self->mControl.mStep.x = x - self->mControl.mPosition.x;
            self->mControl.mStep.z = z - self->mControl.mPosition.z;
        }
        if (self->mPad->mPressed & kPadSquare) {
            self->xa74_ = 1;
        }
        CornerTurnOut(self);
        if (self->mBody.mMotion->mLayers[0].mFlags & kLayerDone) {
            SnakeSetUnhurt(self, 0x20);
            CornerBeginAim(self);
            self->xa70_++;
        }
        break;
    case kAimAims:
        CornerViewMove(self, lbl_80580B64->mCornerSide);
        if (self->xf9c_ == 0 && !SnakeSharedHas(0x200)) {
            SnakeTakeButtons(self);
        }
        if (self->mUpperAct == NULL) {
            if (SnakeSharedHas(0x200)) {
                SnakeSetUnhurt(self, 0);
                SnakeOwnSet(0x10);
                if (gFrames & 1) {
                    SnakeSetMotion(self, lbl_80580B64->x410_[6], 0, 6);
                } else {
                    SnakeSetMotion(self, lbl_80580B64->x410_[7], 0, 6);
                }
                SnakeSharedClear(0x200);
                self->xf9c_ = 1;
                self->xa70_ = kAimHit;
            } else if (SnakeSharedHas(1) || (self->mHitFlags & 1)) {
                SnakeLeanReset(self);
                if (lbl_80580B64->mCornerSquats == 0) {
                    SnakeBeginAct(self, SnakeStandAct);
                } else {
                    SnakeBeginAct(self, SnakeSquatAct);
                }
                if (self->mHitFlags & 1) {
                    SnakeSharedSet(0x400000000LL);
                    self->mHitFlags &= ~1;
                }
                self->mControl.mTurn.y = self->mControl.mRotation.y = FirstPersonPitch[0].y;
                return;
            } else {
                self->xa70_++;
                SnakeBeginUpperAct(self, NULL);
                CornerMotion(self, kStepsBack, 6, 0.0f);
                SnakeOwnSet(2);
                CornerTurnBack(self);
                SnakeSetUnhurt(self, 0x30);
                return;
            }
        } else if (SnakeSharedHas(1)) {
            SnakeOwnSet(0x2008);
            fn_7F2994D4(self);
        }
        if (self->xa60_ < 8) {
            fn_7F2AACF8(self, self->xa92_);
        }
        SnakeOwnClear(0x100);
        break;
    case kAimBack:
        CornerViewBack(self);
        SnakeOwnSet(2);
        if (self->mWeapon == 1 && self->mHighMotion != -1
            && SnakeFrame(self) >= (s32)(self->mBody.mMotion->mLayers[0].mLength / 5.0f) - 7) {
            SnakeSetHighMotion(self, -1, 6, kArmBones);
        }
        if (self->mBody.mMotion->mLayers[0].mFlags & kLayerDone) {
            SnakeOwnClear(0x21000);
            if (self->mPad->mButtons & kPadDirections) {
                CornerMotion(self, kLeans, 0, 0.0f);
                self->mControl.mTurn.y = lbl_80580B64->mLeanYaw + 0x800;
                self->mControl.mRotation.y = self->mControl.mTurn.y;
                SnakeOwnSet(0x100000000000LL);
                if (lbl_80580B64->mCornerSquats == 0) {
                    SnakeBeginAct(self, SnakeLeanAct);
                } else {
                    SnakeBeginAct(self, SnakeLeanSquatAct);
                }
            } else {
                SnakeLeanReset(self);
                if (lbl_80580B64->mCornerSquats == 0) {
                    SnakeBeginAct(self, SnakeStandAct);
                } else {
                    SnakeBeginAct(self, SnakeSquatAct);
                }
            }
            HudFlagsClear(0x1000000);
        }
        break;
    case kAimHit:
        SnakeSharedSet(0x40);
        self->xf44_ = 249;
        CornerViewMove(self, lbl_80580B64->mCornerSide);
        SnakeOwnSet(0x12);
        if (self->mBody.mMotion->mLayers[0].mFlags & kLayerDone) {
            if (self->xf40_ == 0) {
                SnakeSetMotion(self, lbl_80580B64->mMoreMotions[kMoreAims], 0, 6);
            } else {
                SnakeSetMotion(self, lbl_80580B64->mMotions[kMotionSquatsAims], 0, 6);
                SnakeSetHighMotion(self, lbl_80580B64->mMoreMotions[kMoreAims], 6, kArmBones);
            }
            SnakeSetUnhurt(self, 0x3C);
            self->xa70_ = kAimAims;
        }
        break;
    }
}

void fn_7F2A6C18(SnakeActor* self, s32 time) {
    lbl_80580B64->mCornerSide = kLeft;
    lbl_80580B64->mCornerSquats = 0;
    CornerShoot(self, time);
}

void fn_7F2A6C54(SnakeActor* self, s32 time) {
    lbl_80580B64->mCornerSide = kRight;
    lbl_80580B64->mCornerSquats = 0;
    CornerShoot(self, time);
}

void fn_7F2A6C94(SnakeActor* self, s32 time) {
    lbl_80580B64->mCornerSide = kLeft;
    lbl_80580B64->mCornerSquats = 1;
    CornerShoot(self, time);
}

void fn_7F2A6CD4(SnakeActor* self, s32 time) {
    lbl_80580B64->mCornerSide = kRight;
    lbl_80580B64->mCornerSquats = 1;
    CornerShoot(self, time);
}

/* SnakeActor.xa7c_ of a grenade that is held: the frames in the upper half, how far it goes (0 to 2) in the lower one. */
#define HELD_TIME(x) ((u32)(x) >> 16)
#define HELD_FAR(x) ((u32)(x) & 0xFFFF)

static void fn_7F2A6D10(SnakeActor* self, s32 time) {
    s32 bones;
    s32 far;

    SnakeOwnSet(0x21300);
    SnakeOwnSet(2);
    SnakeSharedSet(0x6000800);
    CornerViewMove(self, kRight);
    bones = kArmBones;
    if (self->xf40_ == 0) {
        bones = kAllBones;
    }
    if (time == 0) {
        HudFlagsSet(0x1000000);
        SnakeEyesOff(self);
        if (self->mWeapon != kWeaponMagazine) {
            SnakeSetHighMotionAt(self, lbl_80580B64->mMoreMotions[kMoreRight], 0, 6, bones, 0.0f);
        } else {
            SnakeSetHighMotionAt(self, lbl_80580B64->mMoreMotions[kMoreRight], -1, 6, bones, 0.8f);
            self->mWeaponState = 1;
        }
        if (SnakeSharedHas(0x10)) {
            self->mBody.mMotion->x44_ = self->mBody.mMotion->mHeight;
        }
        self->xa7c_ = 0;
        self->xa78_ = kThrowDraws;
        self->xf9c_ = 0;
    }
    if (!fn_7F2BBB3C() || SnakeStatus(0, 0x8000000000008000LL)) {
        if (self->xf40_ == 0) {
            SnakeBeginAct(self, fn_7F2A600C);
        } else {
            SnakeBeginAct(self, fn_7F2A608C);
        }
        self->xa70_ = kPhaseThere;
        if (AmmoCount(self->mWeapon) <= 0) {
            SnakePutWeaponAway(self);
        }
        self->mLowMotion = -1;
        SnakeSetHighMotion(self, -1, 6, bones);
        CornerMotion(self, kStays, 6, 0.0f);
        return;
    }
    if (bones & 1) {
        SnakeOwnSet(0x20000000000000LL);
    }
    switch (self->xa78_) {
    case kThrowDraws:
        if (self->mWeapon != kWeaponMagazine && SnakeHighFramePassed(self, 9)) {
            self->mWeaponState = 1;
        }
        if (self->mBody.mMotion->mLayers[1].mFlags & kLayerDone) {
            SnakeSetHighMotion(self, lbl_80580B64->mMoreMotions[kMoreRightHolds], 6, bones);
            if (SnakeSharedHas(0x10)) {
                self->mBody.mMotion->x44_ = self->mBody.mMotion->mHeight;
            }
            self->xa78_ = kThrowHolds;
        }
        break;
    case kThrowHolds: {
        u32 held = HELD_TIME(self->xa7c_);
        u32 before = HELD_FAR(self->xa7c_);
        u16 now;

        if (held < 30) {
            far = 0;
        } else if (held < 60) {
            far = 1;
        } else {
            far = 2;
        }
        now = far;
        self->xa7c_ = (held + 1) << 16 | now;
        if (before < now) {
            self->xf9c_ = 6;
        }
        SnakeSetHighMotionAt(self, lbl_80580B64->mMoreMotions[kMoreRightHolds], now, self->xf9c_, bones, 0.0f);
        self->mBody.mMotion->x24_ = kAllBones;
        if (self->xf9c_ > 0) {
            self->xf9c_ = 0;
        }
        if (!(self->mPad->mButtons & kPadSquare)) {
            if (far < 2) {
                SnakeSetHighMotion(self, lbl_80580B64->mMoreMotions[kMoreRightNear], 6, bones);
            } else {
                SnakeSetHighMotion(self, lbl_80580B64->mMoreMotions[kMoreRightFar], 6, bones);
            }
            if (SnakeSharedHas(0x10)) {
                self->mBody.mMotion->x44_ = self->mBody.mMotion->mHeight;
            }
            self->xa78_ = kThrowThrows;
        }
        break;
    }
    case kThrowThrows:
        if (SnakeHighFramePassed(self, 26)) {
            self->mWeaponState = HELD_FAR(self->xa7c_) * 2 + 12;
        }
        if (self->mBody.mMotion->mLayers[1].mFlags & kLayerDone) {
            if (self->xf40_ == 0) {
                SnakeBeginAct(self, fn_7F2A600C);
            } else {
                SnakeBeginAct(self, fn_7F2A608C);
            }
            self->xa70_ = kPhaseThere;
            if (AmmoCount(self->mWeapon) <= 0) {
                SnakePutWeaponAway(self);
            }
            self->mLowMotion = -1;
            SnakeSetHighMotion(self, -1, 6, bones);
            CornerMotion(self, kStays, 6, 0.0f);
        }
        break;
    }
}

static void fn_7F2A71FC(SnakeActor* self, s32 time) {
    s32 bones;
    s32 far;

    SnakeOwnSet(0x21300);
    SnakeOwnSet(2);
    SnakeSharedSet(0x6000800);
    CornerViewMove(self, kLeft);
    bones = kArmBones;
    if (self->xf40_ == 0) {
        bones = kAllBones;
    }
    if (time == 0) {
        HudFlagsSet(0x1000000);
        SnakeEyesOff(self);
        if (self->mWeapon != kWeaponMagazine) {
            SnakeSetHighMotionAt(self, lbl_80580B64->mMoreMotions[kMoreLeft], 0, 6, bones, 0.0f);
        } else {
            SnakeSetHighMotionAt(self, lbl_80580B64->mMoreMotions[kMoreLeft], -1, 6, bones, 0.8f);
            self->mWeaponState = 1;
        }
        if (SnakeSharedHas(0x10)) {
            self->mBody.mMotion->x44_ = self->mBody.mMotion->mHeight;
        }
        self->xa7c_ = 0;
        self->xa78_ = kThrowDraws;
        self->xf9c_ = 0;
    }
    if (!fn_7F2BBB3C() || SnakeStatus(0, 0x8000000000008000LL)) {
        if (self->xf40_ == 0) {
            SnakeBeginAct(self, fn_7F2A5FD0);
        } else {
            SnakeBeginAct(self, fn_7F2A604C);
        }
        self->xa70_ = kPhaseThere;
        if (AmmoCount(self->mWeapon) <= 0) {
            SnakePutWeaponAway(self);
        }
        self->mLowMotion = -1;
        SnakeSetHighMotion(self, -1, 6, bones);
        CornerMotion(self, kStays, 6, 0.0f);
        return;
    }
    if (bones & 1) {
        SnakeOwnSet(0x20000000000000LL);
    }
    switch (self->xa78_) {
    case kThrowDraws:
        if (self->mWeapon != kWeaponMagazine && SnakeHighFramePassed(self, 9)) {
            self->mWeaponState = 1;
        }
        if (self->mBody.mMotion->mLayers[1].mFlags & kLayerDone) {
            SnakeSetHighMotion(self, lbl_80580B64->mMoreMotions[kMoreLeftHolds], 6, bones);
            if (SnakeSharedHas(0x10)) {
                self->mBody.mMotion->x44_ = self->mBody.mMotion->mHeight;
            }
            self->xa78_ = kThrowHolds;
        }
        break;
    case kThrowHolds: {
        u32 held = HELD_TIME(self->xa7c_);
        u32 before = HELD_FAR(self->xa7c_);
        u16 now;

        if (held < 30) {
            far = 0;
        } else if (held < 60) {
            far = 1;
        } else {
            far = 2;
        }
        now = far;
        self->xa7c_ = (held + 1) << 16 | now;
        if (before < now) {
            self->xf9c_ = 6;
        }
        self->mHighMotion = -1;
        self->xac4_ |= 4;
        SnakeSetHighMotionAt(self, lbl_80580B64->mMoreMotions[kMoreLeftHolds], now, self->xf9c_, bones, 0.0f);
        self->mBody.mMotion->x24_ = kAllBones;
        if (self->xf9c_ > 0) {
            self->xf9c_ = 0;
        }
        if (!(self->mPad->mButtons & kPadSquare)) {
            if (far < 2) {
                SnakeSetHighMotion(self, lbl_80580B64->mMoreMotions[kMoreLeftNear], 6, bones);
            } else {
                SnakeSetHighMotion(self, lbl_80580B64->mMoreMotions[kMoreLeftFar], 6, bones);
            }
            if (SnakeSharedHas(0x10)) {
                self->mBody.mMotion->x44_ = self->mBody.mMotion->mHeight;
            }
            self->xa78_ = kThrowThrows;
        }
        break;
    }
    case kThrowThrows:
        if (SnakeHighFramePassed(self, 26)) {
            self->mWeaponState = HELD_FAR(self->xa7c_) * 2 + 12;
        }
        if (self->mBody.mMotion->mLayers[1].mFlags & kLayerDone) {
            if (self->xf40_ == 0) {
                SnakeBeginAct(self, fn_7F2A5FD0);
            } else {
                SnakeBeginAct(self, fn_7F2A604C);
            }
            self->xa70_ = kPhaseThere;
            if (AmmoCount(self->mWeapon) <= 0) {
                SnakePutWeaponAway(self);
            }
            self->mLowMotion = -1;
            SnakeSetHighMotion(self, -1, 6, bones);
            CornerMotion(self, kStays, 6, 0.0f);
            return;
        }
        break;
    }
    self->mWeaponState |= 0x60000;
}
