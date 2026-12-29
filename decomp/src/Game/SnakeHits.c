#include "Engine/GameState.h"
#include "Engine/NameHash.h"
#include "Engine/System.h"
#include "Engine/Vector.h"
#include "Game/BoxLost.h"
#include "Game/HudFlags.h"
#include "Game/Items.h"
#include "Game/JeepSnake.h"
#include "Game/MerylAlly.h"
#include "Game/Nikita.h"
#include "Game/PadVibration.h"
#include "Game/SnakeOrder.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"
#include "Game/WeaponUse.h"
#include "Sdk/MTX.h"

/* What happens when something touches or hits Snake. */

enum {                                              /* SnakeActor.mHitFlags. Front and back: where it came from */
    kHitPushed = 0x10,                              /* while a bit of his status is set (a guess: he leans on a wall) */
    kHitTouched = 0x20,
    kHitRight = 0x40,                               /* right and left are guesses */
    kHitLeft = 0x80,
    kHitFront = 0x100,
    kHitBack = 0x200,
    kHitGrip = 0x1000
};

#define kHitThrows 0x20440023000203E0LL             /* Target.mKind: what throws him down */

/* Vibration tables (Game/PadVibration.h) for motor 1 and 2: a hit, one with the item 7 (armor, a guess), a heavy one. */
extern u8 lbl_7F485D7C[], lbl_7F485D80[];

extern Target lbl_805807A0;                         /* a copy of what hit him last */

#define VIBRATE(first, second) \
    NewPadVibration(first, 0x201); \
    NewPadVibration(second, 0x202)

#define VIBRATE_HIT(self) \
    if ((self)->mItem == 7) { \
        VIBRATE(lbl_7F485D7C, lbl_7F485D80); \
    } else { \
        VIBRATE(lbl_7F485D74, lbl_7F485D78); \
    }

#define PUT_ITEM_AWAY(self) \
    if ((self)->mItem == 6 && (gState->x138_ & 0x40)) { \
        SnakePutItemAway(self); \
    } else if ((self)->mItem == 8) { \
        SnakePutItemAway(self); \
    }

#define FILL_MAGAZINE(self) \
    HudFlagsSet(0x1000000); \
    if (SnakeOwnHas(0x80000000000LL) && (SnakeWeaponFlags(self) & 8) && lbl_80580938 == 0) { \
        MagazineFill((self)->mWeapon, 0); \
    }

void fn_7F29B7FC(Target* attack, Target* target, void* data) {
    SnakeActor* self = data;
    s32 isBlocked = 0;
    s16 yaw;

    if (SnakeSharedHas(0x301000001B680LL)) {
        isBlocked = 1;
    } else if (self->xfb4_ != self->xf80_) {
        isBlocked = 1;
    } else if (SnakeOwnHas(0x1000000)) {
        isBlocked = 1;
    } else if (self->mHeld != NULL && target->mTouch != NULL && self->mHeld == target->mTouch) {
        isBlocked = 1;
    }
    if (target->mName == 0x45791) {
        attack->mHit = 0;
        fn_7F07AA5C(0, 0x8000000004000000LL);
        return;
    }
    if (target->mName == 0xB04ED9) {
        fn_7F07AA5C(0, 0x8000000004000000LL);
    }
    if (isBlocked) {
        attack->mHit = 0;
        target->mHit &= ~0x80LL;
        return;
    }
    if (self->xfb4_ == 0xC55670) {
        fn_7F290F68(self);
    }
    SnakeOwnSet(0x1000000);
    if ((target->mFlags & kTargetNamed) && target->mName == 0x96EA3E) {
        self->xf4e_ = 0;
        self->mTouched.mHit &= ~0x80LL;
    } else {
        Vec4 way;

        self->xf4e_ = 0x20;
        PSVEC4Add(&target->mPosition, &target->mOffset, &way);
        PSVEC4Subtract(&way, &self->mControl.mPosition, &way);
        yaw = (s16)VecYaw(&way);
        if (SnakeSharedHas(0x80000000000LL) && !SnakeSharedHas(0x800000000LL)) {
            self->mHitFlags |= kHitPushed;
            if (AngleWay(self->mControl.mRotation.y, yaw) >= 0) {
                self->mHitFlags |= kHitRight;
            } else {
                self->mHitFlags |= kHitLeft;
            }
            NewPadVibrationTimed(NameHash("push"), 0);
        } else {
            self->mHitFlags |= kHitTouched;
            if (AngleBetween(yaw, self->mControl.mRotation.y) < 0x400) {
                self->mHitFlags |= kHitFront;
            } else {
                self->mHitFlags |= kHitBack;
            }
            if (AngleWay(self->mControl.mRotation.y, yaw) >= 0) {
                self->mHitFlags |= kHitRight;
            } else {
                self->mHitFlags |= kHitLeft;
            }
        }
    }
    if (self->mHitFunc != NULL) {
        self->mHitFunc(self, attack, target);
    }
}

void fn_7F29BB10(Target* attack, Target* target, void* data) {
    u64 small;
    SnakeActor* self = data;
    s32 force;
    u64 kinds;

    if (self->xfb4_ == 0xC55670) {
        fn_7F290F68(self);
    }
    if (JeepSnakeIsThere() && !JeepSnakeCanBeHit()) {
        TargetForget(target);
        return;
    }
    if (self->xfb4_ == 0xF459BF) {
        TargetForget(target);
        return;
    }
    if ((target->mKind & 0x20000000000000LL) && SnakeSharedHas(0x4000) && (gItemFlags[self->mItem] & 8)) {
        self->mControl.mTurn.y = YawTo(&target->mPosition, &attack->mPosition);
        VIBRATE(lbl_7F485D74, lbl_7F485D78);
        SnakeBeginAct(self, BoxPullOverAct);
    }
    if (SnakeSharedHas(0x8000) || (SnakeSharedHas(0x3010000000000LL) && !(target->mKind & 0x100000000000000LL))) {
        TargetForget(target);
        return;
    }
    if (self->xff0_ != gFrames) {
        lbl_80580AF0 = 0;
        self->xff0_ = gFrames;
    } else if (attack->mKind & 0x4000000000000000LL) {
        TargetForget(target);
        return;
    }
    lbl_80580AF0 |= attack->mKind;
    kinds = attack->mKind & ~0x1020080000000000LL;
    if (attack->mDamage == NULL || !(kinds & ~0x400000000800LL)) {
        if (target->mKind == attack->mKind) {
            TargetForget(target);
        }
        target->mKind &= ~attack->mKind;
        return;
    }
    if (kinds & 0x800000000000000LL) {
        SnakeOwnSet(0x100000000000000LL);
    } else {
        SnakeOwnClear(0x100000000000000LL);
    }
    if (lbl_80580AC4 != NULL && lbl_80580AC4(self, attack, target)) {
        return;
    }
    if ((target->mHit & 1) && target->mKind != 0) {
        Vec4 at;
        Vec4 way;

        force = attack->mDamage->mForce;
        small = kinds & 0x800000004801CLL;
        if (small && self->mItem == 7) {
            attack->mDamage->mForce = force / 2;
        }
        if (SnakeStatus(0, 0x8000000000000002LL)) {
            attack->mDamage->mForce *= 3;
            attack->mDamage->mForce /= 2;
        }
        target->mDamage->x00_ = lbl_7F493220;
        TargetHurt(attack, target);
        gState->x16e_ += attack->mDamage->mForce;
        if (gState->x16e_ > 30000) {
            gState->x16e_ = 30000;
        }
        attack->mDamage->mForce = force;
        SnakeSharedSet(0x200);
        at.x = self->mBody.mObject->mParts[11].mMatrix.mRow[3].x;
        at.y = self->mBody.mObject->mParts[11].mMatrix.mRow[3].y;
        at.z = self->mBody.mObject->mParts[11].mMatrix.mRow[3].z;
        way.x = at.x - attack->mPosition.x;
        way.y = at.y - attack->mPosition.y;
        way.z = at.z - attack->mPosition.z;
        if (small) {
            SoundPlayAt((u16)(self->mItem == 7 ? 0x881 : 0x881), &at, 1);
        }
        if (attack->mKind & 0x200000000000000LL) {
            SnakeSharedSet(0x80000000000000LL);
        }
        if (!(attack->mKind & 0x500000000000LL) && attack->mDamage->mForce > 0) {
            SnakeOwnSet(0x4000000000LL);
            lbl_80580B64->mHitWay = way;
        }
        if (force > 0 && !SnakeSharedHas(0x1000000) && target->mDamage->mLife < gState->mMaxLife / 3) {
            self->xf76_ = 20;
            SnakeSharedSet(0x1000000);
        }
        if (target->mKind & kHitThrows) {
            self->mPush = target->mDamage->x00_;
        } else {
            Vec4 to;
            Vec4 from;

            TargetMiddle(&to, target);
            TargetMiddle(&from, attack);
            PSVEC4Subtract(&from, &to, &self->mPush);
        }
        if (target->mKind & kHitThrows) {
            self->mHitFlags &= ~0x336000;
            if (!SnakeSharedHas(0x20200000011420LL)) {
                self->mControl.mTurn.y = VecYaw(&target->mDamage->x00_);
                if (kinds & 0x4000000000000LL) {
                    VecSetLength(&self->mPush, &self->mPush, 0.0f, 128.0f);
                    if (AngleBetween(self->mControl.mRotation.y, self->mControl.mTurn.y) < 0x400) {
                        self->mHitFlags |= 0x4000;
                        self->mControl.mRotation.y = self->mControl.mTurn.y;
                    } else {
                        self->mControl.mTurn.y += 0x800;
                        self->mHitFlags |= 0x2000;
                        self->mControl.mRotation.y = self->mControl.mTurn.y;
                    }
                } else if (kinds & 0x2000000000LL) {
                    VecSetLength(&self->mPush, &self->mPush, 0.0f, 128.0f);
                    if (AngleBetween(self->mControl.mRotation.y, self->mControl.mTurn.y) < 0x400) {
                        self->mHitFlags |= 0x20000;
                        self->mControl.mRotation.y = self->mControl.mTurn.y;
                    } else {
                        self->mControl.mTurn.y += 0x800;
                        self->mHitFlags |= 0x10000;
                        self->mControl.mRotation.y = self->mControl.mTurn.y;
                    }
                } else if (kinds & 0x2000000000000000LL) {
                    VecSetLength(&self->mPush, &self->mPush, 0.0f, 128.0f);
                    if (AngleBetween(self->mControl.mRotation.y, self->mControl.mTurn.y) < 0x400) {
                        self->mHitFlags |= 0x200000;
                        self->mControl.mRotation.y = self->mControl.mTurn.y;
                    } else {
                        self->mControl.mTurn.y += 0x800;
                        self->mHitFlags |= 0x100000;
                        self->mControl.mRotation.y = self->mControl.mTurn.y;
                    }
                } else {
                    self->mControl.mTurn.y += 0x800;
                    self->mControl.mRotation.y = self->mControl.mTurn.y;
                }
            } else if (kinds & 0x4002000000000LL) {
                VecSetLength(&self->mPush, &self->mPush, 0.0f, 384.0f);
            }
        }
        lbl_805807A0 = *attack;
        *(Target**)&target->mDamage->x18_[4] = &lbl_805807A0;
        if (self->mHitFunc != NULL) {
            self->mHitFunc(self, attack, target);
        }
        SnakeOwnSet(0x10);
        SnakeStopTurning(self);
        if (attack->mFlags & 0x800000) {
            self->mHitSound = attack->xbc_;
        }
    } else {
        TargetForget(target);
    }
}

void fn_7F29C47C(SnakeActor* self) {
    s32 isBusy;
    s32 isDead;
    u64 kinds;
    s32 sound;

    if (!SnakeSharedHas(0x8000)) {
        fn_7F294488(self);
    }
    if (self->mTarget.mHit & 1) {
        isDead = self->mDamage.mLife <= 0;
        isBusy = (SnakeWeaponFlags(self) & 0x40) || (SnakeItemFlags(self) & 0xC) ? 1 : 0;
        PUT_ITEM_AWAY(self);
        kinds = self->mTarget.mKind;
        SnakeSharedSet(0x200);
        if (self->mHitSound != 0) {
            SnakeSound(self->mHitSound, &gSnakePosition, 1);
            self->mHitSound = 0;
        } else if (kinds & 0x100000000LL) {
            SnakeSound(0x25, &gSnakePosition, 1);
        } else if (kinds & 0x2000000) {
            SnakeSound(0x8B, &gSnakePosition, 1);
        } else if (kinds & 0x2000) {
            SnakeSound(0xE2, &gSnakePosition, 1);
        } else if (kinds & 0x200000000LL) {
            SnakeSound(0x35, &gSnakePosition, 1);
        }
        if (isDead && fn_7F03C214(&self->mControl, 0xD1F5E4) && self->mActName != 0x7B73C4 && self->mActName != 0x2C5D78
            && self->mActName != 0x841DBA && self->mActName != 0x2C765) {
            SnakeBeginAct(self, SnakeDieAct);
        } else {
            if (lbl_80580AC0 != NULL) {
                lbl_80580AC0(self, kinds, isDead);
                return;
            }
            if (SnakeSharedHas(0x1000)) {
                if (kinds & 0x1000000000000LL) {
                    self->mGrip = self->mGrip - lbl_80580B64->x4ac_ / 5.0f;
                    SnakeSound(0x19, &gSnakePosition, 1);
                    self->mHitFlags |= kHitGrip;
                } else if (isDead) {
                    SnakeSharedSet(0x8000);
                    SnakeSound(0x1A, &gSnakePosition, 1);
                } else {
                    self->mGrip = self->mGrip - lbl_80580B64->x4ac_ / 5.0f;
                    SnakeSound(0x19, &gSnakePosition, 1);
                }
                VIBRATE_HIT(self);
                VibrationControlStop(&self->mVibration);
                TargetForget(&self->mTarget);
                return;
            }
            if (kinds & kHitThrows) {
                if (SnakeSharedHas(0x4000)) {
                    ItemUse(self->mItem, 5);
                    if (ItemCount(self->mItem) <= 0) {
                        NewBoxLost(&self->mBody.mObject->mMatrix, self->mControl.mMapBit);
                    }
                }
                if (SnakeWeaponFlags(self) & 0x40) {
                    SnakePutWeaponAway(self);
                }
                if (SnakeItemFlags(self) & 0xC) {
                    SnakePutItemAway(self);
                }
                VIBRATE(lbl_7F485D84, lbl_7F485D90);
                sound = 0x18;
                if (SnakeSharedHas(2)) {
                    if (isDead) {
                        SnakeBeginAct(self, SnakeDieAct);
                        sound = 0x1A;
                    } else {
                        SnakeBeginAct(self, fn_7F2A436C);
                        SnakeSetUnhurt(self, 120);
                        SnakeSharedClear(0x200);
                    }
                } else if (SnakeInMapBox(self, 0x47BFE3) && SnakeSharedHas(0x40)) {
                    if (isDead) {
                        SnakeBeginAct(self, SnakeDieAct);
                        sound = 0x1A;
                    } else {
                        SnakeBeginAct(self, SnakeHitLeaningAct);
                    }
                } else if (SnakeSharedHas(0x400)) {
                    if (isDead) {
                        SnakeBeginAct(self, SnakeDieAct);
                        sound = 0x1A;
                    } else {
                        SnakeBeginAct(self, SnakeHitLyingAct);
                    }
                } else if (SnakeSharedHas(0x20)) {
                    if (isDead) {
                        if (!SnakeHasRoomAbove(self, 2000.0f)) {
                            SnakeBeginAct(self, SnakeDieAct);
                        } else if (!SnakeInMapBox(self, 0x8C109B)) {
                            SnakeBeginAct(self, SnakeThrownAct);
                        } else {
                            SnakeBeginAct(self, SnakeDieAct);
                        }
                        sound = 0x1A;
                    } else if (!SnakeHasRoomAbove(self, 2000.0f)) {
                        SnakeBeginAct(self, SnakeHitHardAct);
                    } else if (!SnakeInMapBox(self, 0x8C109B)) {
                        SnakeBeginAct(self, SnakeThrownAct);
                    } else {
                        SnakeBeginAct(self, SnakeHitHardAct);
                    }
                } else {
                    if (isDead) {
                        sound = 0x1A;
                    }
                    if (!SnakeInMapBox(self, 0xCAF155) && !SnakeInMapBox(self, 0x8C109B)) {
                        SnakeBeginAct(self, SnakeThrownAct);
                        if (!(kinds & 0x20040023000203E0LL)) {
                            self->xa70_ = 1;
                        }
                    } else if (isDead) {
                        SnakeBeginAct(self, SnakeDieAct);
                    } else {
                        SnakeBeginAct(self, SnakeHitHardAct);
                    }
                }
                SnakeSound(sound, &gSnakePosition, 1);
            } else if (SnakeSharedHas(0x400)) {
                if (isDead) {
                    VIBRATE(lbl_7F485D84, lbl_7F485D90);
                    SnakeBeginAct(self, SnakeDieAct);
                    sound = 0x1A;
                } else if (isBusy != 0 || SnakeSharedHas(2)) {
                    VIBRATE_HIT(self);
                    SnakeSetUnhurt(self, 120);
                    SnakeSharedClear(0x200);
                    if (SnakeSharedHas(1)) {
                        self->mControl.mTurn.y += (gFrames % 16 - 7) * 8;
                    }
                    sound = 0x19;
                    NewTremble(0x30, 3);
                } else {
                    VIBRATE_HIT(self);
                    SnakeBeginAct(self, SnakeHitLyingAct);
                    sound = 0x19;
                }
                SnakeSound(sound, &gSnakePosition, 1);
            } else {
                if ((kinds & 0x8000000) && (SnakeItemFlags(self) & 8)) {
                    SnakePutItemAway(self);
                    isBusy = 0;
                }
                if (isDead) {
                    VIBRATE(lbl_7F485D84, lbl_7F485D90);
                    SnakeBeginAct(self, SnakeDieAct);
                    sound = 0x1A;
                } else if (isBusy | SnakeSharedHas(2)) {
                    VIBRATE_HIT(self);
                    SnakeSetUnhurt(self, 120);
                    SnakeSharedClear(0x200);
                    if (SnakeSharedHas(0x4000)) {
                        ItemUse(self->mItem, 1);
                    }
                    if (SnakeSharedHas(1)) {
                        self->mControl.mTurn.y += (gFrames % 16 - 7) * 8;
                    }
                    sound = 0x19;
                    NewTremble(0x30, 3);
                    if (self->mWeapon == kPsg1 || self->mWeapon == kPsg1Tranquilizer) {
                        self->xff8_ = 10;
                    }
                    if (isBusy == 0 && SnakeSharedHas(2)) {
                        SnakeBeginAct(self, fn_7F2A436C);
                    }
                } else {
                    VIBRATE_HIT(self);
                    if (!SnakeSharedHas(0x4000000000000LL)) {
                        if (SnakeInMapBox(self, 0x47BFE3) && SnakeSharedHas(0x40)) {
                            SnakeBeginAct(self, SnakeHitLeaningAct);
                        } else {
                            SnakeBeginAct(self, SnakeHitHardAct);
                        }
                    }
                    sound = 0x19;
                }
                SnakeSound(sound, &gSnakePosition, 1);
            }
        }
        self->mHitTime = gFrames;
        self->mControl.mFlags &= ~0x110;
        SnakeLeanReset(self);
        fn_7F293FD0(self);
        SnakeLetGo(self);
        SnakeBeginUpperAct(self, NULL);
        SnakeArmsMotion(self, 0);
        VibrationControlStop(&self->mVibration);
        TargetForget(&self->mTarget);
        self->mWeaponState = 3;
        if (gNikitaState[self->mView] == 1) {
            gNikitaState[self->mView] = 3;
        }
        FILL_MAGAZINE(self);
    } else if (self->mTouched.mHit & 0x80) {
        self->mTouched.mHit = 0;
        if (SnakeWeaponFlags(self) & 0x40) {
            SnakePutWeaponAway(self);
        }
        if (SnakeItemFlags(self) & 0xC) {
            SnakePutItemAway(self);
        }
        SnakeLeanReset(self);
        SnakeEyesOff(self);
        self->mControl.mFlags &= ~0x110;
        SnakeLetGo(self);
        SnakeBeginUpperAct(self, NULL);
        SnakeArmsMotion(self, 0);
        VibrationControlStop(&self->mVibration);
        TargetForget(&self->mTarget);
        self->mWeaponState = 3;
        if (gNikitaState[self->mView] == 1) {
            gNikitaState[self->mView] = 3;
        }
        if (!SnakeStatus(0, 0x8000000004000000LL)) {
            SnakeSound(0x19, &gSnakePosition, 1);
        } else {
            SnakeStatusClear(0, 0x8000000004000000LL);
        }
        PUT_ITEM_AWAY(self);
        SnakeBeginAct(self, SnakeHitAct);
        FILL_MAGAZINE(self);
    }
    self->mHitSound = 0;
}
