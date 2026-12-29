#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/MerylAlly.h"
#include "Game/ScriptPlace.h"
#include "Game/SnakeActor.h"
#include "Game/SnakeLook.h"
#include "Game/SoundPlace.h"
#include "Sdk/MTX.h"

/* Snake's actor, a part of its file: he squats in a cardboard box, looks out of it and walks with it. */

enum { kMotionSneaks = 0x2B, kMotionRunsUp = 0x171, kMotionRuns = 0x172 };
enum { kStickLeft = 4 };                /* Pad.mSticks */

#define IS_DONE(self) ((self)->mBody.mMotion->mLayers->mFlags & 4)      /* his motion has come to its end */
#define ABS(x) __abs(x)
#ifndef __MWERKS__
#define __abs __builtin_abs
#endif

/* How hard a direction is pressed, 0 to 1: the left stick, or the button of the cross. */
#define PRESSED(stick, button) (hasStick ? AbsF(((stick) - 0x80) / 128.0f) : (button) / 255.0f)

/* He looks through the box's slit: L2 and R2 move his eyes to the sides, both of them down; the directions move them, too. */
static void BoxLookOut(SnakeActor* self) {
    Vec4 right = {96.0f, 0.0f, 80.0f, 0.0f};
    Vec4 left = {-96.0f, 0.0f, 80.0f, 0.0f};
    Vec4 up = {0.0f, 64.0f, 80.0f, 0.0f};
    Vec4 at;
    Vec4 way;
    s32 sides;
    s32 directions;
    s16 yaw;
    Pad* pad;
    s32 moves;
    f32 part;

    self->mLook.x = 0;
    pad = self->mPad;
    TransformMake(&self->mEye, &self->mControl.mRotation);
    sides = pad->mButtons & (kPadL2 | kPadR2);
    if (sides != 0) {
        s16 yaw;

        SnakeOwnSet(8);
        if (sides == kPadR2) {
            TransformPoints(&right, &at, 1);
            part = pad->mPressures[11] / 255.0f;
            yaw = -400;
        } else if (sides == kPadL2) {
            TransformPoints(&left, &at, 1);
            part = pad->mPressures[10] / 255.0f;
            yaw = 400;
        } else {
            s32 pressed;

            TransformPoints(&up, &at, 1);
            pressed = pad->mPressures[11];
            if (pressed < pad->mPressures[10]) {
                pressed = pad->mPressures[10];
            }
            part = pressed / 255.0f;
            yaw = 0;
            self->mLook.x = 240.0f * part;
        }
        PSVEC4Subtract(&at, &self->mEye, &way);
        PSVEC4Scale(&way, &way, part);
        PSVEC4Add(&self->mEye, &way, &self->mEye);
        self->mLook.y = self->mControl.mRotation.y + (s32)(yaw * part);
    } else {
        s32 hasStick;

        directions = pad->mButtons & kPadDirections;
        moves = 0;
        way = lbl_7F493220;
        if (directions) {
            SnakeOwnSet(8);
            moves = 1;
            way.z = 80.0f;
        }
        hasStick = pad->mSticks & kStickLeft;
        part = 0.0f;
        yaw = 0;
        if (directions & kPadUp) {
            part = PRESSED(pad->mLeftY, pad->mPressures[2]);
            self->mLook.x = -(s32)(240.0f * part);
            way.y = -96.0f * part;
        } else if (directions & kPadDown) {
            part = PRESSED(pad->mLeftY, pad->mPressures[3]);
            self->mLook.x = 240.0f * part;
            way.y = 96.0f * part;
        }
        fn_7F28F58C(&way.y, &self->mLook.x);
        if (directions & kPadLeft) {
            part = PRESSED(pad->mLeftX, pad->mPressures[1]);
            yaw = 400;
            way.x = -96.0f * part;
        } else if (directions & kPadRight) {
            part = PRESSED(pad->mLeftX, pad->mPressures[0]);
            yaw = -400;
            way.x = 96.0f * part;
        }
        if (moves) {
            TransformDirections(&way, &way, 1);
            PSVEC4Add(&self->mEye, &way, &self->mEye);
            self->mLook.y = self->mControl.mRotation.y + (s32)(yaw * part);
        }
    }
}

/* Somebody has kicked the box away (a guess). */
#define CHECK_CANCELED(self)                                            \
    SnakeSharedSet(0x6000000);                                             \
    SnakeBeginActNamed(self, fn_7F2B2438, "CB_BoxCanceled")

/* He sits in it. xa70_ 1: there is no room to pull his legs in (a guess). */
void BoxSitAct(SnakeActor* self, s32 time) {
    SnakeSharedSet(0x100002000000LL);
    SnakeOwnSet(0x20400100);
    lbl_80580A90.y = self->mControl.x38_[1] + lbl_7F485D64[1];
    if (time == 0) {
        SnakeSetPose(self, 0);
        if (self->xf48_ & 0x8000) {
            self->xa70_ = 1;
        } else if (SnakeSharedHas(0x400000000000LL) != 0) {
            self->xa70_ = 1;
        }
        fn_7F28FD90(self->xfac_, 3);
    }
    if (self->xa70_ == 0) {
        if (fn_7F298744(self) == 2) {
            self->xa70_ = 1;
        } else {
            SnakeOwnSet(0x20);
            SnakeSetMotion(self, lbl_80580B64->x410_[53], 0, 6);
            self->mItemState = self->mSlope;
            goto placed;
        }
    }
    SnakeSetMotion(self, 0, 0, 6);
    SnakeSharedSet(0x40000);
    self->mItemState = 0;
    if (!(self->xf48_ & 0x8000) && SnakeSharedHas(0x400000000000LL) == 0) {
        self->xa70_ = 0;
    }
placed:
    SnakeSharedSet(0x4000);
    fn_7F02407C(&self->mControl, 248.0f);
    if (SnakeSharedHas(1) != 0) {
        if (self->xa70_ == 0) {
            self->mEye.y = 360.0f + self->mControl.mPosition.y;
        } else {
            self->mEye.y = 500.0f + self->mControl.mPosition.y;
        }
        BoxLookOut(self);
    } else if (lbl_80580B64->mGoalYaw >= 0) {
        SnakeBeginAct(self, BoxWalkAct);
    }
    if (SnakeSharedHas(0x8000000000000LL) != 0) {
        CHECK_CANCELED(self);
    }
}

/* His motions with it. */
#define WALK_CARRIED()                                                  \
    SnakeSetMotion(self, lbl_80580B64->x410_[58], 0, frames);              \
    SnakeSharedSet(0x100000000000000LL)

#define WALK(howHard, isSlow, isFast)                                   \
    if (self->xa70_ == 1) {                                             \
        if (SnakeSharedHas(0x400000000000LL) != 0) {                       \
            WALK_CARRIED();                                             \
        } else if (isSlow) {                                            \
            SnakeSetMotion(self, kMotionSneaks, 0, frames);                \
            SnakeSharedSet(0x100000000000000LL);                           \
        } else if (fn_7F29E238(self)) {                                 \
            SnakeSetMotion(self, kMotionRunsUp, 0, frames);                \
        } else {                                                        \
            SnakeSetMotion(self, kMotionRuns, 0, frames);                  \
        }                                                               \
    } else if (SnakeSharedHas(0x400000000000LL) != 0) {                    \
        WALK_CARRIED();                                                 \
    } else if (isSlow) {                                                \
        SnakeSetMotion(self, lbl_80580B64->x410_[56], 0, frames);          \
        SnakeSharedSet(0x100000000000000LL);                               \
    } else if (isFast) {                                                \
        SnakeSetMotion(self, lbl_80580B64->x410_[55], 0, frames);          \
    } else {                                                            \
        SnakeSetMotion(self, lbl_80580B64->x410_[55], 0, frames);          \
        SnakeSharedSet(0x200000000000000LL);                               \
    }

/* He walks with it. */
void BoxWalkAct(SnakeActor* self, s32 time) {
    s32 frames;

    SnakeSharedSet(0x100002000000LL);
    SnakeOwnSet(0x400100);
    lbl_80580A90.y = self->mControl.x38_[1] + lbl_7F485D64[1];
    frames = 6;
    if (time == 0) {
        frames = 4;
    }
    SnakeSharedSet(0x80000004000LL);
    fn_7F02407C(&self->mControl, 248.0f);
    if (self->xf48_ & 0x8000) {
        self->xa70_ = 1;
    } else if (SnakeSharedHas(0x400000000000LL) != 0) {
        self->xa70_ = 1;
    } else {
        self->xa70_ = 0;
    }
    if (self->xa70_ == 0) {
        SnakeOwnSet(0x20);
        self->mItemState = self->mSlope;
        if (fn_7F298744(self) != 2) {
            goto placed;
        }
        self->xa70_ = 1;
    }
    if (SnakeSharedHas(0x400000000000LL) == 0) {
        SnakeSharedSet(0x40000);
    }
    self->mItemState = 0;
placed:
    if (lbl_80580B64->mGoalYaw < 0 || SnakeSharedHas(1) != 0 || lbl_805577E8 != 0) {
        SnakeOwnSet(0x2000000);
        if (self->xa70_ == 0) {
            SnakeStopTurning(self);
            SnakeBeginAct(self, BoxPullOverAct);
        } else {
            SnakeBeginAct(self, BoxSitAct);
        }
        return;
    }
    self->mControl.mTurn.y = lbl_80580B64->mGoalYaw;
    if (self->mPad->mSticks & kStickLeft) {
        s32 push = self->mPad->mLeftX - 0x80;
        s32 pushY = self->mPad->mLeftY - 0x80;

        if (push < 0) {
            push = -push;
        }
        if (pushY < 0) {
            pushY = -pushY;
        }
        if (push < pushY) {
            push = pushY;
        }
        if (push >= 1) {
            WALK(push, push < 0x50, push < 0x7C);
        }
    } else {
        s32 push = self->mPad->mPressures[2];

        if (push < self->mPad->mPressures[3]) {
            push = self->mPad->mPressures[3];
        }
        if (push < self->mPad->mPressures[1]) {
            push = self->mPad->mPressures[1];
        }
        if (push < self->mPad->mPressures[0]) {
            push = self->mPad->mPressures[0];
        }
        WALK(push, push / 2 < 0x40, push / 2 < 0x7C);
    }
    if (self->mLowMotion == lbl_80580B64->x410_[56]) {
        if (time % 35 == 0) {
            SoundPlayAt(0x871, &gSnakePosition, 0);
        }
    } else if (self->mLowMotion == lbl_80580B64->x410_[55]) {
        if (time % 20 == 0) {
            SoundPlayAt(0x871, &gSnakePosition, 0);
        }
    }
    if (self->mLowMotion == lbl_80580B64->x410_[56]) {
        if (SnakeSharedHas(HAS_WINTER_SUIT) != 0) {
            fn_7F28FD0C(self->xfac_, 0, 1, 36);
        } else {
            fn_7F28FD0C(self->xfac_, 0, 37, 7);
        }
    } else if (self->mLowMotion == lbl_80580B64->x410_[55]) {
        if (SnakeSharedHas(HAS_WINTER_SUIT) != 0) {
            fn_7F28FD0C(self->xfac_, 0, 25, 4);
        } else {
            fn_7F28FD0C(self->xfac_, 0, 22, 2);
        }
    }
    if (SnakeSharedHas(0x8000000000000LL) != 0) {
        CHECK_CANCELED(self);
    }
    if (self->xa4c_ > 32) {
        SnakeSharedSet(0x400000000000000LL);
    }
}

/* He pulls it over himself, or sits down in it again. */
void BoxPullOverAct(SnakeActor* self, s32 time) {
    SnakeSharedSet(0x100002000000LL);
    SnakeOwnSet(0x2400120);
    lbl_80580A90.y = self->mControl.x38_[1] + lbl_7F485D64[1];
    if (time == 0) {
        SnakeSetPose(self, 0);
        if (self->xf48_ & 0x8000) {
            SnakeSetMotion(self, 0, 0, 6);
            SnakeSharedSet(0x44000);
            SnakeBeginAct(self, BoxSitAct);
            return;
        }
        SnakeSetMotion(self, lbl_80580B64->x410_[57], 0, 6);
    }
    if (fn_7F298744(self) == 2) {
        SnakeSetMotion(self, 0, 0, 6);
        SnakeSharedSet(0x44000);
        SnakeBeginAct(self, BoxSitAct);
        return;
    }
    if (time == 80 || time == 220) {
        SoundPlayAt(0x870, &gSnakePosition, 0);
    }
    SnakeSharedSet(0x4000);
    fn_7F02407C(&self->mControl, 248.0f);
    if (IS_DONE(self) || SnakeSharedHas(1) != 0 || lbl_80580B64->mGoalYaw >= 0) {
        SnakeBeginAct(self, BoxSitAct);
    }
    if (SnakeSharedHas(0x8000000000000LL) != 0) {
        CHECK_CANCELED(self);
    }
}
