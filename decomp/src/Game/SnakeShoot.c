#include "Engine/Ease.h"
#include "Engine/GameState.h"
#include "Engine/Math.h"
#include "Engine/System.h"
#include "Engine/Vector.h"
#include "Game/AimTarget.h"
#include "Game/CameraWork.h"
#include "Game/Ground.h"
#include "Game/Items.h"
#include "Game/MapBoxes.h"
#include "Game/MerylAlly.h"
#include "Game/Nikita.h"
#include "Game/Situation.h"
#include "Game/SnakeActor.h"
#include "Game/SnakeLook.h"
#include "Game/Status.h"
#include "Game/WeaponUse.h"
#include "Sdk/MTX.h"

/* Snake aims by himself at whoever is near, shoots, reloads and lowers the weapon (what his arms do, mUpperAct), and steers a Nikita. A part
 * of the same source file as Game/SnakeHold.c. */

enum {                              /* SnakeWeapon.mFlags, by what is done with them here */
    kAimsByItself = 0x4,
    kReloads = 0x8,
    kShootsOnPress = 0x10,          /* the button's pressure counts: 60 and more shoots */
    kShootsOnRelease = 0x80,
    kHasEmptyMotion = 0x800
};

enum {                              /* what mUpperAct does, xa78_, and mAct with a Nikita, xa70_ */
    kShootAims = 0,
    kShootFires = 1,
    kShootWaits = 2,
    kShootReloads = 3,
    kShootBlocked = 4,              /* a wall is too near */
    kShootLowers = 5,
    kShootEnds = 6
};

enum { kHoldFrames = 8 };           /* the weapon is up after so many */
enum { kArmBones = 0x1FFE, kAllBones = 0xFFFFF };
enum { kLight = 0x18, kFull = 60, kHard = 180 };    /* pressures of the button */
enum { kEnded = 4 };                /* MotionLayer.mFlags */

#define kStatusFree 0x20000000000LL         /* SnakeOwnSet: he may turn to who he aims at (a guess) */
#define kStatusTarget 0x200000000000LL      /* he aims at somebody */

extern f32 lbl_8058078C;            /* frames since the tranquilizer rifle was shot */
static s32 sRifleFrame = -1;        /* gFrames then */
static f32 sRifleWait = 2.0f;       /* how many it takes */

void fn_7F2AACF8(SnakeActor* self, u8 isNew) {
    Vec4 to;
    Vec4 from;
    Angles aim;
    Angles turn;
    Angles limits;
    Angles look;
    s32 slope;
    AimTarget* target;
    AimTarget* before;

    if (!(self->mPad->mButtons & kPadCircle) && !isNew) {
        if (lbl_80580B64->mGoalYaw >= 0
            && (!SnakeOwnHas(0x20000) || (SnakeSharedHas(1) && (self->mPad->mPressed & kPadDirections)))) {
            self->xf60_ = NULL;
        }
        if (self->xf60_ == NULL) {
            SnakeOwnClear(kStatusTarget);
            return;
        }
    } else if (!SnakeOwnHas(0x20000) && isNew && lbl_80580B64->mGoalYaw >= 0) {
        self->xf60_ = NULL;
        SnakeOwnClear(kStatusTarget);
        return;
    }
    if (SnakeOwnHas(4)) {
        self->xf60_ = NULL;
        SnakeOwnClear(kStatusTarget);
        return;
    }
    slope = fn_7F2971E0(self, self->mControl.mRotation.y, 500.0f);
    if (SnakeSharedHas(1)) {
        look.x = self->mLook.x;
        look.y = self->mLook.y;
        look.z = 0;
    } else {
        look.x = slope;
        look.y = self->mControl.mRotation.y;
        look.z = 0;
    }
    if (SnakeSharedHas(1)) {
        limits.x = isNew ? 0x200 : 0x300;
        limits.y = isNew ? 0x200 : 0x400;
    } else {
        limits.x = 0x300;
        limits.y = self->mAct == SnakeMoveAct ? 0x300 : -1;
        if (limits.y == -1) {
            limits.y = SnakeOwnHas(0x20000) ? 0x300 : -1;
        }
    }
    target = self->xf60_;
    if (SnakeSharedHas(1)) {
        MatrixGetPlace(&lbl_80580B5C->mObject->mParts[6].mMatrix, &from);
    } else {
        from = self->mControl.mPosition;
        from.y = SnakePartHeight(self, 6);
    }
    if (target == NULL || isNew || (self->mPad->mPressed & kPadCircle)) {
        target = AimTargetNext(&from, &look, &limits, target, self->mAimSide, self->mControl.mMap);
        before = self->xf60_;
        if (before != NULL && (target == NULL || before == target)) {
            self->mAimSide = 1 - self->mAimSide;
            target = AimTargetNext(&from, &look, &limits, before, self->mAimSide, self->mControl.mMap);
        }
    } else if (target != NULL) {
        if (!AimTargetIsInView(target, &from, &look, &limits, self->mControl.mMap)) {
            target = AimTargetNext(&from, &look, &limits, NULL, self->mAimSide, self->mControl.mMap);
            if (target == NULL) {
                self->mAimSide = 1 - self->mAimSide;
                target = AimTargetNext(&from, &look, &limits, NULL, self->mAimSide, self->mControl.mMap);
            }
        }
    }
    if (target == NULL) {
        self->xf60_ = NULL;
        return;
    }
    if (SnakeSharedHas(1)) {
        s32 ground;

        fn_7F290BE4(&lbl_80580B5C->mObject->mParts[6].mMatrix, &from);
        fn_7F290BE4(target->mMatrix, &to);
        AimAngles(&from, look.y, &to, &aim);
        if (SnakeSharedHas(HAS_WINTER_SUIT) && !(self->mWeaponKind->mFlags & kShootsOnPress)) {
            aim.x -= 0x20;
        } else {
            aim.x += 6;
        }
        self->mLook.x = aim.x;
        ground = self->mSlope == 0 ? slope : self->mSlope;
        if (self->mLook.x < lbl_7F4860AC[1] + ground) {
            self->mLook.x = lbl_7F4860AC[1] + ground;
        } else if (self->mLook.x > lbl_7F4860AC[0] + ground) {
            self->mLook.x = lbl_7F4860AC[0] + ground;
        }
        FirstPersonPitch[0].x = self->mLook.x;
        if (SnakeOwnHas(8)) {
            FirstPersonPitch[0].y = self->mLook.y = look.y + aim.y;
        } else {
            self->mControl.mTurn.y = look.y + aim.y;
            self->mControl.mRotation.y = self->mControl.mTurn.y;
        }
    } else {
        fn_7F290BE4(target->mMatrix, &to);
        AimAngles(&from, look.y, &to, &aim);
        if (self->mAct == SnakeMoveAct) {
            if (SnakeSharedHas(HAS_WINTER_SUIT) && !(self->mWeaponKind->mFlags & kShootsOnPress)) {
                aim.x -= 0x30;
            }
            turn = aim;
            turn.y = 0;
            fn_7F297100(self, &turn, 12);
            fn_7F297100(self, &turn, 4);
            fn_7F297100(self, &turn, 8);
            turn = aim;
            turn.x = 0;
            fn_7F297100(self, &turn, 1);
        } else {
            if (SnakeSharedHas(HAS_WINTER_SUIT) && !(self->mWeaponKind->mFlags & kShootsOnPress)) {
                aim.x -= 0x30;
            } else if (!(SnakeWeaponFlags(self) & kShootsOnRelease)) {
                aim.x += 12;
            }
            turn = aim;
            turn.y = 0;
            fn_7F297100(self, &turn, 12);
            fn_7F297100(self, &turn, 4);
            fn_7F297100(self, &turn, 8);
            self->mControl.mTurn.y = look.y + aim.y;
            self->mControl.mRotation.y = EaseAngleBy8(self->mControl.mRotation.y, self->mControl.mTurn.y);
        }
    }
    SnakeOwnSet(kStatusTarget);
    self->xf60_ = target;
    if (target != NULL) {
        target->mFlags |= 4;
    }
}

#define SNAKE_MORE(n) (lbl_80580B64->mMoreMotions[pose + (n)])

void fn_7F2AB418(SnakeActor* self, s32 time) {
    s32 state, pressure, pose, onPress, frame, arms, bones, onRelease, ends, isBusy;
    Vec4 step;
    s32 frames = self->xa60_;
    s32 flags, isDone;
    f32 count;
    s32 old;

    SnakeSharedSet(0x800);
    SnakeOwnSet(0xC000000);
    pose = self->xf40_ == 2 ? 4 : 0;
    arms = self->xf40_ == 2 ? 6 : 0;
    flags = self->mWeaponKind->mFlags;
    pressure = self->mPad->mPressures[7];
    old = self->mBody.mMotion->mLayers[1].mBones;
    isBusy = SnakeSharedHas(0x80000000010LL) || SnakeOwnHas(0x20000);
    bones = kAllBones;
    if (isBusy) {
        bones = kArmBones;
    }
    if (lbl_805577E8) {
        pressure = 0;
    }
    if (time == 0) {
        SnakeSound(9, &gSnakePosition, 1);
        SnakeSetHighMotion(self, SNAKE_MORE(0), 6, bones);
        SnakeArmsMotion(self, 1);
        self->xf60_ = NULL;
        self->xf58_ = gNoAngles;
        self->mAimSide = 0;
        self->xa98_ = pressure;
        self->xa9a_ = SnakeOwnHas(0x8000000000000LL) || !SnakeSharedHas(1) ? 1 : 0;
        SnakeOwnClear(0x8000000000000LL);
        self->xa9c_ = 1;
        self->xa84_ = 0;
        self->xfdc_ = gFrames;
        self->xa9e_ = 1;
        self->mHitFlags &= ~0x400;
        self->mHangWay.w = 0.0f;
        if (self->mWeapon == 18) {
            sRifleWait = 6.0f;
            lbl_8058078C = 0.0f;
            sRifleFrame = -1;
        }
    }
    if (self->mHighMotion >= 0 && old != bones) {
        self->mBody.mMotion->mLayers[1].mBones = bones;
        fn_7F110B00(self->mBody.mMotion, 30, bones);
    }
    if (bones & 1) {
        SnakeOwnSet(0x20000000000000LL);
    }
    if (SnakeSharedHas(0x40) && !SnakeOwnHas(0x20000)) {
        SnakeArmsMotion(self, 0);
        SnakeBeginUpperAct(self, NULL);
        self->xf60_ = NULL;
        return;
    }
    fn_7F293F94(self);
    if (frames == 2 && fn_7F2958C0(self, 0, 0.0f, 750.0f)) {
        self->xa78_ = kShootBlocked;
        self->xa7c_ = 0;
        SnakeArmsMotion(self, 5);
        SnakeSetHighMotion(self, -1, 6, bones);
        fn_7F296440(self, 2);
    }
    if (frames < kHoldFrames) {
        return;
    }
    if (frames == kHoldFrames && self->xa78_ != kShootBlocked) {
        NoiseMake(3, &self->mControl.mPosition, self->mControl.mMapBit);
    }
    state = 0;
    switch (self->xa78_) {
    case kShootAims:
        if (!SnakeSharedHas(0x20) && (flags & kAimsByItself)) {
            fn_7F2AACF8(self, self->xa9a_);
        }
        self->xa9a_ = 0;
        if ((flags & kReloads) && lbl_80580938 == 0 && AmmoCount(self->mWeapon) > 0) {
            if (self->xf40_ == 2) {
                SnakeSetMotion(self, SNAKE_MORE(2), 0, 6);
                SnakeSetHighMotion(self, -1, 6, bones);
            } else {
                SnakeSetHighMotion(self, SNAKE_MORE(2), 6, bones);
            }
            SnakeArmsMotion(self, 3);
            self->xa78_ = kShootReloads;
            self->xa7c_ = 0;
            if (self->mWeapon == 5) {
                state = 18;
            }
            break;
        }
        if (fn_7F2958C0(self, 0, 0.0f, 750.0f)) {
            self->xa78_ = kShootBlocked;
            self->xa7c_ = 0;
            SnakeArmsMotion(self, 5);
            SnakeSetHighMotion(self, -1, 6, bones);
            fn_7F296440(self, 2);
            break;
        }
        self->mHitFlags &= ~1;
        state = 1;
        onRelease = flags & kShootsOnRelease;
        if ((onRelease && (self->mPad->mButtons & kPadTriangle)) || lbl_80580780) {
            self->xa78_ += 2;
            self->mHitFlags |= 1;
            SnakeSound(0x4B, &self->mControl.mPosition, 0);
        }
        onPress = flags & kShootsOnPress;
        if (onPress && ((pressure <= 0 && self->xa84_ == 0) || (pressure < kFull && self->xa84_ != 0))) {
            if (self->xa84_ == 0) {
                self->xa78_ = kShootEnds;
                SnakeSound(0x4B, &self->mControl.mPosition, 0);
                self->mHitFlags |= 1;
            } else {
                self->xa78_ = kShootWaits;
            }
            break;
        }
        if (onPress && pressure < kFull) {
            self->mHitFlags &= ~0x400;
            SnakeChangeHighMotion(self, SNAKE_MORE(0), 0, bones);
            SnakeArmsMotionFrom(self, arms + 1, 0, 0);
        }
        if ((onRelease && !(self->mPad->mButtons & kPadSquare)) || (onPress && pressure >= kFull)) {
            if (self->mWeapon == 5 && (gMissilesFly & 0x100)) {
                break;
            }
            if (!fn_7F2BBB3C()) {
                self->xa78_ = kShootWaits;
                self->mHitFlags |= 1;
                break;
            }
            if (self->mWeapon == 18) {
                if (sRifleFrame != -1 && lbl_8058078C < sRifleWait) {
                    lbl_8058078C += gFrames - sRifleFrame;
                    break;
                }
                lbl_8058078C = 0.0f;
                sRifleFrame = gFrames;
            }
            if (self->xa9c_ > 0) {
                if (self->xa9c_ > 8) {
                    self->xa9c_ = 8;
                }
                if (--self->xa9c_ > 0) {
                    break;
                }
            }
            if (frames > kHoldFrames) {
                self->xa9e_ = 0;
                if (AmmoCount(self->mWeapon) > 0) {
                    state = 2;
                    SnakeSetHighMotion(self, SNAKE_MORE(1), 0, bones);
                    SnakeArmsMotion(self, 2);
                    self->xac1_ = 0;
                    self->xa78_ = kShootFires;
                    self->xa7c_ = 0;
                    self->xa84_ = gFrames;
                    if (self->mWeapon == 2 || self->mWeapon == 3) {
                        SnakeOwnHas(0x20000000000000LL);
                    }
                    self->mHitFlags &= ~0x400;
                } else {
                    if (!onPress || (onPress && !(self->mHitFlags & 0x400))) {
                        state = 2;
                    }
                    self->mHitFlags |= 0x400;
                    if (onPress && self->mHighMotion != SNAKE_MORE(0)) {
                        SnakeSetHighMotion(self, SNAKE_MORE(0), 0, bones);
                        SnakeArmsMotion(self, 1);
                    }
                    self->xa78_ = kShootWaits;
                    self->xa7c_ = 0;
                }
            }
        }
        break;
    case kShootFires:
        if (fn_7F2958C0(self, 0, 0.0f, 750.0f)) {
            self->xa78_ = kShootBlocked;
            self->xa7c_ = 0;
            SnakeArmsMotion(self, 5);
            SnakeSetHighMotion(self, -1, 6, bones);
            fn_7F296440(self, 2);
            break;
        }
        if (!SnakeSharedHas(0x20) && (flags & kAimsByItself)) {
            fn_7F2AACF8(self, 0);
        }
        switch (self->mWeapon) {
        case 1:
            if (SnakeSharedHas(0x4000000000000LL) && !SnakeSharedHas(1) && !(self->mPad->mButtons & kPadSquare)
                && SnakeHighFrame(self) >= 8) {
                if (++self->xa7c_ >= 8) {
                    self->xa78_ = kShootLowers;
                    SnakeOwnSet(0x20000000000LL);
                    if (SnakeSharedHas(HAS_WINTER_SUIT)) {
                        self->x4b8_ = 0;
                    } else {
                        self->x4b8_ = 25;
                    }
                    isDone = 0;
                    break;
                }
            } else {
                self->xa7c_ = 0;
            }
            if (SnakeHighFrame(self) >= 8) {
                SnakeOwnSet(0x80000000000LL);
            }
            isDone = self->mBody.mMotion->mLayers[1].mFlags >> 2 & 1;
            break;
        case 5:
        case 15:
        case 18:
            state = 1;
            isDone = self->mBody.mMotion->mLayers[1].mFlags >> 2 & 1;
            break;
        case 2:
        case 3:
        case 6:
            isDone = 0;
            if (SnakeHighFrame(self) >= 4) {
                isDone = 1;
            }
            break;
        default:
            isDone = 0;
            break;
        }
        if (isDone) {
            if (!(flags & kShootsOnPress)) {
                SnakeSetHighMotion(self, SNAKE_MORE(0), 6, bones);
                SnakeArmsMotion(self, 1);
            }
            self->xa78_++;
            self->xa7c_ = 0;
        }
        break;
    case kShootWaits:
        if (fn_7F2958C0(self, 0, 0.0f, 750.0f)) {
            self->xa78_ = kShootBlocked;
            self->xa7c_ = 0;
            SnakeArmsMotion(self, 5);
            SnakeSetHighMotion(self, -1, 6, bones);
            fn_7F296440(self, 2);
            break;
        }
        if (!SnakeSharedHas(0x20) && (flags & kAimsByItself)) {
            fn_7F2AACF8(self, 0);
        }
        state = 0;
        if (flags & kShootsOnRelease) {
            if (pressure < kLight || lbl_80580780) {
                if (++self->xa7c_ >= 8) {
                    self->xa78_ = kShootLowers;
                }
            } else {
                self->xfdc_ = gFrames;
                if (pressure > kHard) {
                    self->xa9e_ = 0;
                } else {
                    self->xa9e_ = 1;
                }
                self->xa9c_ = 4;
                self->xa78_ = kShootAims;
                self->xa7c_ = 0;
            }
        } else if (flags & kShootsOnPress) {
            if (pressure < kFull || AmmoCount(self->mWeapon) <= 0) {
                if ((flags & kHasEmptyMotion) && !(self->mHitFlags & 0x400)) {
                    SnakeSetHighMotion(self, SNAKE_MORE(3), 6, bones);
                    SnakeArmsMotion(self, 4);
                } else {
                    state = 1;
                }
                self->xa78_ = kShootLowers;
            } else {
                state = 1;
                if (AmmoCount(self->mWeapon) <= 0) {
                    if (self->mHighMotion != SNAKE_MORE(0)) {
                        SnakeSetHighMotion(self, SNAKE_MORE(0), 0, bones);
                        SnakeArmsMotionFrom(self, arms + 1, 0, 0);
                    }
                } else {
                    SnakeSetHighMotion(self, SNAKE_MORE(1), 0, bones);
                    self->xac4_ |= 4;
                    SnakeArmsMotionFrom(self, arms + 2, 0, 0);
                }
                self->xa9c_ = 1;
                self->xa78_ = kShootAims;
                self->xa7c_ = 0;
            }
        } else {
            if (pressure <= 0 && ++self->xa7c_ >= 8) {
                self->xa78_ = kShootLowers;
            } else {
                self->xa9c_ = 1;
                self->xa78_ = kShootAims;
                self->xa7c_ = 0;
            }
        }
        break;
    case kShootReloads:
        state = 0;
        if (self->mWeapon == 5) {
            state = 19;
        }
        self->xac4_ |= 0x40;
        SnakeSharedClear(0x800);
        SnakeOwnSet(0x80000000000LL);
        if ((self->xf40_ != 2 && SnakeHighFramePassed(self, 47)) || (self->xf40_ == 2 && SnakeFramePassed(self, 47))) {
            MagazineFill(self->mWeapon, 0);
        }
        if ((self->xf40_ != 2 && (self->mBody.mMotion->mLayers[1].mFlags & kEnded))
            || (self->xf40_ == 2 && (self->mBody.mMotion->mLayers[0].mFlags & kEnded))) {
            if (self->xf40_ == 2) {
                SnakeSetMotion(self, lbl_80580B64->mMotions[13], 0, 6);
            }
            SnakeSetHighMotion(self, SNAKE_MORE(0), 6, bones);
            if (!(self->mPad->mButtons & kPadSquare)) {
                SnakeBeginUpperAct(self, NULL);
                self->xf60_ = NULL;
                SnakeArmsMotion(self, 0);
            } else {
                self->xfdc_ = gFrames;
                if (pressure > kHard) {
                    self->xa9e_ = 0;
                } else {
                    self->xa9e_ = 1;
                }
                self->mHitFlags &= ~0x400;
                self->xa9c_ = 1;
                SnakeArmsMotion(self, 1);
                self->xa78_ = kShootAims;
                self->xa84_ = 0;
            }
        }
        if (self->xf40_ != 2) {
            frame = SnakeHighFrame(self);
        } else {
            frame = SnakeFrame(self);
        }
        /* what the weapon's actor does with the magazine */
        if (self->mWeapon == 2) {
            if (self->xf40_ != 2 ? SnakeHighFramePassed(self, 48) : SnakeFramePassed(self, 48)) {
                state = 8;
            } else if ((frame > 28 && frame < 48) || (frame > 48 && frame < 60)) {
                state = 6;
            } else if (frame >= 60 && frame < 67) {
                state = 9;
            } else if (frame >= 67) {
                state = 7;
            }
        } else if (self->mWeapon == 1) {
            if (self->xf40_ != 2 ? SnakeHighFramePassed(self, 48) : SnakeFramePassed(self, 48)) {
                state = 8;
            } else if ((frame > 28 && frame < 48) || (frame > 48 && frame < 60)) {
                state = 6;
            } else if (frame >= 60 && frame < 67) {
                state = 9;
            } else if (frame >= 67) {
                state = 7;
            }
        } else if (self->mWeapon == 3) {
            if (self->xf40_ != 2 ? SnakeHighFramePassed(self, 48) : SnakeFramePassed(self, 48)) {
                state = 8;
            } else if ((frame > 28 && frame < 48) || (frame > 48 && frame < 60)) {
                state = 6;
            } else if (frame >= 60 && frame < 67) {
                state = 9;
            } else if (frame >= 67) {
                state = 7;
            }
        } else if (self->mWeapon == 15) {
            if (SnakeSharedHas(HAS_WINTER_SUIT)) {
                if (self->xf40_ == 2) {
                    if (SnakeFramePassed(self, 7)) {
                        state = 4;
                    } else if (frame >= 7 && frame < 32) {
                        state = 7;
                    } else if (frame >= 32 && frame < 56) {
                        state = 6;
                    }
                } else {
                    if (SnakeHighFramePassed(self, 17)) {
                        state = 4;
                    } else if (frame >= 17 && frame < 34) {
                        state = 7;
                    } else if (frame >= 32 && frame < 67) {
                        state = 6;
                    }
                }
            } else {
                if (self->xf40_ == 2) {
                    if (SnakeFramePassed(self, 5)) {
                        state = 4;
                    } else if (frame >= 5 && frame < 32) {
                        state = 7;
                    } else if (frame >= 32 && frame < 54) {
                        state = 6;
                    }
                } else {
                    if (SnakeHighFramePassed(self, 13)) {
                        state = 4;
                    } else if (frame >= 13 && frame < 34) {
                        state = 7;
                    } else if (frame >= 32 && frame < 54) {
                        state = 6;
                    }
                }
            }
        } else if (self->mWeapon == 18) {
            if (SnakeSharedHas(HAS_WINTER_SUIT)) {
                if (self->xf40_ == 2) {
                    if (SnakeFramePassed(self, 7)) {
                        state = 4;
                    } else if (frame >= 7 && frame < 32) {
                        state = 7;
                    } else if (frame >= 32 && frame < 56) {
                        state = 6;
                    }
                } else {
                    if (SnakeHighFramePassed(self, 17)) {
                        state = 4;
                    } else if (frame >= 17 && frame < 34) {
                        state = 7;
                    } else if (frame >= 32 && frame < 67) {
                        state = 6;
                    }
                }
            } else if (self->xf40_ != 2 ? SnakeHighFramePassed(self, 13) : SnakeFramePassed(self, 13)) {
                state = 4;
            } else if (frame >= 13 && frame < 35) {
                state = 7;
            } else if (frame >= 35 && frame < 63) {
                state = 6;
            }
        } else if (self->mWeapon == 5) {
            if (self->xf40_ != 2 ? SnakeHighFramePassed(self, 26) : SnakeFramePassed(self, 26)) {
                state = 6;
            }
            if (self->xf40_ != 2 ? SnakeHighFramePassed(self, 50) : SnakeFramePassed(self, 52)) {
                state = 7;
            }
            if (self->xf40_ != 2 ? SnakeHighFramePassed(self, 69) : SnakeFramePassed(self, 71)) {
                state = 20;
            }
        }
        break;
    case kShootBlocked:
        SnakeOwnClear(0x8000000);
        fn_7F296440(self, 2);
        self->xac4_ |= 0x20;
        if (!SnakeSharedHas(0x20) && (flags & kAimsByItself)) {
            fn_7F2AACF8(self, self->xa9a_);
        }
        self->xa9a_ = 0;
        if (lbl_80580780 || !(self->mPad->mButtons & kPadSquare) || ((flags & kShootsOnRelease) && pressure < kLight)) {
            if (++self->xa7c_ >= 8) {
                self->xa78_ = kShootLowers;
                break;
            }
        } else {
            self->xa7c_ = 0;
        }
        if (!fn_7F2958C0(self, 0, 0.0f, 1100.0f)) {
            if (++self->xa9c_ >= 8) {
                self->xfdc_ = gFrames;
                if (pressure > kHard) {
                    self->xa9e_ = 0;
                } else {
                    self->xa9e_ = 1;
                }
                self->mHitFlags &= ~0x400;
                SnakeArmsMotion(self, 1);
                SnakeSetHighMotion(self, SNAKE_MORE(0), 6, bones);
                self->xa9c_ = 8;
                self->xa78_ = kShootAims;
            }
        } else {
            self->xa9c_ = 0;
        }
        if (self->mFacedDistance < 300.0f) {
            self->xac4_ |= 0x400;
        } else if (self->mFacedDistance < 450.0f) {
            self->xac4_ |= 0x200;
        }
        break;
    case kShootLowers:
        ends = 0;
        SnakeSharedClear(0x800);
        if (!lbl_80580780) {
            if ((flags & kShootsOnRelease) && pressure >= kLight) {
                self->xfdc_ = gFrames;
                if (pressure > kHard) {
                    self->xa9e_ = 0;
                } else {
                    self->xa9e_ = 1;
                }
                self->xa9c_ = 4;
                self->xa78_ = kShootAims;
                self->xa7c_ = 0;
                break;
            }
            if ((flags & kShootsOnPress) && pressure >= kFull) {
                if (self->mHitFlags & 0x400) {
                    if (self->mHighMotion != SNAKE_MORE(0)) {
                        SnakeSetHighMotion(self, SNAKE_MORE(0), 0, bones);
                        SnakeArmsMotionFrom(self, arms + 1, 0, 0);
                    }
                } else if (AmmoCount(self->mWeapon) > 0) {
                    SnakeSetHighMotion(self, SNAKE_MORE(1), 0, bones);
                    self->xac4_ |= 4;
                    SnakeArmsMotionFrom(self, arms + 2, 0, 0);
                }
                self->xa9c_ = 1;
                state = 1;
                self->xa78_ = kShootAims;
                self->xa7c_ = 0;
                break;
            }
        }
        if ((flags & kHasEmptyMotion) && self->mHighMotion == SNAKE_MORE(3)) {
            if ((self->mBody.mMotion->mLayers[1].mFlags & kEnded) || (self->mPad->mButtons & kPadDirections)) {
                ends = 1;
            }
        } else {
            ends = 1;
        }
        if (ends) {
            SnakeArmsMotion(self, 0);
            SnakeBeginUpperAct(self, NULL);
            self->xf60_ = NULL;
        }
        break;
    case kShootEnds:
        SnakeArmsMotion(self, 0);
        SnakeBeginUpperAct(self, NULL);
        self->xf60_ = NULL;
        break;
    }
    self->mWeaponState = state;
    self->xa98_ = pressure;
    /* standing with one of two weapons his foot stays where it is */
    if (self->xf40_ == 0 && (self->mWeapon == 3 || self->mWeapon == 2)
        && (self->mHighMotion == SNAKE_MORE(0) || self->mHighMotion == SNAKE_MORE(2) || self->mHighMotion == SNAKE_MORE(1))) {
        if (SnakeOwnHas(0x20000000000000LL) && self->x522_ == self->mControl.mRotation.y) {
            self->mHangWay.w += 1.0f;
            count = self->mHangWay.w;
            if (count >= 5.0f) {
                SnakePartPlace(self, 20, &step);
                PSVEC4Subtract(&self->mHangWay, &step, &step);
                fn_7F296FF4(self, &step);
                self->mControl.mStep.x += step.x;
                self->mControl.mStep.z += step.z;
                self->mHangWay.w = count;
            }
            count = self->mHangWay.w;
            if (count >= 4.0f) {
                SnakePartPlace(self, 20, &self->mHangWay);
                self->mHangWay.w = count;
            } else {
                SnakeOwnSet(0x2000000);
            }
        } else {
            self->mHangWay.w = 0.0f;
        }
    } else if (self->xf40_ != 0) {
        self->mHangWay.w = -32.0f;
    } else {
        self->mHangWay.w = 0.0f;
    }
}

void fn_7F2ACDD4(SnakeActor* self, s32 time) {
    s32 state;
    s32 frames;
    s32 flags;
    s32 pressure;
    s32 number;
    s32 motion;
    s32 isDone;
    s32 ends;
    f32 height;

    if (lbl_805577E8 && SnakeSharedHas(1)) {
        SnakeEyesOff(self);
    }
    frames = self->xa4c_;
    SnakeSharedSet(0x800);
    SnakeOwnSet(0x30C002212LL);
    flags = self->mWeaponKind->mFlags;
    pressure = self->mPad->mPressures[7];
    if (time == 0) {
        SnakeSound(0x88E, &gSnakePosition, 1);
        switch (self->xf40_) {
        case 0:
            number = 0x138;
            motion = lbl_80580B64->mMotions[0];
            break;
        case 1:
            number = 0x139;
            motion = lbl_80580B64->mMotions[12];
            break;
        case 2:
        default:
            number = 0x13A;
            motion = lbl_80580B64->mMotions[13];
            break;
        }
        SnakeSetMotion(self, motion, 0, 6);
        SnakeSetHighMotion(self, number, 6, kArmBones);
        self->xa84_ = number;
        self->xf60_ = NULL;
        self->xf58_ = gNoAngles;
        self->mAimSide = 0;
        self->xa90_ = pressure;
        self->xa92_ = SnakeOwnHas(0x8000000000000LL) || !SnakeSharedHas(1) ? 1 : 0;
        SnakeOwnClear(0x8000000000000LL);
        self->xa94_ = 1;
        self->xfdc_ = gFrames;
        self->xa96_ = 1;
    }
    /* how high his eyes are */
    if (self->xf40_ == 0) {
        height = 1250.0f;
    } else if (self->xf40_ == 1) {
        height = 750.0f;
    } else if (frames >= kHoldFrames && (self->xa70_ == kShootAims || self->xa70_ == kShootBlocked)) {
        if (self->mControl.mGroundKinds[0] & 0x8000) {
            height = fn_7F29713C(self->mControl.mFloor, self->mControl.mGround);
        } else {
            height = 0.0f;
        }
    } else {
        fn_7F29800C(self, 500.0f);
        if (self->mControl.mGroundKinds[0] & 0x8000) {
            height = 250.0f + fn_7F29713C(self->mControl.mFloor, self->mControl.mGround);
        } else {
            height = 250.0f;
        }
    }
    self->mEye.x = self->mControl.mPosition.x;
    self->mEye.z = self->mControl.mPosition.z;
    self->mEye.y = self->mControl.mGround + height;
    if (frames == 2) {
        if (fn_7F2958C0(self, 1, height, 750.0f)) {
            self->xa70_ = kShootBlocked;
            self->xa74_ = 0;
            SnakeSetHighMotion(self, -1, 6, kArmBones);
            fn_7F296440(self, 2);
            SnakeEyesOff(self);
        } else {
            SnakeEyesOn(self);
        }
    }
    if (frames < kHoldFrames) {
        return;
    }
    if (frames == kHoldFrames && self->xa70_ != kShootBlocked) {
        NoiseMake(3, &self->mControl.mPosition, self->mControl.mMapBit);
    }
    state = 0;
    switch (self->xa70_) {
    case kShootAims:
        fn_7F29E0A8(self);
        fn_7F293E9C(self);
        self->xa92_ = 0;
        if (fn_7F2958C0(self, 1, height, 750.0f)) {
            self->xa70_ = kShootBlocked;
            self->xa74_ = 0;
            SnakeSetHighMotion(self, -1, 6, kArmBones);
            fn_7F296440(self, 2);
            SnakeEyesOff(self);
            break;
        }
        state = 1;
        self->mHitFlags &= ~1;
        if (((flags & kShootsOnRelease) && self->xa90_ > 0 && self->xa90_ < kLight && pressure > 0 && pressure < kLight)
            || lbl_80580780) {
            self->xa70_ = kShootWaits;
            self->mHitFlags |= 1;
            SnakeSound(0x4B, &self->mControl.mPosition, 0);
        }
        if (!(self->mPad->mButtons & kPadSquare)) {
            if (gNikitaState[self->mView] != kNikitaNone || GameStatus(0x90)) {
                self->xa70_ = kShootWaits;
                self->mHitFlags |= 1;
                break;
            }
            if (!fn_7F2BBB3C()) {
                self->xa70_ = kShootWaits;
                self->mHitFlags |= 1;
                break;
            }
            if (self->xa94_ > 0) {
                if (self->xa94_ > 8) {
                    self->xa94_ = 8;
                }
                if (--self->xa94_ > 0) {
                    break;
                }
            }
            if (frames > kHoldFrames) {
                self->xa96_ = 0;
                state = 2;
                if (AmmoCount(kNikita) > 0) {
                    SnakeSetHighMotion(self, self->xa84_, 0, kArmBones);
                    self->xa70_ = kShootFires;
                    self->xa74_ = 0;
                } else {
                    self->xa70_ = kShootWaits;
                    self->xa74_ = 0;
                }
            }
        }
        break;
    case kShootFires:
        if (fn_7F2958C0(self, 1, height, 750.0f)) {
            self->xa70_ = kShootBlocked;
            self->xa74_ = 0;
            SnakeSetHighMotion(self, -1, 6, kArmBones);
            fn_7F296440(self, 2);
            SnakeEyesOff(self);
            break;
        }
        isDone = 0;
        if (SnakeHighFrame(self) >= 4) {
            isDone = 1;
        }
        if (isDone) {
            SnakeSetHighMotion(self, self->xa84_, 6, kArmBones);
            self->xa70_ = kShootWaits;
            self->xa74_ = 0;
        }
        break;
    case kShootWaits:
        if (fn_7F2958C0(self, 1, height, 750.0f)) {
            self->xa70_ = kShootBlocked;
            self->xa74_ = 0;
            SnakeSetHighMotion(self, -1, 6, kArmBones);
            fn_7F296440(self, 2);
            SnakeEyesOff(self);
            break;
        }
        state = 0;
        if (++self->xa74_ == 8) {
            self->xa70_ = kShootLowers;
        }
        break;
    case kShootBlocked:
        SnakeOwnSet(0x300002000LL);
        fn_7F29E0A8(self);
        fn_7F293E9C(self);
        SnakeOwnClear(0x8000000);
        self->xac4_ |= 0x20;
        self->xa9a_ = 0;
        if (!(self->mPad->mButtons & kPadSquare) || ((flags & kShootsOnRelease) && pressure < kLight)) {
            if (++self->xa74_ >= 8) {
                self->xa70_ = kShootLowers;
                break;
            }
        } else {
            self->xa74_ = 0;
        }
        if (!fn_7F2958C0(self, 1, height, 750.0f)) {
            if (++self->xa94_ >= 8) {
                self->xfdc_ = gFrames;
                if (pressure > kHard) {
                    self->xa96_ = 0;
                } else {
                    self->xa96_ = 1;
                }
                SnakeSetHighMotion(self, self->xa84_, 6, kArmBones);
                self->xa94_ = 8;
                self->xa70_ = kShootAims;
                SnakeEyesOn(self);
            }
        } else {
            self->xa94_ = 0;
        }
        break;
    case kShootLowers:
        ends = 0;
        SnakeSharedClear(0x800);
        if ((flags & kHasEmptyMotion) && self->mHighMotion == lbl_80580B64->mMoreMotions[3]) {
            if (self->mBody.mMotion->mLayers[1].mFlags & kEnded) {
                SnakeSetHighMotion(self, -1, 6, kArmBones);
                ends = 1;
            }
        } else {
            ends = 1;
        }
        if (ends) {
            SnakeSetHighMotion(self, self->xa84_, 6, kArmBones);
            self->xf60_ = NULL;
            self->xa70_ = kShootEnds;
            self->xa74_ = 0;
        }
        break;
    case kShootEnds:
        if (++self->xa74_ == 60) {
            SnakeEyesOff(self);
        }
        if (gNikitaState[self->mView] == kNikitaNone || gNikitaState[self->mView] == kNikitaIsLost) {
            SnakeSetHighMotion(self, -1, 6, kArmBones);
            SnakeBeginAct(self, lbl_7F485D9C[self->xf40_]);
        } else {
            if (self->xa74_ > 64) {
                SnakeOwnSet2(0x200);
            }
            if (MapBoxHolds(gShownGrounds, &gNikitaPlace, 0xC39DE4)) {
                SnakeOwnSet2(0x80);
            } else {
                SnakeOwnSet2(0x100);
            }
        }
        break;
    }
    self->mWeaponState = state;
    self->xa90_ = pressure;
}
