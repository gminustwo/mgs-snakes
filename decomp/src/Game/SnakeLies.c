#include "Engine/Pad.h"
#include "Engine/Vector.h"
#include "Game/SnakeActor.h"
#include "Game/SnakeOrder.h"
#include "Game/SoundPlace.h"
#include "Sdk/MTX.h"

/* Snake crawls through a narrow place, the map's box 0xC39DE4 (a duct, a guess): the first person begins there by itself and ends when he
 * is out. Parts of one long source file with what is before and after them. */

enum {                              /* places in SnakeActor.mMotions, by where they are used here */
    kMotionLies = 13,
    kMotionForward = 14,
    kMotionBackward = 15,
    kMotionForwardFast = 16
};

enum { kWalls = 3, kNoRoom = 4 };   /* what fn_7F297C04 returns: a wall in front, behind; he doesn't fit */

#define SQUARE_DOES_NOTHING(self) ((self)->mWeapon == 9 || (self)->mWeapon == 8 || (self)->mWeapon == 21)

void fn_7F2A41E4(SnakeActor* self, s32 time) {
    s32 walls;

    SnakeOwnSet(0x302);
    fn_7F29800C(self, 500.0f);
    walls = fn_7F297C04(self, &self->mControl.mRotation);
    if (!(walls & kNoRoom) && (walls & kWalls) != kWalls) {
        if (walls & 1) {
            SnakeOwnSet(0x2040000);
            PSVEC4Add(&self->mControl.mStep, &self->mPushes[0], &self->mControl.mStep);
        } else if (walls & 2) {
            SnakeOwnSet(0x2040000);
            PSVEC4Add(&self->mControl.mStep, &self->mPushes[1], &self->mControl.mStep);
        }
    }
    if (self->xa4c_ == 60 || self->mLowMotion == lbl_80580B64->mMotions[kMotionLies]) {
        SnakeEndUnhurt(self);
        SnakeOwnSet(0x10);
        if (!fn_7F29ADE0(self)) {
            SnakeForcedEyesOff(self);
            SnakeBeginAct(self, SnakeLieAct);
        } else {
            u32 buttons;

            SnakeForcedEyesOn(self);
            buttons = self->mPad->mButtons;
            if (buttons & kPadUp) {
                SnakeBeginAct(self, fn_7F2A45FC);
            } else if (buttons & kPadDown) {
                SnakeBeginAct(self, fn_7F2A4850);
            } else {
                SnakeBeginAct(self, fn_7F2A436C);
            }
        }
    }
    self->xad4_ = 250.0f + self->mControl.mGround;
}

void fn_7F2A436C(SnakeActor* self, s32 time) {
    SnakeSharedSet(0x100000000000LL);
    SnakeOwnSet(0x20000000);
    if (time == 0) {
        SnakeSetMotion(self, lbl_80580B64->mMotions[kMotionLies], 0, 6);
        self->mActName = 0x619A02;
    }
    SnakeOwnSet(1);
    self->mSlope = fn_7F2971E0(self, self->mControl.mRotation.y, 750.0f);
    if (self->mUpperAct == NULL) {
        self->xad4_ = 150.0f + self->mControl.mGround;
    } else {
        self->xad4_ = 250.0f + self->mControl.mGround;
    }
    if (!fn_7F29ADE0(self)) {
        SnakeOwnSet(0x310);
        SnakeForcedEyesOff(self);
        SnakeBeginAct(self, fn_7F2A41E4);
        SnakeSetUnhurt(self, 0);
        return;
    }
    if (!SnakeSharedHas(2)) {
        SnakeForcedEyesOn(self);
    }
    if (SnakeSharedHas(1)) {
        fn_7F2994D4(self);
    } else {
        u32 buttons = self->mPad->mButtons;

        if (self->mUpperAct == NULL) {
            if (buttons & kPadUp) {
                SnakeBeginAct(self, fn_7F2A45FC);
            } else if (buttons & kPadDown) {
                SnakeBeginAct(self, fn_7F2A4850);
            } else {
                fn_7F29AD9C(self);
            }
        } else {
            fn_7F29AD9C(self);
        }
        self->mLook.x = self->mSlope;
    }
    if (self->mWeaponKind->mFlags & 2) {
        SnakeTakeButtons(self);
    } else if ((self->mPad->mPressed & kPadSquare) && SQUARE_DOES_NOTHING(self)) {
        SnakeRefuseSound();
    }
}

/* A sound when the slope that he looks along changes much. */
static void SlopeSound(SnakeActor* self, s32 before, s32 now) {
    s32 way = AngleWay(before, now);

    if (way > 0x40) {
        SoundPlayAt(0x82B, &self->mControl.mPosition, 1);
    } else if (way < -0x40) {
        SoundPlayAt(0x82A, &self->mControl.mPosition, 1);
    }
}

void fn_7F2A45FC(SnakeActor* self, s32 time) {
    s32 slope;
    s32 push;
    u32 buttons;

    SnakeSharedSet(0x180000000000LL);
    if (time == 0) {
        SnakeSetMotion(self, lbl_80580B64->mMotions[kMotionForward], 0, 6);
    }
    slope = self->mSlope;
    self->mSlope = fn_7F2971E0(self, self->mControl.mRotation.y, 750.0f);
    SlopeSound(self, slope, self->mSlope);
    self->mLook.x = self->mSlope;
    push = lbl_80580B64->mStickPush;
    if (push > 0) {
        if (push < 252) {
            SnakeSetMotion(self, lbl_80580B64->mMotions[kMotionForward], 0, 6);
        } else {
            SnakeSetMotion(self, lbl_80580B64->mMotions[kMotionForwardFast], 0, 6);
        }
    }
    if (!fn_7F29ADE0(self)) {
        SnakeOwnSet(0x310);
        SnakeForcedEyesOff(self);
        SnakeBeginAct(self, fn_7F2A41E4);
        SnakeSetUnhurt(self, 0);
        return;
    }
    if (!SnakeSharedHas(2)) {
        SnakeForcedEyesOn(self);
    }
    buttons = self->mPad->mButtons;
    if (!(buttons & kPadDirections) || SnakeSharedHas(1)) {
        SnakeOwnSet(0x10);
        SnakeBeginAct(self, fn_7F2A436C);
        return;
    }
    if (buttons & kPadDown) {
        SnakeOwnSet(0x10);
        SnakeBeginAct(self, fn_7F2A4850);
    } else {
        fn_7F29AD9C(self);
    }
    self->xad4_ = 250.0f + self->mControl.mGround;
    if (self->mWeaponKind->mFlags & 2) {
        SnakeTakeButtons(self);
        if (self->mUpperAct != NULL) {
            SnakeBeginAct(self, fn_7F2A436C);
        }
    } else if ((self->mPad->mPressed & kPadSquare) && SQUARE_DOES_NOTHING(self)) {
        SnakeRefuseSound();
    }
}

void fn_7F2A4850(SnakeActor* self, s32 time) {
    s32 slope;
    u32 buttons;

    SnakeSharedSet(0x180000000000LL);
    if (time == 0) {
        SnakeSetMotion(self, lbl_80580B64->mMotions[kMotionBackward], 0, 6);
    }
    slope = self->mSlope;
    self->mSlope = fn_7F2971E0(self, self->mControl.mRotation.y, 750.0f);
    SlopeSound(self, slope, self->mSlope);
    self->mLook.x = self->mSlope;
    if (!fn_7F29ADE0(self)) {
        SnakeOwnSet(0x310);
        SnakeForcedEyesOff(self);
        SnakeBeginAct(self, fn_7F2A41E4);
        SnakeSetUnhurt(self, 0);
        return;
    }
    if (!SnakeSharedHas(2)) {
        SnakeForcedEyesOn(self);
    }
    buttons = self->mPad->mButtons;
    if (!(buttons & kPadDirections) || SnakeSharedHas(1)) {
        SnakeOwnSet(0x10);
        SnakeBeginAct(self, fn_7F2A436C);
        return;
    }
    if (buttons & kPadUp) {
        SnakeOwnSet(0x10);
        SnakeBeginAct(self, fn_7F2A45FC);
    } else {
        fn_7F29AD9C(self);
    }
    self->xad4_ = 250.0f + self->mControl.mGround;
    if (self->mWeaponKind->mFlags & 2) {
        SnakeTakeButtons(self);
        if (self->mUpperAct != NULL) {
            SnakeBeginAct(self, fn_7F2A436C);
        }
    } else if ((self->mPad->mPressed & kPadSquare) && SQUARE_DOES_NOTHING(self)) {
        SnakeRefuseSound();
    }
}
