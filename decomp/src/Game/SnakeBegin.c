#include "Engine/GameState.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Book.h"
#include "Game/Bullet.h"
#include "Game/C4.h"
#include "Game/Claymore.h"
#include "Game/Ground.h"
#include "Game/MerylAlly.h"
#include "Game/MotionSounds.h"
#include "Game/MovingWalls.h"
#include "Game/Nikita.h"
#include "Game/QuickChange.h"
#include "Game/SnakeActor.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"
#include "Sdk/MTX.h"

/* What Snake begins to do when the player presses a button: weapons, fists; and the wall he leans on. */

enum { kMostLaid = 16 };                            /* claymores, C4, books */

/* A trigger-like pressure: enough of the button to count. */
enum { kPressure = 0x18, kPressureSquare = 7 };

/* Of SnakeWeapon.mFlags, as far as they are known. */
enum {
    kWeaponOnPress = 1,                             /* once for each time the button is pressed */
    kWeaponByPressure = 0x80,
    kWeaponOwnAct = 0x400,                          /* takes the whole body, not only the arms */
    kWeaponLaid = 0x1000000
};

extern void (*lbl_80580ABC)(SnakeActor* self);      /* in place of all this, or NULL */

void fn_7F29AD9C(SnakeActor* self) {
    SnakeOwnSet(0x300000000LL);
    fn_7F2994D4(self);
    self->mLook.x = self->mSlope;
}

s32 fn_7F29ADE0(SnakeActor* self) {
    return SnakeInMapBox(self, 0xC39DE4);
}

void SnakeTakeButtons(SnakeActor* self) {
    u32 pressed;
    SnakeWeapon* kind;
    u32 buttons;
    Pad* pad;
    s32 flags;
    SnakeAct act;

    if (lbl_80580780 != 0) {
        return;
    }
    if (lbl_80580ABC != NULL) {
        if (gWeaponChanged != 0 || gItemChanged != 0) {
            return;
        }
        lbl_80580ABC(self);
        return;
    }
    if (self->mUpperAct != NULL) {
        return;
    }
    kind = self->mWeaponKind;
    pad = self->mPad;
    flags = kind->mFlags;
    pressed = pad->mPressed;
    buttons = pad->mButtons;
    if (flags & kWeaponOnPress) {
        buttons = pressed;
    }
    if ((buttons & kPadSquare) || lbl_80580784 != 0) {
        if (gWeaponChanged != 0 || gItemChanged != 0) {
            return;
        }
        if ((flags & kWeaponByPressure) && pad->mPressures[kPressureSquare] < kPressure) {
            return;
        }
        if (SnakeWeaponFlags(self) & kWeaponLaid) {
            switch ((s32)self->mWeapon) {
            case 8:
                if (gClaymores >= kMostLaid) {
                    SnakeRefuseSound();
                    return;
                }
                break;
            case 9:
                if (lbl_80580946 >= kMostLaid) {
                    SnakeRefuseSound();
                    return;
                }
                break;
            case 21:
                if (gBooks >= kMostLaid) {
                    SnakeRefuseSound();
                    return;
                }
                break;
            }
        }
        act = self->mWeaponKind->xc_;
        if (act != NULL) {
            if (kind->mFlags & kWeaponOwnAct) {
                if (self->mWeapon == 6 && ((SnakeSharedHas(0x40) && !SnakeOwnHas(0x20000)) || gNikitaState[0] != 0 || GameStatus(0x90))) {
                    if (pressed & kPadSquare) {
                        SnakeRefuseSound();
                    }
                    return;
                }
                SnakeBeginAct(self, act);
            } else {
                SnakeBeginUpperAct(self, act);
            }
        } else if (self->mWeapon == 0 && !SnakeStatus(0, 0x8000000000100002LL)) {
            switch (self->xf40_) {
            case 0:
                if (lbl_80580B64->mStickPush > 0 || SnakeStatus(0, 0x8000000000400000LL)) {
                    SnakeBeginAct(self, fn_7F2A99B8);
                } else {
                    SnakeBeginAct(self, GrabStandingAct);
                }
                SnakeOwnSet(0x300);
                SnakeSharedSet(0x6000000);
                break;
            case 1:
                SnakeBeginAct(self, GrabLyingAct);
                SnakeOwnSet(0x300);
                SnakeSharedSet(0x6000000);
                break;
            }
        }
    } else if ((pressed & kPadCircle) && !SnakeSharedHas(0x200000000000LL)) {
        if (gWeaponChanged != 0 || gItemChanged != 0) {
            return;
        }
        if (self->xf40_ == 0) {
            if (self->mWeapon == 6) {
                SnakeBeginAct(self, fn_7F2AAA1C);
            } else {
                SnakeBeginAct(self, fn_7F2A9DE0);
            }
            SnakeBeginUpperAct(self, NULL);
            SnakeOwnSet(0x300);
            SnakeSharedSet(0x6000000);
        }
    }
}

void SnakeRefuseSound(void) {
    SoundPlay(32, 63, 0x23);
}

void fn_7F29B20C(SnakeActor* self) {
    if ((self->mPad->mPressed & kPadCircle) == 0) {
        return;
    }
    if (self->xf40_ == 0) {
        if (self->mAct == fn_7F2A3634 && fn_7F296054(self) == 0) {
            if (self->mUpperAct == fn_7F2B438C || self->mUpperAct == fn_7F2B4484) {
                switch (self->xa78_) {
                case 1:
                    SnakeBeginUpperAct(self, fn_7F2B4484);
                    break;
                case 2:
                    SnakeBeginUpperAct(self, fn_7F2B438C);
                    break;
                }
            } else {
                SnakeBeginUpperAct(self, fn_7F2B438C);
            }
        } else if (self->mUpperAct == fn_7F2B4264 || self->mUpperAct == fn_7F2B4560) {
            switch (self->xa78_) {
            case 1:
                SnakeBeginUpperAct(self, fn_7F2B4560);
                break;
            case 2:
                SnakeBeginUpperAct(self, fn_7F2B4264);
                break;
            }
        } else {
            SnakeBeginUpperAct(self, fn_7F2B4264);
        }
    } else if (self->mUpperAct == fn_7F2B4264 || self->mUpperAct == fn_7F2B4560) {
        switch (self->xa78_) {
        case 1:
            SnakeBeginUpperAct(self, fn_7F2B4560);
            break;
        case 2:
            SnakeBeginUpperAct(self, fn_7F2B4264);
            break;
        }
    } else {
        SnakeBeginUpperAct(self, fn_7F2B4264);
    }
}

s32 fn_7F29B3C4(SnakeActor* self, s32 layer) {
    MotionSounds* sounds = self->mBody.mMotion->mSounds;
    SoundLayer* at;
    SoundEvent* next;
    struct EventSound* sound;
    s32 time;

    if (sounds == NULL) {
        return -1;
    }
    at = &sounds->mLayers[layer];
    if (!(at->mFlags & kSoundsPlay)) {
        return -1;
    }
    if (at->mFlags & (kSoundsSilent | kSoundsWait)) {
        return -1;
    }
    next = at->mNext;
    time = at->mTime + at->mSpeed;
    if (time < next->mTime || time == 0xFFFF) {
        return -1;
    }
    sound = &at->mSounds->mSounds[next->mSound];
    return sound->mPart;
}

s32 fn_7F29B468(SnakeActor* self) {
    Vec4 at;
    s32 part;
    s32 isSecond;
    f32 length;
    f32 down;

    part = fn_7F29B3C4(self, 1);
    if (part < 0) {
        return 0;
    }
    SnakePartPlace(self, part, &at);
    {
        Vec4 ahead = {0.0f, 0.0f, 100.0f, 0.0f};

        TransformMake(&lbl_7F493220, &self->mControl.mRotation);
        TransformDirections(&ahead, &ahead, 1);
        PSVEC4Add(&at, &ahead, &at);
    }
    isSecond = 0;
    for (;;) {
        if (fn_7F10B744(self->mControl.mMap, &self->mControl.mPosition, &at, 0xF, 0x10, 0x10)) {
            fn_7F10B7A4(&at);
            length = VecLength(&at);
            if (length < 5.0f) {
                at = lbl_7F493220;
            } else {
                VecSetLength(&at, &at, 0.0f, length - 4.0f);
            }
            PSVEC4Add(&self->mControl.mPosition, &at, &at);
        }
        down = SnakeSharedHas(0x2000000000LL) ? -520.0f : -550.0f;
        down -= 100.0f;
        if (gState->mWeapon != 0) {
            Vec4 side = {-100.0f, 0.0f, 0.0f, 0.0f};
            Vec4 way;
            Vec4 middle;

            middle = self->mControl.mPosition;
            middle.y = at.y;
            PSVEC4Subtract(&at, &middle, &way);
            TransformMake(&lbl_7F493220, &self->mControl.mRotation);
            TransformDirections(&side, &side, 1);
            if (PSVECDotProduct((Vec*)&side, (Vec*)&way) > 0.0f) {
                down -= 200.0f;
            }
        }
        if (SnakeFindWall(self->mControl.mMap, &at, &lbl_7F493220, &self->mControl.mRotation, 0x4F, 0, 0, down)) {
            lbl_80580884.mMoving = NULL;
            lbl_80580884 = *lbl_80580B64->x3e0_;
            lbl_80580880 = part;
            if (lbl_80580884.mIsFloor == 1 || !(lbl_80580B64->x3e4_ & 0x20000)) {
                self->mWallMaterial = WallMaterial(lbl_80580B64->x3e4_);
            }
            if (lbl_80580884.mMoving != NULL && lbl_80580884.mIsFloor == 0 && ((MovingWall*)lbl_80580884.mMoving)->mRiders != NULL) {
                WallTellRiders(lbl_80580884.mMoving, 0);
            }
            SnakeOwnSet(0x1000000000LL);
            break;
        }
        if (isSecond != 0) {
            break;
        }
        isSecond = 1;
        at.y -= 60.0f;
    }
    return 1;
}
