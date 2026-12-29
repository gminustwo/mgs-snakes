#include "Engine/GameState.h"
#include "Engine/Math.h"
#include "Engine/Transform.h"
#include "Game/Camera.h"
#include "Game/Ground.h"
#include "Game/LiquidFight.h"
#include "Game/SnakeActor.h"
#include "Game/SnakeLook.h"

/* Snake takes hold of somebody from behind: he stands with him, squeezes, drags him along and lets him go. Parts of one long source file
 * with what is before and after them. */

enum {                              /* places in SnakeActor.x410_, by where they are used here */
    kMotionHolds = 33,
    kMotionSqueezes = 34,
    kMotionBreaks = 35,
    kMotionDrags = 36,
    kMotionLetsGo = 37,
    kMotionLosesHim = 38,
    kMotionTakes = 40,
    kMotionTakesLater = 41
};

enum {                              /* TargetTouch.xc_ of the one he holds (guesses) */
    kHeldIsDragged = 0x100,
    kHeldIsSqueezed = 0x1000,
    kHeldBreaks = 0x4000,
    kHeldIsTaken = 0x8000
};

enum { kGone = 1, kGoneByItself = 0x20000 };        /* SnakeActor.x87c_ */

#define kSnakeHolds 0xFE1C48        /* SnakeActor.mActName */
#define kSnakeLetsGo 0x856142
#define kHasTaken 2                  /* Target.mHit: it has touched somebody */
#define HELD(self) ((Control*)(self)->mHeld->x0_)

void fn_7F2A8D5C(SnakeActor* self, s32 time) {
    if (time == 0) {
        SnakeSetMotion(self, lbl_80580B64->x410_[kMotionHolds], 0, 6);
        fn_7F28FD90(self->xfac_, 3);
        self->mActName = kSnakeHolds;
    }
    SnakeOwnSet(0x6300);
    SnakePartPlace(self, 12, &self->mEye);
    SnakeSharedSet(0x6000000);
    {
        Vec4 back;
        Angles angles;
        u32 pressed;

        lbl_7F4860C4[0] = 0xA0;
        back = (Vec4){ 0.0f, 0.0f, 0.0f, 0.0f };
        angles = (Angles){ 0, self->mControl.mRotation.y, 0, 0 };
        if (SnakeSharedHas(1)) {
            if (SnakeFindWall(self->mControl.mMap, &self->mEye, &lbl_7F493220, &angles, 0xF, 0x10, 0x10, 850.0f)) {
                back.z = -300.0f;
            } else {
                back.z = -150.0f;
            }
            TransformMake(&self->mEye, &angles);
            TransformPoints(&back, &self->mEye, 1);
        }
        if (self->mHeld == NULL || (self->x87c_ & kGone)) {
            SnakeBeginAct(self, fn_7F2A9780);
            if (!(self->x87c_ & kGoneByItself)) {
                self->xa70_ = 1;
            }
            SnakeLetGo(self);
            return;
        }
        pressed = self->mPad->mPressed;
        if (AbsF(self->mControl.mPosition.y - HELD(self)->mPosition.y) > 2000.0f) {
            SnakeLetGo(self);
            SnakeBeginAct(self, fn_7F2A9780);
            self->xa70_ = 1;
            return;
        }
        if (!(self->mPad->mButtons & kPadSquare)) {
            if (++self->xa70_ == 8) {
                SnakeLetGo(self);
                SnakeBeginAct(self, fn_7F2A9780);
                self->xa70_ = 1;
                return;
            }
        } else if (pressed & kPadSquare) {
            SnakeBeginAct(self, fn_7F2A903C);
        } else if (SnakeSharedHas(1)) {
            fn_7F2994D4(self);
        } else if (self->mPad->mButtons & kPadDirections) {
            SnakeBeginAct(self, fn_7F2A94D0);
        }
        fn_7F2A7FA4(0x800000000LL);
        fn_7F02705C(self->mView);
    }
}

void fn_7F2A903C(SnakeActor* self, s32 time) {
    SnakeOwnSet(0x6300);
    SnakeSharedSet(0x6000000);
    SnakePartPlace(self, 12, &self->mEye);
    {
        Vec4 back;
        Angles angles;

        lbl_7F4860C4[0] = 0xA0;
        back = (Vec4){ 0.0f, 0.0f, 0.0f, 0.0f };
        angles = (Angles){ 0, self->mControl.mRotation.y, 0, 0 };
        if (SnakeSharedHas(1)) {
            if (SnakeFindWall(self->mControl.mMap, &self->mEye, &lbl_7F493220, &angles, 0xF, 0x10, 0x10, 850.0f)) {
                back.z = -300.0f;
            } else {
                back.z = -150.0f;
            }
            TransformMake(&self->mEye, &angles);
            TransformPoints(&back, &self->mEye, 1);
        }
    }
    if (self->mHeld == NULL) {
        SnakeBeginAct(self, fn_7F2A9780);
        if (!(self->x87c_ & kGoneByItself)) {
            self->xa70_ = 1;
        }
        SnakeLetGo(self);
        return;
    }
    if (time == 0) {
        self->mLowMotion = -1;
        SnakeSetMotion(self, lbl_80580B64->x410_[kMotionSqueezes], 0, 6);
        self->mHeld->xc_ |= kHeldIsSqueezed;
        self->mActName = kSnakeHolds;
        if (++self->xf70_ >= 10) {
            self->mHeld->xc_ |= kHeldBreaks;
            SnakeBeginAct(self, fn_7F2A9324);
            return;
        }
    }
    if (AbsF(self->mControl.mPosition.y - HELD(self)->mPosition.y) > 2000.0f) {
        SnakeLetGo(self);
        SnakeBeginAct(self, fn_7F2A9780);
        self->xa70_ = 1;
        return;
    }
    if (self->x87c_ & kGone) {
        SnakeBeginAct(self, fn_7F2A9780);
        if (!(self->x87c_ & kGoneByItself)) {
            self->xa70_ = 1;
        }
        SnakeLetGo(self);
        return;
    }
    fn_7F2A7FA4(0x800000000LL);
    if (self->mPad->mPressed & kPadSquare) {
        self->mActTime = 0;
    }
    if (self->mBody.mMotion->mLayers[0].mFlags & 4) {
        SnakeBeginAct(self, fn_7F2A8D5C);
    }
    fn_7F02705C(self->mView);
}

void fn_7F2A9324(SnakeActor* self, s32 time) {
    if (time == 0) {
        SnakeSetMotion(self, lbl_80580B64->x410_[kMotionBreaks], 0, 6);
        self->mActName = kSnakeHolds;
    }
    {
        Vec4 back;
        Angles angles;

        lbl_7F4860C4[0] = 0xA0;
        back = (Vec4){ 0.0f, 0.0f, 0.0f, 0.0f };
        angles = (Angles){ 0, self->mControl.mRotation.y, 0, 0 };
        if (SnakeSharedHas(1)) {
            if (SnakeFindWall(self->mControl.mMap, &self->mEye, &lbl_7F493220, &angles, 0xF, 0x10, 0x10, 850.0f)) {
                back.z = -300.0f;
            } else {
                back.z = -150.0f;
            }
            TransformMake(&self->mEye, &angles);
            TransformPoints(&back, &self->mEye, 1);
        }
    }
    SnakePartPlace(self, 12, &self->mEye);
    SnakeOwnSet(0x6302);
    SnakeSharedSet(0x6000000);
    if (self->mBody.mMotion->mLayers[0].mFlags & 4) {
        SnakeLetGo(self);
        SnakeBeginAct(self, SnakeStandAct);
    }
    fn_7F02705C(self->mView);
}

void fn_7F2A94D0(SnakeActor* self, s32 time) {
    if (time == 0) {
        if (self->mHeld != NULL) {
            self->mHeld->xc_ |= kHeldIsDragged;
        }
        SnakeSetMotion(self, lbl_80580B64->x410_[kMotionDrags], 0, 6);
        self->mActName = kSnakeHolds;
    }
    SnakePartPlace(self, 12, &self->mEye);
    SnakeSharedSet(0x80000000000LL);
    fn_7F2A7FA4(0x800000000LL);
    SnakeSharedSet(0x6000000);
    SnakeOwnSet(0x6300);
    lbl_7F4860C4[0] = 0xA0;
    if (self->mHeld == NULL || (self->x87c_ & kGone)) {
        SnakeBeginAct(self, fn_7F2A9780);
        if (!(self->x87c_ & kGoneByItself)) {
            self->xa70_ = 1;
        }
        SnakeLetGo(self);
        return;
    }
    if (AbsF(self->mControl.mPosition.y - HELD(self)->mPosition.y) > 2000.0f) {
        SnakeLetGo(self);
        SnakeBeginAct(self, fn_7F2A9780);
        self->xa70_ = 1;
        return;
    }
    /* a wall between them, or where he goes in this frame */
    if (fn_7F10B744(self->mControl.mMap, &self->mControl.mPosition, &HELD(self)->mPosition, 0xC, 0x20, 0)) {
        SnakeLetGo(self);
        SnakeBeginAct(self, fn_7F2A9780);
        self->xa70_ = 1;
        return;
    }
    if (fn_7F10B744(self->mControl.mMap, &self->mControl.mPosition, &self->x500_, 0xC, 0x20, 0)) {
        SnakeLetGo(self);
        SnakeBeginAct(self, fn_7F2A9780);
        self->xa70_ = 1;
        return;
    }
    if (SnakeSharedHas(1) || !(self->mPad->mButtons & kPadDirections) || !(self->mPad->mButtons & kPadSquare)) {
        self->mHeld->xc_ &= ~kHeldIsDragged;
        SnakeBeginAct(self, fn_7F2A8D5C);
        return;
    }
    if (self->mPad->mPressed & kPadSquare) {
        self->mHeld->xc_ &= ~kHeldIsDragged;
        SnakeBeginAct(self, fn_7F2A903C);
        return;
    }
    lbl_80580B64->mGoalYaw = (lbl_80580B64->mGoalYaw + 0x800) & 0xFFF;      /* he goes backwards */
    fn_7F29A03C(self);
    fn_7F02705C(self->mView);
    fn_7F28FD0C(self->xfac_, 0, 1, 34);
}

void fn_7F2A9780(SnakeActor* self, s32 time) {
    if (lbl_80561908) {
        SnakeBeginAct(self, fn_7F2B3704);
        return;
    }
    SnakeOwnSet(0x6300);
    SnakeSharedSet(0x6000000);
    SnakePartPlace(self, 12, &self->mEye);
    lbl_7F4860C4[0] = 0xA0;
    if (time == 0) {
        self->mActName = kSnakeLetsGo;
        if (self->mHitFlags & 0x40000) {
            SnakeSetMotion(self, 0x16B, 0, 6);
        } else if (self->xa70_ == 1) {
            SnakeSetMotion(self, lbl_80580B64->x410_[kMotionLosesHim], 0, 6);
        } else {
            SnakeSetMotion(self, lbl_80580B64->x410_[kMotionLetsGo], 0, 6);
        }
        self->mHitFlags &= ~0x40000;
        self->mActName = kSnakeHolds;
    }
    {
        Vec4 back;
        Angles angles;

        back = (Vec4){ 0.0f, 0.0f, 0.0f, 0.0f };
        angles = (Angles){ 0, self->mControl.mRotation.y, 0, 0 };
        if (SnakeSharedHas(1)) {
            if (SnakeFindWall(self->mControl.mMap, &self->mEye, &lbl_7F493220, &angles, 0xF, 0x10, 0x10, 850.0f)) {
                back.z = -300.0f;
            } else {
                back.z = -150.0f;
            }
            TransformMake(&self->mEye, &angles);
            TransformPoints(&back, &self->mEye, 1);
        }
    }
    if (self->mBody.mMotion->mLayers[0].mFlags & 4) {
        SnakeBeginAct(self, SnakeStandAct);
    }
    fn_7F02705C(self->mView);
}

void fn_7F2A99B8(SnakeActor* self, s32 time) {
    s32 frames = self->xa4c_;

    SnakeOwnSet(0x6300);
    SnakeSharedSet(0x6000000);
    if (time == 0) {
        SnakeSetPose(self, 0);
        SnakeSetBlow(self, 0x11000000, 6, 100.0f, 650.0f, 100.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0x400000000LL, fn_7F2A7D2C);
        return;
    }
    if (frames == 1) {
        if (!(self->mBlow.mHit & kHasTaken)) {
            SnakeSetBlow(self, 0x11000000, 10, 100.0f, 650.0f, 100.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0x400000000LL, fn_7F2A7D2C);
            return;
        }
        self->mHeld->xc_ |= kHeldIsTaken;
        SnakeSetMotion(self, lbl_80580B64->x410_[kMotionTakes], 0, 6);
        self->xa70_ = 1;
    }
    if (frames == 2 && self->xa70_ == 0) {
        if (!(self->mBlow.mHit & kHasTaken)) {
            SnakeLetGo(self);
            SnakeBeginAct(self, GrabLyingAct);
            return;
        }
        self->mHeld->xc_ |= kHeldIsTaken;
        SnakeSetMotion(self, lbl_80580B64->x410_[kMotionTakesLater], 0, 6);
        self->xa70_ = 1;
    }
    if (self->mBody.mMotion->mLayers[0].mFlags & 4) {
        SnakeLetGo(self);
        if (self->mPad->mButtons & kPadDirections) {
            SnakeSetMotion(self, lbl_80580B64->mMotions[3], 0, 6);
            SnakeBeginActNamed(self, SnakeMoveAct, "StandRun");
        } else {
            SnakeBeginAct(self, SnakeStandAct);
        }
    }
}

void fn_7F2AD710(SnakeActor* self, s32 time) {
    SnakeOwnSet(0x1002300);
    SnakeSharedSet(0x6000000);
    if (time == 0) {
        if (self->xf40_ == 0) {
            SnakeSetBlow(self, 0x11001000, -1, 300.0f, 650.0f, 300.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 650.0f, 0x200000000000LL,
                        fn_7F2A7E2C);
        } else {
            SnakeBeginAct(self, PlantC4FloorAct);
        }
    } else if (self->mBlow.mHit & kHasTaken) {
        SnakeBeginAct(self, PlantC4OnHeldAct);
    } else {
        SnakeBeginAct(self, PlantC4FloorAct);
    }
}
