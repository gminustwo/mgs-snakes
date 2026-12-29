#include "Engine/GameState.h"
#include "Engine/Math.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/AimTarget.h"
#include "Game/FirstPersonArms.h"
#include "Game/LimbSnow.h"
#include "Game/MerylAlly.h"
#include "Game/Snake.h"
#include "Game/SnakeActor.h"
#include "Game/SnakeClimb.h"
#include "Game/Status.h"

/* Snake strikes: with his fists and a kick, one after the other as long as the button is pressed, and with a kick while he turns
 * (a guess). A part of the same source file as Game/SnakeHold.c. */

enum { kSnakeStrikes = 0x6940B3 };  /* SnakeActor.mActName */
enum { kNoMotion = -1 };

enum { kBlowNone = -1, kBlowFirst = 0, kBlowSecond = 1, kBlowKick = 2, kBlowLast = 3, kBlowEarly = 4 };
#define kStatusShort 0x8000000000000002LL       /* SnakeStatus: he can't do more than two (a guess) */

/* how hard he strikes with what his weapon's flags say */
enum { kBlow2 = 0x10000, kBlow3 = 0x20000, kBlow7 = 0x40000 };


static Vec4 sStrikePush = { 0.0f, 0.0f, -100.0f, 0.0f };
static Vec4 sKickPush = { -100.0f, 0.0f, -100.0f, 0.0f };
static Vec4 sTurnPush = { -100.0f, 0.0f, -100.0f, 0.0f };

void fn_7F2A9C48(SnakeActor* self) {
    AimTarget* target;
    Control* control = &self->mControl;
    Vec4 from;
    Vec4 to;
    Angles angles;

    target = AimTargetNearest(&control->mPosition, self->mControl.mRotation.y, lbl_805808E4, lbl_805808E0, self->mControl.mMap);
    if (target != NULL && fn_7F2A7834(self, target) != NULL) {
        fn_7F290BE4(&self->mBody.mObject->mParts[2].mMatrix, &from);
        if (target->mBody != NULL) {
            fn_7F290BE4(&target->mBody->mObject->mParts[2].mMatrix, &to);
        } else {
            fn_7F290BE4(target->mMatrix, &to);
        }
        AimAngles(&from, control->mRotation.y, &to, &angles);
        control->mTurn.y = control->mRotation.y + angles.y;
    }
}

void fn_7F2A9D1C(Target* attack, Target* target, void* data) {
    if (!(target->mFlags & 0x40) && fn_7F2A78A8(data, target)) {
        if (target->mKind == attack->mKind) {
            target->mHit &= ~1LL;
        }
        target->mKind &= ~attack->mKind;
    } else {
        VibrationControlClearFlags(&((SnakeActor*)data)->mVibration, 0x2000);
    }
}

void fn_7F2A9DE0(SnakeActor* self, s32 time) {
    s32 isLine = 0;
    Target* blow;
    TargetDamage* damage;
    s32 frame;
    s32 last;
    s32 which;
    Vec4 size;
    Vec4 push;
    f32 front;

    SnakeOwnSet(0x1006300);
    fn_7F07AA5C(0, 0x8000000000000400LL);
    if (SnakeSharedHas(1) || fn_7F03C214(&self->mControl, fn_7F283C10())) {
        SnakeOwnSet(0x10);
    }
    if (time == 0) {
        self->mActName = kSnakeStrikes;
        fn_7F2A9C48(self);
        self->mLowMotion = kNoMotion;
        if (self->mWeapon == 18 || self->mWeapon == 15 || self->mWeapon == 5) {
            SnakeSetMotion(self, 0x169, 0, 6);
            SnakeArmsMotion(self, 16);
        } else if (SnakeStatus(0, kStatusShort)) {
            SnakeSetMotion(self, lbl_80580B64->x410_[42], 0, 6);
            SnakeArmsMotion(self, 15);
        } else {
            SnakeSetMotion(self, lbl_80580B64->x410_[42], 0, 6);
            SnakeArmsMotion(self, 12);
        }
        fn_7F293F94(self);
        self->xa80_ = SnakeFindWall(self->mControl.mMap, &self->mControl.mPosition, &lbl_7F493220, &self->mControl.mRotation, 0xF, 0x10,
                                  0x10, 1200.0f);
        if (self->xa80_ != 0) {
            self->mFallFrom = VecDistance(&self->mControl.mPosition, &lbl_80580B64->mFacedAt);
            if (SnakeFindWall(self->mControl.mMap, &self->mControl.mPosition, &lbl_7F493220, &self->mControl.mRotation, 0xF, 0x10, 0x10,
                            -650.0f)) {
                self->xa80_ = 0;
            }
        }
        VibrationControlAddFlags(&self->mVibration, 0x2000);
        self->xa90_ = 0;
    }
    if (self->xa80_ != 0) {
        SnakeReach(self, &front, NULL);
        front += 50.0f;
        if (front > self->mFallFrom) {
            TransformMake(&lbl_7F493220, &self->mControl.mRotation);
            size.x = 0.0f;
            size.y = 0.0f;
            size.z = self->mFallFrom - front;
            TransformDirections(&size, &size, 1);
            fn_7F296FF4(self, &size);
        }
    }
    frame = SnakeFrame(self);
    last = self->xa90_;
    if (SnakeFramePassed(self, 1) && SnakeSharedHas(HAS_WINTER_SUIT)) {
        s16 stage = gState->x15b0_;

        if (IS_SNOWY(stage)) {
            if (self->x30_ > 0) {
                NewLimbSnow(0, 0xF6D542, 0, 0x20, 4, 0x20, 0x50505037, 0x40404030, 10.0f, 10.0f, 30, 40, 60, 2);
                self->x30_--;
            }
            self->x32_ = 0;
        }
    }
    /* the second blow and the third only if the button was pressed again */
    if (last < 16 && frame >= 16) {
        if (!(self->xa70_ & kPadCircle)) {
            SnakeBeginAct(self, SnakeStandAct);
            VibrationControlStop(&self->mVibration);
            return;
        }
        self->xa70_ &= ~kPadCircle;
    }
    if (last < 29 && frame >= 29) {
        if (!(self->xa70_ & kPadCircle) || !SnakeHasRoomAbove(self, 2500.0f) || SnakeStatus(0, 0x8000000000000010LL)) {
            SnakeBeginAct(self, SnakeStandAct);
            VibrationControlStop(&self->mVibration);
            return;
        }
        self->xa70_ &= ~kPadCircle;
    }
    which = kBlowNone;
    if (last < 9 && frame >= 9) {
        which = kBlowFirst;
    } else if (last < 23 && frame >= 23) {
        which = kBlowSecond;
    } else if (last < 46 && frame >= 46) {
        which = kBlowKick;
    } else if (!SnakeSharedHas(HAS_WINTER_SUIT) && last < 59 && frame >= 59) {
        which = kBlowLast;
    } else if (SnakeStatus(0, kStatusShort) && last < 19 && frame >= 19) {
        which = kBlowEarly;
    }
    if (SnakeStatus(0, kStatusShort)) {
        if (which == kBlowSecond) {
            which = kBlowNone;
        } else if (which == kBlowEarly) {
            which = kBlowSecond;
        }
    }
    if (which >= 0) {
        s32 force;
        s32 flags;

        blow = &self->mBlow;
        damage = &self->mBlowDamage;
        size.x = size.y = size.z = 350.0f;
        TargetInit(blow, 0x1000000, 0, 2, &size, &lbl_7F493220);
        TransformSet(&self->mBody.mObject->mMatrix);
        switch (which) {
        case kBlowFirst: {
            s32 to;
            s32 from;
            u64 kind;

            if (SnakeSharedHas(HAS_WINTER_SUIT)) {
                to = 10;
            } else {
                to = 6;
            }
            if (SnakeSharedHas(HAS_WINTER_SUIT)) {
                from = 7;
            } else {
                from = 3;
            }
            if (SnakeSharedHas(HAS_WINTER_SUIT)) {
                kind = 0x20000800000LL;
            } else {
                kind = 0x20000800000LL;
            }
            force = 1;
            if (!SnakeSharedHas(HAS_WINTER_SUIT)) {
                flags = SnakeWeaponFlags(self);
                if (flags & kBlow2) {
                    force = 2;
                } else if (flags & kBlow3) {
                    force = 3;
                } else if (flags & kBlow7) {
                    force = 7;
                }
            }
            TransformDirections(&sStrikePush, &push, 1);
            if (SnakeSharedHas(1)) {
                fn_7F28DC5C(0x20000800000LL, &push, from, to, force, 0, 950.0f);
                isLine = 1;
            } else {
                TargetSetKind(blow, kind);
                TargetSetMatrixPlace(blow, &self->mBody.mObject->mParts[to].mMatrix, gCurrentMap);
            }
            break;
        }
        case kBlowSecond: {
            s32 to;
            s32 from;

            if (SnakeStatus(0, kStatusShort)) {
                to = 6;
                from = 3;
            } else {
                to = SnakeSharedHas(HAS_WINTER_SUIT) ? 6 : 10;
                from = SnakeSharedHas(HAS_WINTER_SUIT) ? 3 : 7;
                SnakeSharedHas(HAS_WINTER_SUIT);
            }
            force = 1;
            if (SnakeSharedHas(HAS_WINTER_SUIT) || self->mWeapon == 5 || self->mWeapon == 18 || self->mWeapon == 15) {
                flags = SnakeWeaponFlags(self);
                if (flags & kBlow2) {
                    force = 2;
                } else if (flags & kBlow3) {
                    force = 3;
                } else if (flags & kBlow7) {
                    force = 7;
                }
            }
            TransformDirections(&sStrikePush, &push, 1);
            if (SnakeSharedHas(1)) {
                fn_7F28DC5C(0x10000800000LL, &push, from, to, force, 0, 950.0f);
                isLine = 1;
            } else {
                TargetSetKind(blow, 0x10000800000LL);
                TargetSetMatrixPlace(blow, &self->mBody.mObject->mParts[to].mMatrix, gCurrentMap);
            }
            break;
        }
        case kBlowKick: {
            u64 kind;

            if (SnakeSharedHas(HAS_WINTER_SUIT)) {
                force = 2;
                kind = 0x200800000LL;
            } else {
                force = 1;
                kind = 0x210800000LL;
            }
            TargetSetKind(blow, kind);
            size.y = size.x = size.z = 750.0f;
            TargetSetSize(blow, &size);
            TargetSetMatrixPlace(blow, &self->mBody.mObject->mParts[18].mMatrix, gCurrentMap);
            TransformDirections(&sKickPush, &push, 1);
            break;
        }
        case kBlowLast:
        default:
            force = 2;
            TargetSetKind(blow, 0x200800000LL);
            size.y = size.x = size.z = 750.0f;
            TargetSetSize(blow, &size);
            TargetSetMatrixPlace(blow, &self->mBody.mObject->mParts[14].mMatrix, gCurrentMap);
            TransformDirections(&sKickPush, &push, 1);
            break;
        }
        if (!isLine) {
            TargetSetDamage(blow, damage, 3, 0xFF, force, 0, &size);
            TargetSetFunc(blow, fn_7F2A9D1C, self);
            TargetAdd(blow);
        }
        VibrationControlAddFlags(&self->mVibration, 0x2000);
    }
    self->xa70_ |= self->mPad->mPressed;
    if (SnakeSharedHas(1)) {
        Vec4 ahead = { 0.0f, 0.0f, 10.0f, 0.0f };
        Vec4 at;

        SnakeOwnSet(8);
        self->xac4_ |= 0x10;
        SnakePartPlace(self, 12, &at);
        TransformSet(SnakePartMatrix(self, 12));
        TransformPoints(&ahead, &ahead, 1);
        self->mLook.y = YawTo(&at, &ahead);
    }
    if (self->mBody.mMotion->mLayers[0].mFlags & 4) {
        SnakeBeginAct(self, SnakeStandAct);
        return;
    }
    if (SnakeSharedHas(HAS_WINTER_SUIT)) {
        if ((frame > 5 && frame < 10) || (frame > 15 && frame < 22) || (frame > 41 && frame < 59)) {
            self->xfe8_ = 1;
        }
    } else {
        if ((frame > 5 && frame < 10) || (frame > 15 && frame < 20) || (frame > 41 && frame < 48) || (frame > 55 && frame < 62)) {
            self->xfe8_ = 1;
        }
        if (frame > 40) {
            fn_7F07AA5C(0, 0x8000000000000100LL);
            fn_7F293FD0(self);
        }
    }
    self->xa90_ = frame;
}

void fn_7F2AAA1C(SnakeActor* self, s32 time) {
    s32 frame;

    SnakeOwnSet(0x1006300);
    fn_7F07AA5C(0, 0x8000000000000400LL);
    if (SnakeSharedHas(1)) {
        SnakeOwnSet(0x10);
    }
    if (time == 0) {
        self->mActName = kSnakeStrikes;
        fn_7F2A9C48(self);
        self->mLowMotion = kNoMotion;
        SnakeSetMotion(self, 0x16A, 0, 6);
        SnakeArmsMotion(self, 14);
        VibrationControlAddFlags(&self->mVibration, 0x2000);
        self->mLook.x = 0;
    }
    frame = SnakeFrame(self);
    if (frame >= 40 && frame < 50) {
        Target* blow = &self->mBlow;
        Vec4 size;
        Vec4 push;

        size.z = 750.0f;
        size.y = 250.0f;
        size.x = 750.0f;
        TargetInit(blow, 0x1000000, 0, 2, &size, &lbl_7F493220);
        TransformSet(&self->mBody.mObject->mMatrix);
        TargetSetKind(blow, 0x200800000LL);
        TargetSetMatrixPlace(blow, &self->mBody.mObject->mParts[6].mMatrix, gCurrentMap);
        TransformDirections(&sTurnPush, &push, 1);
        TargetSetDamage(blow, &self->mBlowDamage, 3, 0xFF, 10, 0, &size);
        TargetSetFunc(blow, fn_7F2A9D1C, self);
        TargetAdd(blow);
    }
    if (frame > 88) {
        fn_7F293FD0(self);
    } else if (frame >= 44) {
        fn_7F293F94(self);
    }
    if (SnakeSharedHas(1)) {
        Vec4 ahead = { 0.0f, 0.0f, 10.0f, 0.0f };
        Vec4 at;

        SnakeOwnSet(8);
        SnakePartPlace(self, 12, &at);
        if (frame < 44) {
            TransformSet(SnakePartMatrix(self, 12));
            TransformPoints(&ahead, &ahead, 1);
        } else {
            SnakePartPlace(self, 6, &ahead);
        }
        self->mLook.y = YawTo(&at, &ahead);
        if (frame > 52) {
            self->mLook.y = self->mControl.mRotation.y;
        } else if (frame > 46) {
            self->mLook.y += 0x100;
        }
    }
    if (self->mBody.mMotion->mLayers[0].mFlags & 4) {
        SnakeBeginAct(self, SnakeStandAct);
    }
}
