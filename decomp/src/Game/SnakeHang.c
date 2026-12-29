#include "Engine/GameState.h"
#include "Engine/Matrix.h"
#include "Engine/Pad.h"
#include "Engine/System.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/GameTask.h"
#include "Game/Ground.h"
#include "Game/HudFlags.h"
#include "Game/LifeBar.h"
#include "Game/LimbSnow.h"
#include "Game/MapBoxes.h"
#include "Game/MerylAlly.h"
#include "Game/MotionSounds.h"
#include "Game/Situation.h"
#include "Game/SnakeActor.h"
#include "Game/SnakeLook.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* Snake's actor, a part of its file: he hangs by his hands from a railing or the like, goes along it, climbs up, lets go and falls. A script brings him
 * there (SnakeActor.x420_ with x430_ 4) and says in mLimits which motions he has for it. The parts before and after this one are other units. */

enum {                                              /* a side, also in what fn_7F2B4FCC returns */
    kSideR = 2,                                     /* that of the button R2, */
    kSideL = 4                                      /* and of L2 */
};

enum {                                              /* what fn_7F2B4FCC takes and returns, with the two above */
    kHangStays = 1,
    kHangPullsUp = 8,                               /* a guess */
    kHangClimbs = 0x10
};

enum {                                              /* SnakeActor.xa78_: he has come to an end */
    kEndL = 1, kEndR = 2
};

enum {                                              /* SnakeLimits.x12_ */
    kHangQuiet = 4,                                 /* he can fall far without a cry (a guess) */
    kHangKeepsHold = 8,                             /* the button doesn't make him let go */
    kHangFallsNow = 0x20,
    kHangOnlyStays = 0x40,
    kHangTires = 0x80,                              /* four times as fast */
    kHangLimitsX = 0x100, kHangLimitsZ = 0x200,
    kHangNoClimb = 0x8000
};

enum { kHand = 15 };                                /* a part of his body (a guess) */

#define PULLS_UP_NEVER 0xFF
#define NOWHERE 1000000.0f
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define MIN(a, b) ((a) < (b) ? (a) : (b))

void HangBegin(SnakeActor* self) {
    self->mFallFrom = self->mControl.mPosition.y;
    self->mHoldAt = self->mControl.mPosition;
    TransformMake(&self->mControl.mPosition, &self->mControl.mRotation);
    self->mHangWay.x = 1.0f;
    self->mHangWay.y = 0.0f;
    self->mHangWay.z = 0.0f;
    TransformDirections(&self->mHangWay, &self->mHangWay, 1);
    self->xa78_ = 0;
    self->xa90_ = 0;
    self->xa92_ = 0;
    self->mGrip = lbl_80580B64->x4ac_;
    self->mGripBar.mShown = self->mGrip;
    self->mGripBar.mBefore = self->mGrip;
    fn_7F27E638(&self->mGripBar);
    HudFlagsSet(3);
}

void HangEnd(SnakeActor* self) {
    SnakeOwnSet(0x80);
    HudFlagsClear(3);
    SnakeSharedClear(0x3000);
    SnakeEndUnhurt(self);
    self->mControl.mFlags &= ~0x33;
    lbl_80580B64->x434_ &= ~0x100;
    lbl_80580B64->x488_ = -1;
    SnakeFindPlace(self);
}

void HangKeepOnLine(SnakeActor* self, s32 keepsHeight) {
    Vec4 way;
    Vec4 at;

    PSVEC4Subtract(&self->mControl.mPosition, &self->mHoldAt, &way);
    PSVEC4Scale(&self->mHangWay, &at, PSVECDotProduct(&self->mHangWay, &way));
    PSVEC4Add(&self->mHoldAt, &at, &at);
    if (keepsHeight) {
        at.y = self->mControl.mPosition.y;
    } else {
        SnakeOwnSet(0x10000040000LL);
        if (!SnakeSharedHas(HAS_WINTER_SUIT)) {
            if (self->mAct == fn_7F2B681C || self->mAct == fn_7F2B6914) {
                at.y += 58.943f;
            }
        }
    }
    ControlSetPosition(&self->mControl, &at);
}

void fn_7F2B4EF8(SnakeActor* self) {
    SnakeActor* snake = lbl_80580B64;

    lbl_7F4860C4[0] = 0x3C0;
    lbl_7F4860C4[1] = -0x3C0;
    if (snake->mLimits.x12_ & 2) {
        self->xf50_ = 0;
    }
    if (self->mControl.mFlags & 2) {
        SnakeFindGround(self);
    }
    SnakeOwnSet(0x2368);
    SnakeOwnSet2(0x1000);
    SnakeSharedSet(0x46000000);
    SnakePartPlace(self, 0, &lbl_80580A90);
    self->mControl.mStep.y = 0.0f;
    fn_7F290C50(snake->mLimits.x10_);
    fn_7F290C50(12);
    fn_7F290C50(15);
}

s32 fn_7F2B4FC4(SnakeActor* self, s32 way) {
    return 0;
}

s32 fn_7F2B4FCC(SnakeActor* self, s32 now) {
    s32 side = 0;
    Pad* pad = self->mPad;
    SnakeActor* snake = lbl_80580B64;

    if ((pad->mButtons & kPadTriangle) && !(now & kHangClimbs)) {
        if (!SnakeInMapBox(self, 0x91D6AE) && !fn_7F2B4FC4(self, 1) && !(snake->mLimits.x12_ & kHangNoClimb)) {
            SnakeSetUnhurt(self, 0);
            SnakeSharedSet(0x2000);
            SnakeOwnSet(2);
            SnakeBeginAct(self, fn_7F2B5FFC);
            return kHangClimbs;
        }
    }
    if (snake->mLimits.x12_ & kHangOnlyStays) {
        return kHangStays;
    }
    if ((pad->mButtons & kPadL2) && (pad->mButtons & kPadR2) && snake->mLimits.x0c_[0] != PULLS_UP_NEVER) {
        if (!(now & kHangPullsUp)) {
            SnakeBeginAct(self, fn_7F2B73B4);
            SnakeOwnSet(0x2000000);
        }
        return kHangPullsUp;
    }
    if (SnakeSharedHas(1)) {
        if (pad->mButtons & kPadR2) {
            side = kSideR;
        } else if (pad->mButtons & kPadL2) {
            side = kSideL;
        }
    } else {
        if (pad->mButtons & kPadR2) {
            side = kSideR;
        } else if (pad->mButtons & kPadL2) {
            side = kSideL;
        }
        if (side == 0) {
            s32 direction;
            s32 right;
            s32 left;
            s32 stick;
            s32 yaw;

            yaw = (self->mControl.mRotation.y - ViewCamera(0)->mAngles.y) & 0xFFF;
            right = (yaw + 0x400) & 0xFFF;
            left = (yaw - 0x400) & 0xFFF;
            direction = pad->mDirection;
            if (direction < 0) {
                if (!(now & kHangStays)) {
                    SnakeBeginAct(self, fn_7F2B6630);
                    SnakeOwnSet(0x2000000);
                }
                return kHangStays;
            }
            stick = direction - PadGetOrigin();     /* seen from the camera */
            if (AngleBetween(right, stick) < 0x200) {
                side = kSideR;
            } else if (AngleBetween(left, stick) < 0x200) {
                side = kSideL;
            }
        }
    }
    if (side == 0) {
        if (!(now & kHangStays)) {
            SnakeBeginAct(self, fn_7F2B6630);
            SnakeOwnSet(0x2000000);
        }
        return kHangStays;
    }
    if (side == kSideR && (self->xa78_ & kEndR)) {
        if (!(now & kHangStays)) {
            SnakeBeginAct(self, fn_7F2B6630);
            SnakeOwnSet(0x2000000);
        }
        return kHangStays;
    }
    if (side == kSideL && (self->xa78_ & kEndL)) {
        if (!(now & kHangStays)) {
            SnakeBeginAct(self, fn_7F2B6630);
            SnakeOwnSet(0x2000000);
        }
        return kHangStays;
    }
    if (side == kSideR) {
        if (!(now & kSideR)) {
            SnakeBeginAct(self, fn_7F2B681C);
        }
    } else if (side == kSideL) {
        if (!(now & kSideL)) {
            SnakeBeginAct(self, fn_7F2B6914);
        }
    }
    return side;
}

s32 fn_7F2B52F0(SnakeActor* self) {
    SnakeActor* snake = lbl_80580B64;
    s32 grip = self->mGrip;
    s32 loss = 0;
    s32 hit = self->xa92_;

    if (grip < snake->x4ac_ / 3 && gFrames % 60 == 0) {
        if (fn_7F2BBB3C()) {
            SoundPlay(0x20, 0x3F, 0x6A);
        }
        self->mGripBar.mFlags |= 0x10;
    } else {
        self->mGripBar.mFlags &= ~0x10;
    }
    if (fn_7F2BBB3C()) {
        if (self->mDamage.mLife == gState->mMaxLife) {
            loss = 1;
        } else if (self->mDamage.mLife > gState->mMaxLife / 3) {
            loss = 2;
        } else {
            loss = 3;
        }
        if (!(snake->mLimits.x12_ & kHangOnlyStays)) {
            if ((self->mPad->mButtons & kPadL2) && (self->mPad->mButtons & kPadR2)) {
                loss += 2;
            }
        }
    }
    if (snake->mLimits.x12_ & kHangTires) {
        loss *= 4;
    }
    if ((grip -= loss) < 0) {
        grip = 0;
    }
    if (self->mItem == 0x26) {
        grip = self->mFullGrip;
    }
    self->mGrip = grip;
    if (grip <= 0 || (snake->mLimits.x12_ & kHangFallsNow)
        || ((self->mPad->mButtons & kPadCross) && !(snake->mLimits.x12_ & kHangKeepsHold)) || SnakeSharedHas(0x8000)) {
        fn_7F27E648(&self->mGripBar);
        SnakeOwnSet(0x2100000);
        SnakeSetUnhurt(self, 0);
        if (!SnakeSharedHas(0x8000) && hit == 0) {
            if (snake->mLimits.x12_ & kHangQuiet) {
                SoundPlayAt(0x55, &self->mControl.mPosition, 1);
            } else if (grip > 0 && gState->mPlace[1] - 1000 > lbl_80556DEC) {
                SoundPlayAt(0x87, &self->mControl.mPosition, 1);
            }
        } else if (!SnakeSharedHas(0x8000) && (snake->mLimits.x12_ & kHangQuiet)) {
            SoundPlayAt(0x55, &self->mControl.mPosition, 1);
        }
        self->mControl.mFlags &= ~2;
        SnakeBeginAct(self, fn_7F2B6A0C);
        return 1;
    }
    return 0;
}

s32 fn_7F2B55C4(SnakeActor* self) {
    s32 hit = 0;

    if (SnakeSharedHas(0x200)) {
        hit = 1;
        SnakeSharedClear(0x200);
        if (self->mHitFlags & 0x1000) {
            hit = 2;
        }
        self->mHitFlags &= ~0x1000;
    }
    self->xa92_ = hit;
    if (hit != 0) {
        if (self->mGrip <= 0 || SnakeSharedHas(0x8000)) {
            return 0;
        }
        SnakeSetUnhurt(self, 0);
        SnakeBeginAct(self, fn_7F2B6758);
        SnakeOwnSet(0x2000000);
        self->xa70_ = hit;
    }
    return hit;
}

/* The box that he hangs in is the one named x488_. */
f32 fn_7F2B56B0(SnakeActor* self, s32 way) {
    SnakeActor* snake = lbl_80580B64;
    Vec4 at;
    Vec4 other;
    Vec4 min;
    Vec4 max;
    Vec4 to;
    GroundCell* cell;
    NamedBox* boxes;
    NamedBox* box;
    s32 i;

    SnakePartPlace(self, 6, &at);
    SnakePartPlace(self, 10, &other);
    at.x += other.x;
    at.x *= 0.5f;
    at.z += other.z;
    at.z *= 0.5f;
    cell = fn_7F107124(self->mControl.mMap, &at);
    box = NULL;
    boxes = cell->mBoxes;
    for (i = 0; i < cell->mBoxCount; i++, boxes++) {
        if (boxes->mName == snake->x488_) {
            box = boxes;
            break;
        }
    }
    if (box != NULL) {
        min.x = box->mMinX + cell->mX;
        min.y = box->mMinY + cell->mY;
        min.z = box->mMinZ + cell->mZ;
        max.x = box->mMaxX + cell->mX;
        max.y = box->mMaxY + cell->mY;
        max.z = box->mMaxZ + cell->mZ;
        if (snake->mLimits.x12_ & kHangLimitsX) {
            min.x = MAX(min.x, snake->mLimits.x18_);
            max.x = MIN(max.x, snake->mLimits.x1c_);
        }
        if (snake->mLimits.x12_ & kHangLimitsZ) {
            min.z = MAX(min.z, snake->mLimits.x20_);
            max.z = MIN(max.z, snake->mLimits.x24_);
        }
        return fn_7F29594C(&at, way == kSideR ? self->mControl.mRotation.y - 0x400 : self->mControl.mRotation.y + 0x400, &min, &max, &to);
    }
    return 0.0f;
}

void fn_7F2B59C8(SnakeActor* self, s32 way) {
    Vec4 side = { 0.0f, 0.0f, 1.0f, 0.0f };
    Vec4 step;
    Angles angles;
    f32 length;

    if (way == kSideR) {
        length = fn_7F2B56B0(self, kSideL);
    } else {
        length = fn_7F2B56B0(self, kSideR);
    }
    if (length >= 200.0f) {
        return;
    }
    angles.x = angles.z = 0;
    if (way == kSideR) {
        angles.y = self->mControl.mRotation.y - 0x400;
    } else {
        angles.y = self->mControl.mRotation.y + 0x400;
    }
    TransformMake(&lbl_7F493220, &angles);
    TransformDirections(&side, &side, 1);
    PSVEC4Subtract(&self->mControl.mPosition, &self->x500_, &step);
    step.y = 0.0f;
    length = PSVECDotProduct(&side, &step);
    if (length < 0.0f) {
        PSVEC4Scale(&side, &step, length);
        self->mControl.mPosition.x -= step.x;
        self->mControl.mPosition.z -= step.z;
        fn_7F296FF4(self, &step);
    }
}

s32 fn_7F2B5B10(SnakeActor* self, s32 way) {
    if (fn_7F2B56B0(self, way) < 200.0f) {
        if (way == kSideR) {
            self->xa78_ |= kEndR;
        } else {
            self->xa78_ |= kEndL;
        }
        SnakeOwnSet(0x2000000);
        SnakeBeginAct(self, fn_7F2B6630);
        return 1;
    }
    if (fn_7F2B4FC4(self, way)) {
        if (way == kSideR) {
            self->xa78_ |= kEndR;
        } else {
            self->xa78_ |= kEndL;
        }
        SnakeOwnSet(0x2000000);
        SnakeBeginAct(self, fn_7F2B6630);
        return 1;
    }
    return 0;
}

void fn_7F2B5BF8(SnakeActor* self) {
    s32 grip = self->mGrip;

    if (grip < 0) {
        grip = 0;
    }
    if (SnakeSharedHas(HAS_WINTER_SUIT)) {
        if (gState->mGripCount > 30000) {
            gState->mGripCount = 30000;
            return;
        }
        gState->mGripCount++;
        if (gState->mGripCount >= 200 && lbl_80580B64->x4ac_ < gState->mGripMost[2]) {
            lbl_80580B64->x4ac_ = gState->mGripMost[2];
            grip = grip * gState->mGripMost[2] / gState->mGripMost[1];
            self->mFullGrip = lbl_80580B64->x4ac_;
            strcpy(self->mGripBar.mName, "GRIP Lv3");
            self->mGripBar.mRed[1] = 90;
            self->mGripBar.mGreen[1] = 90;
            self->mGripBar.mBlue[1] = 92;
            self->mGripBar.mRed[2] = 150;
            self->mGripBar.mGreen[2] = 150;
            self->mGripBar.mBlue[2] = 152;
        } else if (gState->mGripCount >= 100 && lbl_80580B64->x4ac_ < gState->mGripMost[1]) {
            lbl_80580B64->x4ac_ = gState->mGripMost[1];
            grip = grip * gState->mGripMost[1] / gState->mGripMost[0];
            self->mFullGrip = lbl_80580B64->x4ac_;
            strcpy(self->mGripBar.mName, "GRIP Lv2");
            self->mGripBar.mRed[1] = 191;
            self->mGripBar.mGreen[1] = 102;
            self->mGripBar.mBlue[1] = 0;
            self->mGripBar.mRed[2] = 220;
            self->mGripBar.mGreen[2] = 227;
            self->mGripBar.mBlue[2] = 100;
        }
    } else {
        if (gState->mGripCount2 > 30000) {
            gState->mGripCount2 = 30000;
            return;
        }
        gState->mGripCount2++;
        if (gState->mGripCount2 >= 200 && lbl_80580B64->x4ac_ < gState->mGripMost2[2]) {
            lbl_80580B64->x4ac_ = gState->mGripMost2[2];
            grip = grip * gState->mGripMost2[2] / gState->mGripMost2[1];
            self->mFullGrip = lbl_80580B64->x4ac_;
            strcpy(self->mGripBar.mName, "GRIP Lv3");
            self->mGripBar.mRed[1] = 90;
            self->mGripBar.mGreen[1] = 90;
            self->mGripBar.mBlue[1] = 92;
            self->mGripBar.mRed[2] = 150;
            self->mGripBar.mGreen[2] = 150;
            self->mGripBar.mBlue[2] = 152;
        } else if (gState->mGripCount2 >= 100 && lbl_80580B64->x4ac_ < gState->mGripMost2[1]) {
            lbl_80580B64->x4ac_ = gState->mGripMost2[1];
            grip = grip * gState->mGripMost2[1] / gState->mGripMost2[0];
            self->mFullGrip = lbl_80580B64->x4ac_;
            strcpy(self->mGripBar.mName, "GRIP Lv2");
            self->mGripBar.mRed[1] = 191;
            self->mGripBar.mGreen[1] = 102;
            self->mGripBar.mBlue[1] = 0;
            self->mGripBar.mRed[2] = 220;
            self->mGripBar.mGreen[2] = 227;
            self->mGripBar.mBlue[2] = 100;
        }
    }
    self->mGrip = grip;
}

void fn_7F2B5EE8(SnakeActor* self, s32 time) {
    SnakeActor* snake = lbl_80580B64;

    SnakeSharedClear(0x30);
    SnakeEyesOff(self);
    SnakeSetMotionFile(self, lbl_80580B64->mMotionFile);
    self->mControl.mFlags |= 0x23;
    if (snake->mLimits.x14_ >= 0) {
        if (AngleBetween(snake->mLimits.x14_, self->mControl.mRotation.y) > 0x400) {
            SnakeSetMotion(self, snake->mLimits.x00_[0], 0, 0);
        } else {
            SnakeSetMotion(self, snake->mLimits.x00_[0], 0, 6);
        }
        self->mControl.mRotation.y = self->mControl.mTurn.y = snake->mLimits.x14_;
    } else {
        SnakeSetMotion(self, snake->mLimits.x00_[0], 0, 6);
    }
    if (snake->x488_ < 0) {
        snake->x488_ = self->mBoxes[0];
    }
    HangBegin(self);
    SnakeEndUnhurt(self);
    fn_7F2B4EF8(self);
    SnakeBeginAct(self, fn_7F2B6630);
}

/* xa94_: 0: his feet haven't come down yet, above 0: he falls since then (the frame of his motion, and xa80_ too), -1: he stands */
void fn_7F2B5FFC(SnakeActor* self, s32 time) {
    SnakeActor* snake = lbl_80580B64;
    s32 isDone = 0;
    s32 frame;
    s32 from, to;

    if (time == 0) {
        Vec4 at;

        HangKeepOnLine(self, 0);
        fn_7F27E648(&self->mGripBar);
        SnakeEyesOff(self);
        MatrixGetPlace(&self->mBody.mObject->mParts[snake->mLimits.x11_].mMatrix, &at);
        if (fn_7F10B744(self->mControl.mMap, &self->mControl.mPosition, &at, 15, 0x10, 0x10)) {
            f32 length;

            fn_7F10B7A4(&at);
            length = VecLength(&at);
            if (length < 5.0f) {
                at = lbl_7F493220;
            } else {
                VecSetLength(&at, &at, 0.0f, length - 4.0f);
            }
            PSVEC4Add(&self->mControl.mPosition, &at, &at);
        }
        if (SnakeFindWall(self->mControl.mMap, &at, &lbl_7F493220, &self->mControl.mRotation, 12, 0x10, 0x10, 750.0f)) {
            SnakeSetMotion(self, snake->mLimits.x04_, 0, 6);
        } else {
            SnakeSetMotion(self, snake->mLimits.x00_[3], 0, 6);
        }
        if (fn_7F2B56B0(self, kSideL) < 1000.0f) {
            self->mBody.mMotion->mFlags |= kMotionMirrorLow | kMotionMirrorHigh;
        }
        SnakeSetUnhurt(self, 0);
        SnakeSharedSet(0x2000);
        self->mActName = 0x841DBA;
        self->xa94_ = 0;
        self->xa80_ = 0;
    }
    frame = SnakeFrame(self);
    if (frame == 20) {
        if (SnakeSharedHas(HAS_WINTER_SUIT)) {
            s16 stage = gState->x15b0_;

            if (IS_SNOWY(stage)) {
                s16 pieces = self->x30_ * 4;

                if (pieces > 0) {
                    NewLimbSnow(0, 0xF6D542, 0, 0x20, pieces, 0x20, 0x50505037, 0x40404030, 10.0f, 10.0f, 30, 40, 60, 2);
                    self->x30_ = 0;
                }
                self->x32_ = 0;
            }
        }
    }
    if (SnakeSharedHas(HAS_WINTER_SUIT)) {
        from = 90;
        to = 100;
    } else {
        from = 70;
        to = 75;
    }
    if (!(snake->mLimits.x12_ & 0x4000) && frame > from && frame < to) {
        Vec4 size;

        size.x = size.y = size.z = 240.0f;
        TargetInit(&self->mBlow, kTargetAttacks | 1, 0, 2, &size, &lbl_7F493220);
        TargetSetKind(&self->mBlow, 0x200000000LL);
        TargetSetMatrixPlace(&self->mBlow, SnakePartMatrix(self, kHand), gCurrentMap);
        TargetAdd(&self->mBlow);
    }
    SnakeOwnSet(2);
    fn_7F2B4EF8(self);
    if (!SnakeSharedHas(HAS_WINTER_SUIT)) {
        if (self->xa94_ == 0 && frame > 64 && fn_7F29B3C4(self, 0) >= 0) {
            Vec4 ahead = { 0.0f, 0.0f, 240.0f, 0.0f };
            f32 heights[2];

            self->xa94_ = -1;
            TransformMake(&self->mControl.mPosition, &self->mControl.mRotation);
            TransformPoints(&ahead, &ahead, 1);
            if (fn_7F106A30(self->mControl.mMap, &ahead, 15, 0x2000010) & 1) {
                fn_7F106FC0(heights);
                if (ahead.y - heights[0] > 4000.0f) {
                    self->xa80_ = frame;
                    self->xa94_ = frame;
                    self->mControl.mOnGround = 0;
                    fn_7F290FB0(self, 0);
                    self->mControl.mBoxOffset = NULL;
                }
            } else {
                self->xa80_ = frame;
                self->xa94_ = frame;
                self->mControl.mOnGround = 0;
                fn_7F290FB0(self, 0);
                self->mControl.mBoxOffset = NULL;
            }
        }
        if (self->xa94_ > 0) {
            self->xa94_++;
            self->mControl.mFlags &= ~2;
            self->mControl.mStep.y = -(96.0f * (self->xa94_ - self->xa80_));
            self->mControl.mBoxOffset = NULL;
            if ((self->mControl.mOnGround & 1) && !(self->mControl.mGroundKinds[0] & 0x2000000)) {
                fn_7F290FD0(self, 0);
                self->xa94_ = -1;
            }
        }
    }
    if (self->mBody.mMotion->mLayers[0].mFlags & 4) {
        HangEnd(self);
        isDone = 1;
        SnakeBeginAct(self, SnakeStandAct);
        if (snake->mLimits.x16_ >= 0) {
            lbl_80580B64->x42c_ = snake->mLimits.x16_;
        } else {
            lbl_80580B64->x42c_ = -1;
        }
        if (snake->mLimits.x12_ & 0x2000) {
            ControlAwaitMotion(&self->mControl);
            SnakeSetMotionFile(self, self->xf80_);
            SnakeSetMotion(self, lbl_80580B64->mMotions[0], 0, 2);
            snake->mLimits.x12_ &= ~0x2000;
        }
    }
    SnakeTellScript(self, 6, time, isDone);
}

void fn_7F2B6630(SnakeActor* self, s32 time) {
    SnakeActor* snake = lbl_80580B64;
    s32 motion;

    if (time == 0) {
        HangKeepOnLine(self, 0);
        self->mActName = 0x7B73C4;
    }
    if (self->mGrip <= lbl_80580B64->x4ac_ / 3) {
        motion = snake->mLimits.x05_[0];
    } else {
        motion = snake->mLimits.x00_[0];
    }
    if (motion == snake->mLimits.x05_[0] && snake->mLimits.x00_[0] != snake->mLimits.x05_[0] && self->xa90_ == 0) {
        self->xa90_ = 1;
        SoundPlayAt(0x54, &self->mControl.mPosition, 1);
    }
    SnakeSetMotion(self, motion, 0, 6);
    fn_7F2B4EF8(self);
    if (SnakeSharedHas(1)) {
        fn_7F2994D4(self);
    }
    if (!fn_7F2B55C4(self) && !fn_7F2B52F0(self)) {
        fn_7F2B4FCC(self, kHangStays);
    }
}

/* xa70_: 1: the usual hit */
void fn_7F2B6758(SnakeActor* self, s32 time) {
    SnakeActor* snake = lbl_80580B64;

    if (time == 0) {
        HangKeepOnLine(self, 0);
        SnakeSetMotion(self, snake->mLimits.x05_[6], 0, 6);
        self->mActName = 0x7B73C4;
    }
    fn_7F2B4EF8(self);
    fn_7F2B59C8(self, kSideR);
    fn_7F2B59C8(self, kSideL);
    if (self->mBody.mMotion->mLayers[0].mFlags & 4) {
        SnakeEndUnhurt(self);
        if (self->xa70_ == 1) {
            SnakeSetUnhurt(self, 60);
        }
        SnakeBeginAct(self, fn_7F2B6630);
    }
}

void fn_7F2B681C(SnakeActor* self, s32 time) {
    SnakeActor* snake = lbl_80580B64;

    if (time == 0) {
        HangKeepOnLine(self, 0);
        self->xa78_ &= ~kEndL;
        SnakeSetMotion(self, snake->mLimits.x00_[1], 0, 6);
        self->mActName = 0x7B73C4;
    }
    fn_7F2B4EF8(self);
    fn_7F2B59C8(self, kSideR);
    if (SnakeSharedHas(1)) {
        fn_7F2994D4(self);
    }
    if (!fn_7F2B55C4(self) && !fn_7F2B52F0(self) && !fn_7F2B5B10(self, kSideR)) {
        fn_7F2B4FCC(self, kSideR);
    } else {
        SnakeOwnSet(0x2000000);
    }
}

void fn_7F2B6914(SnakeActor* self, s32 time) {
    SnakeActor* snake = lbl_80580B64;

    if (time == 0) {
        HangKeepOnLine(self, 0);
        self->xa78_ &= ~kEndR;
        SnakeSetMotion(self, snake->mLimits.x00_[2], 0, 6);
        self->mActName = 0x7B73C4;
    }
    fn_7F2B4EF8(self);
    fn_7F2B59C8(self, kSideL);
    if (SnakeSharedHas(1)) {
        fn_7F2994D4(self);
    }
    if (!fn_7F2B55C4(self) && !fn_7F2B52F0(self) && !fn_7F2B5B10(self, kSideL)) {
        fn_7F2B4FCC(self, kSideL);
    } else {
        SnakeOwnSet(0x2000000);
    }
}

/* xa74_: how fast. Where he comes down depends on how far he fell since mFallFrom. */
void fn_7F2B6A0C(SnakeActor* self, s32 time) {
    SnakeActor* snake = lbl_80580B64;
    f32 length;

    if (time == 0) {
        self->mActName = 0x2C765;
        SnakeSetMotion(self, snake->mLimits.x05_[1], 0, 6);
        self->xa74_ = -64;
    }
    if (PlayHasStopped() || (snake->mLimits.x12_ & kHangQuiet)) {
        SnakeEyesOff(self);
        SnakeOwnSet(2);
    }
    fn_7F07AA5C(0, 0x8000000000000001LL);
    SnakeTellScript(self, 7, time, 0);
    self->mControl.mBoxOffset = NULL;
    fn_7F2B4EF8(self);
    if (SnakeSharedHas(0x8000) && self->mFallFrom - self->mControl.mPosition.y > 80000.0f) {
        PlayOverContinue(self);
        SnakeStatusClear(0, 0x8000000000000001LL);
        return;
    }
    if (!(snake->mLimits.x12_ & 0x10) && self->mControl.mPosition.y - self->mControl.mGround < 3500.0f) {
        Vec4 size;

        if (SnakeSharedHas(HAS_WINTER_SUIT)) {
            size.x = size.z = 240.0f;
            size.y = 750.0f;
        } else {
            size.x = 320.0f;
            size.y = 750.0f;
            size.z = 320.0f;
        }
        TargetInit(&self->mBlow, kTargetAttacks | 1, 0, 2, &size, &lbl_7F493220);
        TargetSetKind(&self->mBlow, 0x1000000000000LL);
        TargetSetMatrixPlace(&self->mBlow, SnakePartMatrix(self, kHand), gCurrentMap);
        TargetAdd(&self->mBlow);
    }
    if (self->mLowMotion == snake->mLimits.x05_[1] && (self->mBody.mMotion->mLayers[0].mFlags & 4)) {
        SnakeSetMotion(self, snake->mLimits.x05_[2], 0, 6);
    }
    SnakeOwnSet(0x2100000);
    if (SnakeSharedHas(1)) {
        fn_7F2994D4(self);
    }
    if (self->mControl.mPosition.y > lbl_80556DEC - 1000.0f) {
        self->xa74_ -= 8;
    } else {
        self->xa74_ = -64;
    }
    self->mControl.mStep.y = self->xa74_;
    if ((self->mControl.mOnGround & 1) || self->mControl.mPosition.y <= -NOWHERE) {
        if (self->mControl.mOnGround & 1) {
            Vec4 ways[2];
            Vec4 at = self->mControl.mPosition;

            at.y = 750.0f + self->mControl.mGround;
            if (fn_7F1081A8(self->mControl.mMap, &at, 500, 15, 0x10, 0x1C2) > 0) {
                fn_7F1086D8(ways);
                if (AbsF(ways[0].x) < 1.0f && AbsF(ways[0].z) < 1.0f) {
                    s32 found;

                    fn_7F10E198(&ways[0]);
                    fn_7F10E198(&at);
                    PointAt(&at, &self->mControl.mPosition, &self->mControl.mRotation, 4.0f, 0.0f, 0.0f);
                    length = self->mControl.mGround;
                    ControlSetPosition(&self->mControl, &at);
                    found = fn_7F106A30(self->mControl.mMap, &at, self->mControl.xc0_, self->mControl.xb4_);
                    if (found != 0) {
                        fn_7F106FC0(&self->mControl.mGround);
                        fn_7F106DDC(self->mControl.mFloor, self->mControl.mGroundKinds);
                    }
                    if (!(found & 1)) {
                        self->mControl.mGround = -NOWHERE;
                    }
                    if (!(found & 2)) {
                        self->mControl.mAbove = NOWHERE;
                    }
                    if (length > self->mControl.mGround) {
                        return;
                    }
                }
            }
        }
        length = self->mFallFrom - self->mControl.mPosition.y;
        if (SnakeSharedHas(0x8000) || (snake->mLimits.x12_ & kHangQuiet)) {
            length = 6401.0f;
        }
        if (length < 3200.0f) {
            SnakeBeginAct(self, fn_7F2B6F94);
            SnakeStatusClear(0, 0x8000000000000001LL);
        } else if (length < 6400.0f) {
            self->mDamage.mLife -= ((s32)length - 2000) * 10 / 1000;
            if (self->mDamage.mLife <= 0) {
                self->mDamage.mLife = 1;
            }
            self->xf84_ = 0;
            if (!HudFlagsGet(0x300)) {
                lbl_805803E0 = 2;
            }
            SnakeBeginAct(self, fn_7F2B7090);
            SnakeStatusClear(0, 0x8000000000000001LL);
        } else {
            SnakeBeginAct(self, fn_7F2B71C4);
            SnakeStatusClear(0, 0x8000000000000001LL);
        }
        SnakeFindPlace(self);
    }
}
