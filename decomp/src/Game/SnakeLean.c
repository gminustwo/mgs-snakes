#include "Engine/Ease.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/C4.h"
#include "Game/MapBoxes.h"
#include "Game/SnakeActor.h"
#include "Game/SnakeLook.h"
#include "Game/Status.h"
#include "Sdk/MTX.h"

/* Snake leans with his back on a wall, standing or squatting, goes along it, and looks round its end: things he does by himself
 * (SnakeActor.mAct). A piece of the same source file as Game/SnakeCrawl.c before it. Which side is right and which left is a guess
 * everywhere here. */

enum {                                              /* places in SnakeActor.mMotions, by where they are used here */
    kMotionLeans = 17,
    kMotionLeansSquatting = 18,
    kMotionGoesLeft = 19,
    kMotionGoesRight = 20,
    kMotionSquatsLeft = 21,
    kMotionSquatsRight = 22
};

enum { kWallNone = -1, kWallHere = 0, kWallLeft = 2, kWallRight = 3 };      /* SnakeActor.x3fc_ */
enum { kSideLeft = 0, kSideRight = 1 };
enum { kFacedBoxLeft = 2, kFacedBoxRight = 4 };     /* FacedBox.mFlags: he can't step out to that side (a guess) */
enum { kWeaponC4 = 9, kMostC4 = 16 };

#define kStatusEyes 1                               /* SnakeSharedHas: he looks through his own eyes */
#define kStatusCorner 0x40000000000LL               /* a guess: he is where he can look round a corner */

#define DIRECTIONS(self) ((self)->mPad->mButtons & kPadDirections)
#define CROSS(self) ((self)->mPad->mPressed & kPadCross)

/* C4 is put on the wall. */
#define LAY_C4(self, box)                                                                                                       \
    if (!(box) && (self)->mWeapon == kWeaponC4 && ((self)->mPad->mPressed & kPadSquare)) {                                      \
        if (lbl_80580946 >= kMostC4) {                                                                                          \
            SnakeRefuseSound();                                                                                                      \
        } else {                                                                                                                \
            SnakeBeginAct(self, PlantC4WallAct);                                                                                     \
        }                                                                                                                       \
    }

/* He steps out from the wall with his weapon. */
#define STEP_OUT(self, way, side, length, act)                                                                                  \
    fn_7F295E98(self, way, side, length);                                                                                       \
    SnakeCornerReset(self);                                                                                                          \
    SnakeBeginAct(self, act);                                                                                                     \
    SnakeOwnSet(0x302)

/* He leans on a wall. */
void SnakeLeanAct(SnakeActor* self, s32 time) {
    s32 box;
    s32 found;

    SnakeSharedSet(0x100000000000LL);
    if ((box = SnakeInMapBox(self, 0x47BFE3)) != 0) {
        fn_7F2947A4(self);
    }
    if (time == 0) {
        SnakeSetPose(self, 0);
        fn_7F294528(self);
        SnakeSetMotion(self, lbl_80580B64->mMotions[kMotionLeans], 0, 6);
        lbl_80580B08[0] = self->mControl.mTurn.y;
        self->mActName = 0xA5D059;
    }
    if (!box) {
        fn_7F2969B0(self);
    }
    if (!box && SnakeSharedHas(0x400000000000LL)) {
        SnakeLeanReset(self);
        SnakeBeginAct(self, SnakeStandAct);
        return;
    }
    if (SnakeSharedHas(kStatusEyes)) {
        if (box) {
            fn_7F294740(self);
            SnakeOwnSet(0x2008);
            fn_7F2994D4(self);
        } else if (self->xb50_ != DIRECTIONS(self)) {
            SnakeLeanReset(self);
            SnakeBeginAct(self, SnakeStandAct);
            return;
        }
        if (!box && (CROSS(self) || fn_7F296D0C(self)) && !fn_7F03C214(&self->mControl, 0xD1F5E4)) {
            SnakeBeginAct(self, SnakeLeanSquatAct);
        }
    } else {
        fn_7F294660(self);
        fn_7F294740(self);
        if (!box && (SnakeSharedHas(kStatusCorner) || fn_7F296054(self))) {
            if (SnakeSharedHas(kStatusCorner) && fn_7F293974(self, 0)) {
                SnakeBeginAct(self, fn_7F2A5FD0);
                return;
            }
            if (SnakeSharedHas(kStatusCorner) && fn_7F293974(self, 1)) {
                SnakeBeginAct(self, fn_7F2A600C);
                return;
            }
            if (AngleBetween(self->mControl.mRotation.y, lbl_80580B64->mLeanYaw + 0x800) < 0x40
                && (self->mPad->mPressed & kPadSquare) && self->mUpperAct == NULL && (SnakeWeaponFlags(self) & 0x200000)) {
                Vec4 right;
                Vec4 left;
                f32 rightLength;
                f32 leftLength;
                s32 rightBarred;
                s32 leftBarred;

                if (SnakeSharedHas(kStatusCorner)) {
                    rightLength = fn_7F295BFC(self, kSideRight, &right);
                    leftLength = fn_7F295BFC(self, kSideLeft, &left);
                } else {
                    rightLength = leftLength = 649.0f;
                    TransformMake(&lbl_7F493220, &self->mControl.mRotation);
                    right.x = 1.0f;
                    right.y = right.z = 0.0f;
                    left.x = -1.0f;
                    left.y = left.z = 0.0f;
                    TransformDirections(&right, &right, 1);
                    TransformDirections(&left, &left, 1);
                }
                if (rightLength < 650.0f || leftLength < 650.0f) {
                    rightBarred = fn_7F295DD0(self, kSideRight);
                    leftBarred = fn_7F295DD0(self, kSideLeft);
                    rightBarred |= fn_7F295C88(self, kSideRight, rightLength);
                    leftBarred |= fn_7F295C88(self, kSideLeft, leftLength);
                    if (lbl_80580B64->mFacedBox != NULL) {
                        rightBarred |= lbl_80580B64->mFacedBox->mFlags & kFacedBoxRight;
                        leftBarred |= lbl_80580B64->mFacedBox->mFlags & kFacedBoxLeft;
                    }
                    if (!rightBarred && !leftBarred) {
                        if (rightLength < leftLength) {
                            fn_7F295E98(self, &right, kSideRight, rightLength);
                            SnakeCornerReset(self);
                            SnakeBeginAct(self, fn_7F2A6C54);
                        } else {
                            fn_7F295E98(self, &left, kSideLeft, leftLength);
                            SnakeCornerReset(self);
                            SnakeBeginAct(self, fn_7F2A6C18);
                        }
                        SnakeOwnSet(0x302);
                        return;
                    }
                    if (!rightBarred && rightLength < 650.0f) {
                        STEP_OUT(self, &right, kSideRight, rightLength, fn_7F2A6C54);
                        return;
                    }
                    if (!leftBarred && leftLength < 650.0f) {
                        STEP_OUT(self, &left, kSideLeft, leftLength, fn_7F2A6C18);
                        return;
                    }
                }
                if (!fn_7F295C88(self, kSideRight, 450.0f) && !fn_7F295DD0(self, kSideRight)) {
                    FacedBox* faced = lbl_80580B64->mFacedBox;

                    if (faced == NULL || (faced != NULL && !(faced->mFlags & kFacedBoxRight))) {
                        fn_7F295E98(self, &right, kSideRight, 0.0f);
                        SnakeCornerReset(self);
                        SnakeOwnSet(0x302);
                        SnakeBeginAct(self, fn_7F2A6C54);
                        return;
                    }
                } else if (!fn_7F295C88(self, kSideLeft, 450.0f) && !fn_7F295DD0(self, kSideLeft)) {
                    FacedBox* faced = lbl_80580B64->mFacedBox;

                    if (faced == NULL || (faced != NULL && !(faced->mFlags & kFacedBoxLeft))) {
                        fn_7F295E98(self, &left, kSideLeft, 0.0f);
                        SnakeCornerReset(self);
                        SnakeOwnSet(0x302);
                        SnakeBeginAct(self, fn_7F2A6C18);
                        return;
                    }
                }
            }
        }
        switch (lbl_80580B64->x3fc_) {
            case kWallNone:
                if (!box && ++self->xa70_ >= 4 && fn_7F2BBB3C()) {
                    SnakeLeanReset(self);
                    SnakeBeginAct(self, SnakeStandAct);
                }
                break;
            case kWallHere:
                if (!box && (CROSS(self) || fn_7F296D0C(self)) && !fn_7F03C214(&self->mControl, 0xD1F5E4)) {
                    SnakeBeginUpperAct(self, NULL);
                    SnakeBeginAct(self, SnakeLeanSquatAct);
                } else if (!box) {
                    fn_7F29B20C(self);
                }
                break;
            case 1:
                break;
            case kWallRight:
                if (!box && (CROSS(self) || fn_7F296D0C(self)) && !fn_7F03C214(&self->mControl, 0xD1F5E4)) {
                    SnakeBeginAct(self, SnakeLeanSquatAct);
                } else if (fn_7F295CC8(self, kSideRight, 450.0f, 650.0f)) {
                    SnakeBeginAct(self, fn_7F2A323C);
                } else if (!box) {
                    fn_7F29B20C(self);
                }
                break;
            case kWallLeft:
                if (!box && (CROSS(self) || fn_7F296D0C(self)) && !fn_7F03C214(&self->mControl, 0xD1F5E4)) {
                    SnakeBeginAct(self, SnakeLeanSquatAct);
                } else if (fn_7F295CC8(self, kSideLeft, 450.0f, 650.0f)) {
                    SnakeBeginAct(self, fn_7F2A3634);
                } else if (!box) {
                    fn_7F29B20C(self);
                }
                break;
        }
    }
    found = fn_7F2972BC(self, &self->mControl.mRotation, 440.0f, 440.0f, 750.0f);
    if (found & 1) {
        SnakeOwnSet(0x2040000);
        EaseFAllBy4(&self->mControl.mStep, &self->mSidePushes[1], 3);
    } else if (found & 2) {
        SnakeOwnSet(0x2040000);
        EaseFAllBy4(&self->mControl.mStep, &self->mSidePushes[0], 3);
    }
    LAY_C4(self, box);
}

/* He squats there. */
void SnakeLeanSquatAct(SnakeActor* self, s32 time) {
    s32 box;
    s32 found;

    SnakeSharedSet(0x100000000000LL);
    SnakeOwnSet(0x20000000);
    SnakeOwnSet(0x20);
    if ((box = SnakeInMapBox(self, 0x47BFE3)) != 0) {
        fn_7F2947A4(self);
    }
    if (time == 0) {
        SnakeSetPose(self, 1);
        fn_7F294528(self);
        SnakeSetMotion(self, lbl_80580B64->mMotions[kMotionLeansSquatting], 0, 6);
        lbl_80580B08[0] = self->mControl.mTurn.y;
        self->mHeight = lbl_7F485D54[1];
        self->mActName = 0x8CD046;
    }
    if (!box) {
        fn_7F2969B0(self);
    }
    if (!box && SnakeSharedHas(0x400000000000LL)) {
        SnakeLeanReset(self);
        SnakeBeginAct(self, SnakeStandAct);
        return;
    }
    if (SnakeSharedHas(kStatusEyes)) {
        if (box) {
            fn_7F294740(self);
            SnakeOwnSet(0x2008);
            fn_7F2994D4(self);
        } else if (self->xb50_ != DIRECTIONS(self)) {
            SnakeLeanReset(self);
            SnakeBeginAct(self, SnakeSquatAct);
            return;
        }
        if (box || CROSS(self)) {
            if (!fn_7F296D0C(self)) {
                SnakeBeginAct(self, SnakeLeanAct);
            }
        }
    } else {
        fn_7F294660(self);
        fn_7F294740(self);
        if (!box && SnakeSharedHas(kStatusCorner)) {
            if (fn_7F293974(self, 0)) {
                SnakeBeginAct(self, fn_7F2A604C);
                return;
            }
            if (fn_7F293974(self, 1)) {
                SnakeBeginAct(self, fn_7F2A608C);
                return;
            }
            if (AngleBetween(self->mControl.mRotation.y, lbl_80580B64->mLeanYaw + 0x800) < 0x40
                && (self->mPad->mPressed & kPadSquare) && self->mUpperAct == NULL && (SnakeWeaponFlags(self) & 0x200000)) {
                Vec4 right;
                Vec4 left;
                f32 rightLength;
                f32 leftLength;
                s32 rightBarred;
                s32 leftBarred;

                rightLength = fn_7F295BFC(self, kSideRight, &right);
                leftLength = fn_7F295BFC(self, kSideLeft, &left);
                if (rightLength < 650.0f || leftLength < 650.0f) {
                    rightBarred = fn_7F295DD0(self, kSideRight);
                    leftBarred = fn_7F295DD0(self, kSideLeft);
                    rightBarred |= fn_7F295C88(self, kSideRight, rightLength);
                    leftBarred |= fn_7F295C88(self, kSideLeft, leftLength);
                    if (lbl_80580B64->mFacedBox != NULL) {
                        rightBarred |= lbl_80580B64->mFacedBox->mFlags & kFacedBoxRight;
                        leftBarred |= lbl_80580B64->mFacedBox->mFlags & kFacedBoxLeft;
                    }
                    if (!rightBarred && !leftBarred) {
                        if (rightLength < leftLength) {
                            fn_7F295E98(self, &right, kSideRight, rightLength);
                            SnakeCornerReset(self);
                            SnakeBeginAct(self, fn_7F2A6CD4);
                        } else {
                            fn_7F295E98(self, &left, kSideLeft, leftLength);
                            SnakeCornerReset(self);
                            SnakeBeginAct(self, fn_7F2A6C94);
                        }
                        SnakeOwnSet(0x302);
                        return;
                    }
                    if (!rightBarred && rightLength < 650.0f) {
                        STEP_OUT(self, &right, kSideRight, rightLength, fn_7F2A6CD4);
                        return;
                    }
                    if (!leftBarred && leftLength < 650.0f) {
                        STEP_OUT(self, &left, kSideLeft, leftLength, fn_7F2A6C94);
                        return;
                    }
                }
                if (lbl_80580B64->mFacedBox != NULL) {
                    rightBarred = lbl_80580B64->mFacedBox->mFlags & kFacedBoxRight;
                    leftBarred = lbl_80580B64->mFacedBox->mFlags & kFacedBoxLeft;
                } else {
                    rightBarred = leftBarred = 0;
                }
                if (!rightBarred && !fn_7F295C88(self, kSideRight, 450.0f) && !fn_7F295DD0(self, kSideRight)) {
                    STEP_OUT(self, &right, kSideRight, 0.0f, fn_7F2A6CD4);
                    return;
                }
                if (!leftBarred && !fn_7F295C88(self, kSideLeft, 450.0f) && !fn_7F295DD0(self, kSideLeft)) {
                    STEP_OUT(self, &left, kSideLeft, 0.0f, fn_7F2A6C94);
                    return;
                }
            }
        }
        switch (lbl_80580B64->x3fc_) {
            case kWallNone:
                if (!box && ++self->xa70_ >= 4 && fn_7F2BBB3C()) {
                    SnakeLeanReset(self);
                    SnakeBeginAct(self, SnakeSquatAct);
                }
                break;
            case kWallHere:
                if (box || CROSS(self)) {
                    if (!fn_7F296D0C(self)) {
                        SnakeBeginUpperAct(self, NULL);
                        SnakeBeginAct(self, SnakeLeanAct);
                    }
                } else if (!box) {
                    fn_7F29B20C(self);
                }
                break;
            case 1:
                break;
            case kWallRight:
                if (box || CROSS(self)) {
                    if (!fn_7F296D0C(self)) {
                        SnakeBeginAct(self, SnakeLeanAct);
                    }
                } else if (fn_7F295CC8(self, kSideRight, 450.0f, 200.0f)) {
                    SnakeBeginAct(self, fn_7F2A3A28);
                } else if (!box) {
                    fn_7F29B20C(self);
                }
                break;
            case kWallLeft:
                if (box || CROSS(self)) {
                    if (!fn_7F296D0C(self)) {
                        SnakeBeginAct(self, SnakeLeanAct);
                    }
                } else if (fn_7F295CC8(self, kSideLeft, 450.0f, 200.0f)) {
                    SnakeBeginAct(self, fn_7F2A3E08);
                } else if (!box) {
                    fn_7F29B20C(self);
                }
                break;
        }
    }
    found = fn_7F2972BC(self, &self->mControl.mRotation, 440.0f, 440.0f, 500.0f);
    if (found & 1) {
        SnakeOwnSet(0x2040000);
        EaseFAllBy4(&self->mControl.mStep, &self->mSidePushes[1], 3);
    } else if (found & 2) {
        SnakeOwnSet(0x2040000);
        EaseFAllBy4(&self->mControl.mStep, &self->mSidePushes[0], 3);
    }
    LAY_C4(self, box);
}

/* He goes along the wall: to the right, */
void fn_7F2A323C(SnakeActor* self, s32 time) {
    s32 box;
    s32 found;

    SnakeSharedSet(0x180000000000LL);
    if ((box = SnakeInMapBox(self, 0x47BFE3)) != 0) {
        fn_7F2947A4(self);
    }
    if (time == 0) {
        SnakeSetMotion(self, lbl_80580B64->mMotions[kMotionGoesRight], 0, 6);
        self->mActName = 0x697227;
    }
    if (!box) {
        fn_7F2969B0(self);
    }
    if (!box && (CROSS(self) || fn_7F296D0C(self)) && !fn_7F03C214(&self->mControl, 0xD1F5E4)) {
        SnakeBeginUpperAct(self, NULL);
        SnakeBeginAct(self, SnakeLeanSquatAct);
        return;
    }
    if (!box && SnakeSharedHas(0x400000000000LL)) {
        SnakeLeanReset(self);
        SnakeBeginAct(self, SnakeStandAct);
        return;
    }
    fn_7F294660(self);
    fn_7F294740(self);
    lbl_80580B08[0] = (lbl_80580B64->mLeanYaw - 0x400) & 0xFFF;
    if (SnakeSharedHas(kStatusEyes)) {
        self->xb50_ = DIRECTIONS(self);
        SnakeBeginAct(self, SnakeLeanAct);
    } else {
        if (!box && SnakeSharedHas(kStatusCorner)) {
            if (fn_7F293974(self, 0)) {
                SnakeBeginAct(self, fn_7F2A5FD0);
                return;
            }
            if (fn_7F293974(self, 1)) {
                SnakeBeginAct(self, fn_7F2A600C);
                return;
            }
        }
        if (!fn_7F295CC8(self, kSideRight, 450.0f, 650.0f)) {
            SnakeBeginAct(self, SnakeLeanAct);
            return;
        }
        switch (lbl_80580B64->x3fc_) {
            case kWallNone:
                if (!box && ++self->xa70_ >= 4) {
                    if (fn_7F2BBB3C()) {
                        SnakeLeanReset(self);
                        SnakeBeginAct(self, SnakeStandAct);
                    } else {
                        self->xb50_ = DIRECTIONS(self);
                        SnakeBeginAct(self, SnakeLeanAct);
                    }
                }
                break;
            case kWallHere:
                self->xb50_ = DIRECTIONS(self);
                SnakeBeginAct(self, SnakeLeanAct);
                break;
            case kWallLeft:
                SnakeBeginAct(self, fn_7F2A3634);
                break;
            case 1:
            default:
                if (!box) {
                    fn_7F29B20C(self);
                }
                break;
        }
    }
    found = fn_7F2972BC(self, &self->mControl.mRotation, 440.0f, 440.0f, 750.0f);
    if (found & 1) {
        SnakeOwnSet(0x2040000);
        PSVEC4Add(&self->mControl.mStep, &self->mSidePushes[1], &self->mControl.mStep);
        fn_7F296FF4(self, &self->mSidePushes[1]);
    }
    LAY_C4(self, box);
}

/* to the left, */
void fn_7F2A3634(SnakeActor* self, s32 time) {
    s32 box;
    s32 found;

    SnakeSharedSet(0x180000000000LL);
    if ((box = SnakeInMapBox(self, 0x47BFE3)) != 0) {
        fn_7F2947A4(self);
    }
    if (time == 0) {
        SnakeSetMotion(self, lbl_80580B64->mMotions[kMotionGoesLeft], 0, 6);
        self->mActName = 0x9047E1;
    }
    if (!box) {
        fn_7F2969B0(self);
    }
    if (!box && SnakeSharedHas(0x400000000000LL)) {
        SnakeLeanReset(self);
        SnakeBeginAct(self, SnakeStandAct);
        return;
    }
    if (!box && (CROSS(self) || fn_7F296D0C(self)) && !fn_7F03C214(&self->mControl, 0xD1F5E4)) {
        SnakeBeginUpperAct(self, NULL);
        SnakeBeginAct(self, SnakeLeanSquatAct);
        return;
    }
    fn_7F294660(self);
    fn_7F294740(self);
    lbl_80580B08[0] = (lbl_80580B64->mLeanYaw + 0x400) & 0xFFF;
    if (SnakeSharedHas(kStatusEyes)) {
        self->xb50_ = DIRECTIONS(self);
        SnakeBeginAct(self, SnakeLeanAct);
    } else {
        if (!box && SnakeSharedHas(kStatusCorner)) {
            if (fn_7F293974(self, 0)) {
                SnakeBeginAct(self, fn_7F2A5FD0);
                return;
            }
            if (fn_7F293974(self, 1)) {
                SnakeBeginAct(self, fn_7F2A600C);
                return;
            }
        }
        if (!fn_7F295CC8(self, kSideLeft, 450.0f, 650.0f)) {
            SnakeBeginAct(self, SnakeLeanAct);
            return;
        }
        switch (lbl_80580B64->x3fc_) {
            case kWallNone:
                if (!box && ++self->xa70_ >= 4) {
                    if (fn_7F2BBB3C()) {
                        SnakeLeanReset(self);
                        SnakeBeginAct(self, SnakeStandAct);
                    } else {
                        self->xb50_ = DIRECTIONS(self);
                        SnakeBeginAct(self, SnakeLeanAct);
                    }
                }
                break;
            case kWallHere:
                self->xb50_ = DIRECTIONS(self);
                SnakeBeginAct(self, SnakeLeanAct);
                break;
            case kWallRight:
                SnakeBeginAct(self, fn_7F2A323C);
                break;
            case 1:
            case kWallLeft:
            default:
                if (!box) {
                    fn_7F29B20C(self);
                }
                break;
        }
    }
    found = fn_7F2972BC(self, &self->mControl.mRotation, 440.0f, 440.0f, 750.0f);
    if (found & 2) {
        SnakeOwnSet(0x2040000);
        PSVEC4Add(&self->mControl.mStep, &self->mSidePushes[0], &self->mControl.mStep);
        fn_7F296FF4(self, &self->mSidePushes[0]);
    }
    LAY_C4(self, box);
}

/* and the same squatting: to the right, */
void fn_7F2A3A28(SnakeActor* self, s32 time) {
    s32 box;
    s32 found;

    SnakeSharedSet(0x180000000000LL);
    if ((box = SnakeInMapBox(self, 0x47BFE3)) != 0) {
        fn_7F2947A4(self);
    }
    if (time == 0) {
        SnakeSetMotion(self, lbl_80580B64->mMotions[kMotionSquatsRight], 0, 6);
        self->mActName = 0xD0AA26;
    }
    if (!box) {
        fn_7F2969B0(self);
    }
    if (!box && SnakeSharedHas(0x400000000000LL)) {
        SnakeLeanReset(self);
        SnakeBeginAct(self, SnakeStandAct);
        return;
    }
    if ((box || CROSS(self)) && !fn_7F296D0C(self)) {
        SnakeBeginUpperAct(self, NULL);
        SnakeBeginAct(self, SnakeLeanAct);
        return;
    }
    fn_7F294660(self);
    fn_7F294740(self);
    lbl_80580B08[0] = (lbl_80580B64->mLeanYaw - 0x400) & 0xFFF;
    if (SnakeSharedHas(kStatusEyes)) {
        self->xb50_ = DIRECTIONS(self);
        SnakeBeginAct(self, SnakeLeanSquatAct);
    } else {
        if (!box && SnakeSharedHas(kStatusCorner)) {
            if (fn_7F293974(self, 0)) {
                SnakeBeginAct(self, fn_7F2A604C);
                return;
            }
            if (fn_7F293974(self, 1)) {
                SnakeBeginAct(self, fn_7F2A608C);
                return;
            }
        }
        if (!fn_7F295CC8(self, kSideRight, 450.0f, 200.0f)) {
            SnakeBeginAct(self, SnakeLeanSquatAct);
            return;
        }
        switch (lbl_80580B64->x3fc_) {
            case kWallNone:
                if (!box && ++self->xa70_ >= 4) {
                    if (fn_7F2BBB3C()) {
                        SnakeLeanReset(self);
                        SnakeBeginAct(self, SnakeSquatAct);
                    } else {
                        self->xb50_ = DIRECTIONS(self);
                        SnakeBeginAct(self, SnakeLeanSquatAct);
                    }
                }
                break;
            case kWallHere:
                self->xb50_ = DIRECTIONS(self);
                SnakeBeginAct(self, SnakeLeanSquatAct);
                break;
            case kWallLeft:
                SnakeBeginAct(self, fn_7F2A3E08);
                break;
            default:
                if (!box) {
                    fn_7F29B20C(self);
                }
                break;
        }
    }
    found = fn_7F2972BC(self, &self->mControl.mRotation, 440.0f, 440.0f, 750.0f);
    if (found & 1) {
        SnakeOwnSet(0x2040000);
        PSVEC4Add(&self->mControl.mStep, &self->mSidePushes[1], &self->mControl.mStep);
        fn_7F296FF4(self, &self->mSidePushes[1]);
    }
    LAY_C4(self, box);
}

/* and to the left. */
void fn_7F2A3E08(SnakeActor* self, s32 time) {
    s32 box;
    s32 found;

    SnakeSharedSet(0x180000000000LL);
    if ((box = SnakeInMapBox(self, 0x47BFE3)) != 0) {
        fn_7F2947A4(self);
    }
    if (time == 0) {
        SnakeSetMotion(self, lbl_80580B64->mMotions[kMotionSquatsLeft], 0, 6);
        self->mActName = 0x7747CE;
    }
    if (!box) {
        fn_7F2969B0(self);
    }
    if (!box && SnakeSharedHas(0x400000000000LL)) {
        SnakeLeanReset(self);
        SnakeBeginAct(self, SnakeStandAct);
        return;
    }
    if ((box || CROSS(self)) && !fn_7F296D0C(self)) {
        SnakeBeginUpperAct(self, NULL);
        SnakeBeginAct(self, SnakeLeanAct);
        return;
    }
    fn_7F294660(self);
    fn_7F294740(self);
    lbl_80580B08[0] = (lbl_80580B64->mLeanYaw + 0x400) & 0xFFF;
    if (SnakeSharedHas(kStatusEyes)) {
        self->xb50_ = DIRECTIONS(self);
        SnakeBeginAct(self, SnakeLeanSquatAct);
    } else {
        if (!box && SnakeSharedHas(kStatusCorner)) {
            if (fn_7F293974(self, 0)) {
                SnakeBeginAct(self, fn_7F2A604C);
                return;
            }
            if (fn_7F293974(self, 1)) {
                SnakeBeginAct(self, fn_7F2A608C);
                return;
            }
        }
        if (!fn_7F295CC8(self, kSideLeft, 450.0f, 200.0f)) {
            SnakeBeginAct(self, SnakeLeanSquatAct);
            return;
        }
        switch (lbl_80580B64->x3fc_) {
            case kWallNone:
                if (!box && ++self->xa70_ >= 4) {
                    if (fn_7F2BBB3C()) {
                        SnakeLeanReset(self);
                        SnakeBeginAct(self, SnakeSquatAct);
                    } else {
                        self->xb50_ = DIRECTIONS(self);
                        SnakeBeginAct(self, SnakeLeanSquatAct);
                    }
                }
                break;
            case kWallHere:
                self->xb50_ = DIRECTIONS(self);
                SnakeBeginAct(self, SnakeLeanSquatAct);
                break;
            case kWallRight:
                SnakeBeginAct(self, fn_7F2A3A28);
                break;
            case 1:
            case kWallLeft:
            default:
                if (!box) {
                    fn_7F29B20C(self);
                }
                break;
        }
    }
    found = fn_7F2972BC(self, &self->mControl.mRotation, 440.0f, 440.0f, 750.0f);
    if (found & 2) {
        SnakeOwnSet(0x2040000);
        PSVEC4Add(&self->mControl.mStep, &self->mSidePushes[0], &self->mControl.mStep);
        fn_7F296FF4(self, &self->mSidePushes[0]);
    }
    LAY_C4(self, box);
}
