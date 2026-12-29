#include "Engine/Math.h"
#include "Engine/Pad.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/AimTarget.h"
#include "Game/Camera.h"
#include "Game/Ground.h"
#include "Game/Meryl.h"
#include "Game/MerylAlly.h"
#include "Game/SnakeActor.h"
#include "Game/SnakeLook.h"
#include "Sdk/MTX.h"

/* Snake reaches out for somebody: for one who lies there, to drag him along (GrabLyingAct), and for one who stands (GrabStandingAct; what
 * follows is in Game/SnakeHold.c). Parts of one long source file with what is before and after them. */

enum {                              /* places in SnakeActor.x410_, by where they are used here */
    kMotionTries = 33,              /* reaches for one who stands, */
    kMotionMisses = 39,
    kMotionHeadTakesHeavy = 43,     /* one who lies: he takes him by the head, */
    kMotionHeadTakes = 44,
    kMotionHeadHolds = 45,
    kMotionHeadDrags = 46,
    kMotionHeadDrops = 47,
    kMotionFeetTakes = 48,          /* or by the feet */
    kMotionFeetHolds = 49,
    kMotionFeetDrags = 50,
    kMotionFeetDrops = 51
};

enum {                              /* SnakeActor.xa70_ while he drags somebody */
    kPhaseReach = 0,
    kPhaseTake = 1,
    kPhaseHold = 2,
    kPhaseDrag = 3,
    kPhaseDrop = 4,
    kPhaseLost = 5,
    kPhaseEnds = 6
};

enum {                              /* TargetTouch.xc_ of the two (guesses) */
    kTouchHead = 0x10,              /* he stands at the head, */
    kTouchFeet = 0x20,              /* or the feet */
    kTouchDragged = 0x100,
    kTouchHeld = 0x1000
};

enum { kGone = 1, kAway = 0x20000 };        /* SnakeActor.x87c_ */
enum { kMerylMotions = 0xC55670 };  /* the file of his motions with Meryl */
enum { kLayerDone = 4 };            /* MotionLayer.mFlags */

#define TOUCH_CONTROL(touch) ((Control*)(touch)->x0_)
#define TOUCH_BODY(touch) ((Body*)(touch)->x4_)

/* The two haven't touched. */
#define TOUCH_FORGET(attack, target)                \
    (target)->mHit &= ~2LL;                         \
    (target)->mKind &= ~(attack)->mKind;            \
    if ((attack)->mTouch->mOther == NULL) {         \
        (attack)->mHit &= ~2LL;                     \
    }

void SnakeSetBlow(SnakeActor* self, s32 flags, s32 part, f32 sizeX, f32 sizeY, f32 sizeZ, f32 offsetX, f32 offsetY, f32 offsetZ,
                 f32 moveX, f32 moveY, f32 moveZ, u64 kind, TargetFunc func) {
    Matrix matrix;
    Vec4 place;
    Vec4 size;
    Vec4 offset;
    Vec4 move;
    Target* target;

    size.x = sizeX;
    size.y = sizeY;
    size.z = sizeZ;
    offset.x = offsetX;
    offset.y = offsetY;
    offset.z = offsetZ;
    move.x = moveX;
    move.y = moveY;
    move.z = moveZ;
    if (part >= 0) {
        TransformSet(&self->mBody.mObject->mParts[part].mMatrix);
    } else {
        TransformSet(&self->mBody.mObject->mMatrix);
    }
    TransformMove(&move);
    TransformGet2(&matrix);
    MatrixGetPlace(&matrix, &place);
    target = &self->mBlow;
    TargetInit(target, flags, gCurrentMap, 2, &size, &offset);
    TargetSetKind(target, kind);
    TargetSetTouch(target, &self->mBlowTouch, (s32)&self->mControl, (s32)&self->mBody);
    if (func != NULL) {
        TargetSetFunc(target, func, self);
    }
    TargetSetPlace(target, &place, gCurrentMap);
    TargetAdd(target);
}

AimTarget* fn_7F2A7834(SnakeActor* self, AimTarget* target) {
    Vec4 at;

    if (target == NULL) {
        return NULL;
    }
    MatrixGetPlace(target->mMatrix, &at);
    if (fn_7F10B744(self->mControl.mMap, &self->mControl.mPosition, &at, 15, 0x30, 0x30)) {
        return NULL;
    }
    return target;
}

s32 fn_7F2A78A8(SnakeActor* self, Target* target) {
    if (target == NULL) {
        return 0;
    }
    return fn_7F10B744(self->mControl.mMap, &self->mControl.mPosition, &target->mPosition, 0x4F, 0x84, 0x84) != 0;
}

/* He reaches for somebody who lies there. */
static void GrabLyingHits(Target* attack, Target* target, void* data) {
    SnakeActor* self = data;
    Vec4 way;
    f32 head, feet;
    f32 x, z;
    Body* mine;
    Body* other;

    if (!(target->mFlags & 0x100) || attack->mTouch->mOther != NULL || attack->mPosition.y < target->mPosition.y
        || fn_7F2949E4(self, &TOUCH_CONTROL(attack->mTouch)->mPosition, &TOUCH_CONTROL(target->mTouch)->mPosition)) {
        TOUCH_FORGET(attack, target);
        return;
    }
    mine = TOUCH_BODY(attack->mTouch);
    other = TOUCH_BODY(target->mTouch);
    way.x = mine->mObject->mMatrix.mRow[3].x - other->mObject->mParts[12].mMatrix.mRow[3].x;
    way.y = 0.0f;
    way.z = mine->mObject->mMatrix.mRow[3].z - other->mObject->mParts[12].mMatrix.mRow[3].z;
    head = VecLength(&way);
    x = (other->mObject->mParts[16].mMatrix.mRow[3].x + other->mObject->mParts[20].mMatrix.mRow[3].x) / 2.0f;
    z = (other->mObject->mParts[16].mMatrix.mRow[3].z + other->mObject->mParts[20].mMatrix.mRow[3].z) / 2.0f;
    way.x = mine->mObject->mMatrix.mRow[3].x - x;
    way.y = 0.0f;
    way.z = mine->mObject->mMatrix.mRow[3].z - z;
    feet = VecLength(&way);
    if (head > 750.0f && feet > 750.0f) {
        TOUCH_FORGET(attack, target);
        return;
    }
    way.x = other->mObject->mParts[0].mMatrix.mRow[3].x - mine->mObject->mParts[0].mMatrix.mRow[3].x;
    way.z = other->mObject->mParts[0].mMatrix.mRow[3].z - mine->mObject->mParts[0].mMatrix.mRow[3].z;
    self->xa74_ = VecYaw(&way);
    attack->mTouch->xc_ |= target->mTouch->xc_;
    if (head < feet) {
        attack->mTouch->xc_ |= kTouchHead;
        target->mTouch->xc_ |= kTouchHead;
    } else {
        attack->mTouch->xc_ |= kTouchFeet;
        target->mTouch->xc_ |= kTouchFeet;
    }
    TargetsTouch(attack, target);
}

/* He reaches for somebody who stands. */
static void GrabStandingHits(Target* attack, Target* target, void* data) {
    SnakeActor* self = data;

    if (target->mTouch == NULL || (target->mTouch->xc_ & 0x9000) || (TOUCH_CONTROL(target->mTouch)->mMode & 0x20)
        || attack->mTouch->mOther != NULL || (target->mFlags & 0x100)
        || fn_7F2949E4(self, &TOUCH_CONTROL(attack->mTouch)->mPosition, &TOUCH_BODY(target->mTouch)->mObject->mMatrix.mRow[3])) {
        TOUCH_FORGET(attack, target);
        if (TOUCH_CONTROL(target->mTouch)->mMode & 0x20) {
            self->mHitFlags |= 0x40000;
        }
        return;
    }
    TargetsTouch(attack, target);
}

void fn_7F2A7D2C(Target* attack, Target* target, void* data) {
    SnakeActor* self = data;

    if (target->mTouch == NULL || (target->mTouch->xc_ & 0x9000) || attack->mTouch->mOther != NULL || (target->mFlags & 0x100)
        || fn_7F2949E4(self, &TOUCH_CONTROL(attack->mTouch)->mPosition, &TOUCH_BODY(target->mTouch)->mObject->mMatrix.mRow[3])) {
        TOUCH_FORGET(attack, target);
        return;
    }
    TargetsTouch(attack, target);
}

void fn_7F2A7E2C(Target* attack, Target* target, void* data) {
    SnakeActor* self = data;

    if (target->mTouch == NULL || attack->mTouch->mOther != NULL || (target->mTouch->xc_ & 0x100000) || (target->mFlags & 0x100)
        || fn_7F2949E4(self, &TOUCH_CONTROL(attack->mTouch)->mPosition, &TOUCH_CONTROL(target->mTouch)->mPosition)
        || AngleBetween(self->mControl.mRotation.y, TOUCH_CONTROL(target->mTouch)->mRotation.y) > 0x200) {
        TOUCH_FORGET(attack, target);
        return;
    }
    TargetsTouch(attack, target);
    target->mHit &= ~2LL;
    target->mKind &= ~attack->mKind;
    target->mTouch->mOther = NULL;
    self->mHeldTarget = target;
    self->mHeldTouch = target->mTouch;
}

void fn_7F2A7FA4(u64 bits) {
    SnakeActor* self = lbl_80580B64;

    if (self->mHeld != NULL) {
        Control* control = TOUCH_CONTROL(self->mHeld);

        if (control != NULL) {
            if (!(control->mMode & 0x10)) {
                SnakeSharedSet(bits);
            }
            if (self->mItem == 8) {
                fn_7F07AA5C(0, 0x8000000000040000LL);
            }
        }
    }
}

static void GrabBend(SnakeActor* self) {
    Vec4 from;
    Vec4 to;
    Vec4 way;
    Angles angles;
    Object* object;
    s16 pitch;

    if (self->mHeld == NULL) {
        return;
    }
    from.x = self->mControl.mPosition.x;
    from.y = self->mControl.mGround;
    from.z = self->mControl.mPosition.z;
    object = TOUCH_BODY(self->mHeld)->mObject;
    to.x = object->mMatrix.mRow[3].x;
    to.y = object->mMatrix.mRow[3].y;
    to.z = object->mMatrix.mRow[3].z;
    if (fn_7F106A30(gShownGrounds, &to, 15, 0x4010) & 1) {
        to.y = fn_7F106FDC();
    }
    PSVEC4Subtract(&to, &from, &way);
    VecToAngles(&way, &angles);
    if (angles.x > 0x800) {
        angles.x -= 0x1000;
    } else if (angles.x < -0x800) {
        angles.x += 0x1000;
    }
    pitch = angles.x;
    if (pitch < 0) {
        pitch = pitch * 2 / 3;
        angles.y = 0;
        angles.z = 0;
        angles.x = pitch;
        fn_7F297100(self, &angles, 1);
    }
}

/* Has he lost the one he holds? The first is the way to him, the second what he moved in the last frame. */
#define GRAB_CHECK(self)                                                                                                            \
    if (fn_7F10B744((self)->mControl.mMap, &(self)->mControl.mPosition, &TOUCH_CONTROL((self)->mHeld)->mPosition, 12, 0x20, 0)) {   \
        (self)->xa70_ = kPhaseLost;                                                                                                 \
        break;                                                                                                                      \
    }                                                                                                                               \
    if (fn_7F10B744((self)->mControl.mMap, &(self)->mControl.mPosition, &(self)->x500_, 12, 0x20, 0)) {                             \
        (self)->xa70_ = kPhaseLost;                                                                                                 \
        break;                                                                                                                      \
    }                                                                                                                               \
    if (AbsF((self)->mControl.mPosition.y - TOUCH_CONTROL((self)->mHeld)->mPosition.y) > 2000.0f) {                                 \
        (self)->xa70_ = kPhaseLost;                                                                                                 \
        break;                                                                                                                      \
    }

void GrabLyingAct(SnakeActor* self, s32 time) {
    s32 how;

    SnakeOwnSet(0x6300);
    SnakeSharedSet(0x6000000);
    lbl_7F4860C4[0] = 0x140;
    if (time == 0) {
        SnakeSetBlow(self, 0x1000000, 0, 300.0f, 950.0f, 300.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0x800000000LL, GrabLyingHits);
        self->mActName = 0xE56717;
        return;
    }
    switch (self->xa70_) {
    case kPhaseReach:
        if (self->xa4c_ <= 1) {
            if (!(self->mBlow.mHit & 2)
                || (self->mBlow.mTouch->mOther != NULL
                    && (fn_7F10B744(self->mControl.mMap, &self->mControl.mPosition, &TOUCH_CONTROL(self->mHeld)->mPosition, 12, 0x20, 0)
                        || fn_7F10B744(self->mControl.mMap, &self->mControl.mPosition, &self->x500_, 12, 0x20, 0)))) {
                SnakeLetGo(self);
                if (self->xf40_ == 0) {
                    if (lbl_80580B64->mGoalYaw < 0) {
                        SnakeBeginAct(self, SnakeStandAct);
                    } else {
                        SnakeBeginActNamed(self, SnakeMoveAct, "StandRun");
                    }
                } else {
                    SnakeBeginAct(self, SnakeSquatAct);
                }
                break;
            }
            SnakeSetPose(self, 0);
            self->mControl.mTurn.y = self->xa74_;
        }
        self->xa70_++;
        SnakeOwnSet(2);
        SnakeEyesOff(self);
        break;
    case kPhaseTake:
        SnakeOwnSet(0x22);
        if (self->x87c_ & kGone) {
            self->xa70_ = kPhaseLost;
            break;
        }
        how = MerylHowSheLies();
        if (how == -1) {
            how = fn_7F07AA00();
        }
        switch (how) {
        case -1:
            if (self->x87c_ & kTouchHead) {
                if (self->mHeld->xc_ & 4) {
                    SnakeSetMotion(self, lbl_80580B64->x410_[kMotionHeadTakesHeavy], 0, 6);
                } else {
                    SnakeSetMotion(self, lbl_80580B64->x410_[kMotionHeadTakes], 0, 6);
                }
            } else {
                SnakeSetMotion(self, lbl_80580B64->x410_[kMotionFeetTakes], 0, 6);
            }
            break;
        case 0:
            SnakeSetMotionFile(self, kMerylMotions);
            if (self->x87c_ & kTouchHead) {
                SnakeSetMotion(self, 0, 0, 6);
            } else {
                SnakeSetMotion(self, 3, 0, 6);
            }
            break;
        case 1:
            SnakeSetMotionFile(self, kMerylMotions);
            if (self->x87c_ & kTouchHead) {
                SnakeSetMotion(self, 1, 0, 6);
            } else {
                SnakeSetMotion(self, 4, 0, 6);
            }
            break;
        case 2:
            SnakeSetMotionFile(self, kMerylMotions);
            if (self->x87c_ & kTouchHead) {
                SnakeSetMotion(self, 2, 0, 6);
            } else {
                SnakeSetMotion(self, 5, 0, 6);
            }
            break;
        }
        self->mControl.mFlags |= 0x40;
        GrabBend(self);
        GRAB_CHECK(self);
        if (self->mBody.mMotion->mLayers[0].mFlags & kLayerDone) {
            if (how != -1) {
                fn_7F290F68(self);
            }
            fn_7F28FD90(self->xfac_, 3);
            self->xa70_++;
        }
        break;
    case kPhaseHold:
        if (self->x87c_ & kTouchHead) {
            SnakeSetMotion(self, lbl_80580B64->x410_[kMotionHeadHolds], 0, 6);
        } else {
            SnakeSetMotion(self, lbl_80580B64->x410_[kMotionFeetHolds], 0, 6);
        }
        if (self->x87c_ & kTouchHead) {
            Angles angles;

            angles = (Angles){ 0, self->mControl.mRotation.y, 0, 0 };
            if (SnakeSharedHas(1)
                && SnakeFindWall(self->mControl.mMap, &self->mEye, &lbl_7F493220, &angles, 15, 0x10, 0x10, 650.0f)) {
                self->mEye.y += 80.0f;
            }
        }
        if (self->x87c_ & kGone) {
            self->xa70_ = kPhaseLost;
            break;
        }
        GrabBend(self);
        GRAB_CHECK(self);
        if (!(self->mPad->mButtons & kPadSquare)) {
            self->xa70_ = kPhaseDrop;
            break;
        }
        if (SnakeSharedHas(1)) {
            fn_7F2994D4(self);
        } else if (self->mPad->mButtons & kPadDirections) {
            self->xa70_ = kPhaseDrag;
        }
        fn_7F2A7FA4(0x20000);
        break;
    case kPhaseDrag: {
        u32 buttons;

        if (self->x87c_ & kGone) {
            self->xa70_ = kPhaseLost;
            break;
        }
        GrabBend(self);
        GRAB_CHECK(self);
        buttons = self->mPad->mButtons;
        if (!(buttons & kPadSquare)) {
            self->xa70_ = kPhaseDrop;
        } else if (!(buttons & kPadDirections) || SnakeSharedHas(1)) {
            self->xa70_ = kPhaseHold;
        }
        if (self->xa70_ != kPhaseDrag) {
            self->mHeld->xc_ &= ~kTouchDragged;
            break;
        }
        self->mHeld->xc_ |= kTouchDragged;
        if (self->x87c_ & kTouchHead) {
            SnakeSetMotion(self, lbl_80580B64->x410_[kMotionHeadDrags], 0, 6);
            lbl_80580B64->mGoalYaw = (lbl_80580B64->mGoalYaw + 0x800) & 0xFFF;
        } else {
            SnakeSetMotion(self, lbl_80580B64->x410_[kMotionFeetDrags], 0, 6);
            lbl_80580B64->mGoalYaw = (lbl_80580B64->mGoalYaw + 0x800) & 0xFFF;
        }
        fn_7F29A03C(self);
        SnakeSharedSet(0x80000000000LL);
        fn_7F2A7FA4(0x20000);
        fn_7F02705C(self->mView);
        fn_7F28FD0C(self->xfac_, 0, 1, 34);
        break;
    }
    case kPhaseDrop:
        if (self->mHeld != NULL) {
            if (self->x87c_ & kTouchHead) {
                SnakeSetMotion(self, lbl_80580B64->x410_[kMotionHeadDrops], 0, 6);
            } else {
                SnakeSetMotion(self, lbl_80580B64->x410_[kMotionFeetDrops], 0, 6);
            }
            SnakeLetGo(self);
        }
        if (self->mBody.mMotion->mLayers[0].mFlags & kLayerDone) {
            SnakeBeginAct(self, SnakeStandAct);
        }
        break;
    case kPhaseLost:
        how = MerylHowSheLies();
        if (how == -1) {
            how = fn_7F07AA00();
        }
        if (how != -1) {
            fn_7F290F68(self);
        }
        SnakeLetGo(self);
        SnakeBeginAct(self, SnakeStandAct);
        break;
    case kPhaseEnds:
        if ((self->mBody.mMotion->mLayers[0].mFlags & kLayerDone) || self->mPad->mPressed != 0) {
            SnakeBeginAct(self, SnakeSquatAct);
        }
        break;
    }
}

void GrabStandingAct(SnakeActor* self, s32 time) {
    s32 frame = self->xa4c_;

    SnakeOwnSet(0x6300);
    SnakeSharedSet(0x6000000);
    lbl_7F4860C4[0] = 0xA0;
    if (time == 0) {
        SnakeSetPose(self, 0);
        self->xf70_ = 0;
        self->mHitFlags &= ~0x40000;
        SnakeSetBlow(self, 0x11000000, 0, 300.0f, 450.0f, 300.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 300.0f, 0x800000000LL, GrabStandingHits);
        return;
    }
    if (frame == 1) {
        if (self->mHitFlags & 0x40000) {
            SnakeBeginAct(self, fn_7F2A9780);
            return;
        }
        if (!(self->mBlow.mHit & 2)) {
            SnakeLetGo(self);
            SnakeBeginAct(self, GrabLyingAct);
            return;
        }
        SnakeEyesOff(self);
        self->mHeld->xc_ |= kTouchHeld;
        SnakeSetMotion(self, lbl_80580B64->x410_[kMotionTries], 0, 6);
    }
    SnakePartPlace(self, 12, &self->mEye);
    switch (self->xa70_) {
    case 0:
        if (self->x87c_ & kAway) {
            SnakeLetGo(self);
            SnakeSetMotion(self, lbl_80580B64->x410_[kMotionMisses], 0, 6);
            self->xa70_ = 1;
        } else if (frame == 8) {
            SnakeBeginAct(self, fn_7F2A8D5C);
        }
        break;
    case 1:
        if (self->mBody.mMotion->mLayers[0].mFlags & kLayerDone) {
            SnakeBeginAct(self, SnakeStandAct);
        }
        break;
    }
}
