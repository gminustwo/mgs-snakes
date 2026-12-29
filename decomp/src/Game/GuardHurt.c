#include "Game/Guard.h"
#include "Engine/Actor.h"
#include "Engine/GameState.h"
#include "Engine/System.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Effects.h"
#include "Game/GameTask.h"
#include "Game/Items.h"
#include "Game/PadVibration.h"
#include "Game/Situation.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"
#include "Game/StormTools.h"
#include "Game/Watcher.h"
#include "Runtime/Stdio.h"
#include "Sdk/MTX.h"

/* The end of the file that Game/GuardActs.c begins: how a guard walks, what hits him, and how he staggers, falls, hangs over an edge (a
 * guess) and gets up. What the motions show is mostly unknown: they are numbers here. */


/* What a hit in one place of the body does. */
typedef struct HitPlace {
    s32 mMotion;                    /* 0x0 */
    u8 mPart;                       /* 0x4  of the body */
    u8 x5_;                         /* 0x5  goes to mLies */
    u8 x6_[2];
} HitPlace;
CHECK_SIZEOF(HitPlace, 8);

typedef struct HitPlaces {
    s32 mCounts[5];                 /* 0x00 */
    HitPlace* mLists[5];            /* 0x14  for the boxes of GuardHits, the last one: how he falls */
} HitPlaces;

/* The body's parts: 12 the head, 2 the chest, 4, 5 and 8, 9 the arms, 13, 14 and 17, 18 the legs (guesses). */
static HitPlace sNoPlaces[] = {{0, 0, 0}, {0, 12, 0}, {0, 12, 0}};
static HitPlace sTrunkPlaces[] = {{0xAA, 12, 0}, {0xAB, 2, 0}, {0xAE, 0, 0}};
static HitPlace sLimbPlaces[] = {{0xC4, 4, 0}, {0xC4, 5, 0}, {0xAF, 8, 0}, {0xAF, 9, 0}, {0xC5, 13, 0}, {0xC5, 14, 0}, {0xB0, 17, 0},
                                 {0xB0, 18, 0}};
static HitPlace sBeltPlaces[] = {{0x71, 2, 0}};
static HitPlace sFalls[] = {{0xA8, 2, 1}, {0xA9, 2, 1}, {0xAB, 2, 0}, {0xAC, 2, 0}, {0xAD, 2, 0}};
static HitPlaces sHitPlaces = {{3, 3, 8, 1, 5}, {sNoPlaces, sTrunkPlaces, sLimbPlaces, sBeltPlaces, sFalls}};


enum {                              /* some of mMotion */
    kMotionThrown = 0x90,
    kMotionThrownBack = 0x8F,       /* he is turned round for it */
    kMotionRolls = 0x9F,
    kMotionRollsAgain,              /* by turns down the slope */
    kMotionPushedBack = 0xA4,
    kMotionPushed
};

#define ALL_BONES 0xFFFFFF
#define BULLET_KINDS 0x800000004801CLL
#define MOTION_ENDED(acts) ((acts)->mBody->mMotion->mLayers->mFlags & 4)
#define HEIGHT(acts) ((acts)->mControl->mPosition.y - (acts)->mControl->mGround)

/* One of four voices says something. */
#define SAY(acts, sound) SoundPlayAt((acts)->mFiles->mVoice % 4 + (sound), &(acts)->mControl->mPosition, 1)

/* Walks where he wants to, xf46_ says how. */
void fn_7F0EDCA4(GuardActs* acts, s32 time) {
    Control* control = acts->mControl;
    s32 motion, yaw;
    f32 speed;

    fn_7F0E9B10(acts, 3);
    fn_7F0EAC2C(acts);
    speed = 0.0f;
    fn_7F12A96C(acts->mControl);
    switch (acts->xf46_) {
    case 0:
        motion = fn_7F0EAC2C(acts);
        speed = (s32)fn_7F1738A4(acts->mBody->mMotion);
        if (acts->xf0c_ & 4) {
            speed -= 12.5f;
        }
        if (acts->xf0c_ & 8) {
            speed -= 12.5f;
        }
        if (speed < 10.0f) {
            speed = 10.0f;
        }
        yaw = acts->mWantedYaw;
        acts->mControl->mTurn.z /= 2;
        break;
    case 7:
        motion = fn_7F0EAC34(acts);
        speed = 50.0f;
        if (acts->xf0c_ & 4) {
            speed -= 25.0f;
        }
        if (acts->xf0c_ & 8) {
            speed -= 25.0f;
        }
        yaw = acts->mWantedYaw;
        break;
    case 1:
        motion = 0x12;
        yaw = acts->mWantedYaw;
        acts->mControl->mTurn.z /= 2;
        break;
    case 5:
        motion = 0x65;
        yaw = acts->mWantedYaw;
        acts->mControl->mTurn.z /= 2;
        break;
    case 6:
        motion = 0x66;
        yaw = acts->mWantedYaw;
        acts->mControl->mTurn.z = 0;
        break;
    case 8:
        motion = 0x69;
        yaw = acts->mWantedYaw;
        break;
    case 2:
        motion = 0x67;
        yaw = (acts->mWantedYaw - 0x400) & 0xFFF;
        acts->mControl->mTurn.z = 0;
        break;
    case 3:
        motion = 0x68;
        yaw = (acts->mWantedYaw + 0x400) & 0xFFF;
        acts->mControl->mTurn.z = 0;
        break;
    case 4:
        motion = 0x4D;
        yaw = (acts->mWantedYaw + 0x800) & 0xFFF;
        acts->mControl->mTurn.z = 0;
        break;
    case 11:
        motion = 0x34;
        yaw = acts->mWantedYaw;
        break;
    case 12:
        motion = 0x36;
        yaw = acts->mWantedYaw;
        break;
    case 13:
        motion = 0x35;
        yaw = acts->mWantedYaw;
        break;
    case 14:
        motion = 0x37;
        yaw = acts->mWantedYaw;
        break;
    case 9:
        motion = 0x3E;
        yaw = acts->mWantedYaw;
        speed = 60.0f;
        break;
    case 10:
        motion = 0xEE;
        yaw = acts->mWantedYaw;
        acts->mControl->mTurn.z /= 2;
        break;
    default:
        motion = fn_7F0EAC2C(acts);
        speed = 50.0f;
        yaw = acts->mWantedYaw;
        acts->mControl->mTurn.z /= 2;
        break;
    }
    if (acts->xf46_ == 2 || acts->xf46_ == 3 || acts->xf46_ == 4) {
        fn_7F0EB7BC(acts, 0, motion, 0, ALL_BONES, 60, 2);
    } else {
        fn_7F0EB7BC(acts, 0, motion, 0, ALL_BONES, 60, 2);
    }
    fn_7F0EBA50(acts);
    if (acts->mCheck(acts)) {
        acts->mControl->mTurn.z = 0;
        return;
    }
    if (acts->mObey(acts)) {
        acts->mControl->mTurn.z = 0;
        return;
    }
    if (acts->mWantedYaw < 0) {
        GuardSetFunc(acts, fn_7F0EE09C);
        acts->mControl->mTurn.z = 0;
        return;
    }
    control->mTurn.y = yaw;
    if (speed != 0.0f) {
        acts->mBody->mFlags |= 1;
        control->mStep.x = speed * fn_7F174330(acts->mWantedYaw);
        control->mStep.z = speed * fn_7F17438C(acts->mWantedYaw);
    }
}

/* Stands. */
void fn_7F0EE09C(GuardActs* acts, s32 time) {
    fn_7F0E9B10(acts, 1);
    fn_7F0E9B10(acts, 0x1000000000000000LL);
    if ((acts->xf0c_ & 0xC) == 0xC) {
        fn_7F0E9B10(acts, 0x80000);
    }
    if (acts->x1128_ < 0) {
        if (time == 0) {
            s32 motion = fn_7F0EAC14(acts);

            fn_7F0EB7BC(acts, 0, motion, 0, ALL_BONES, 40, 1);
        }
        if (acts->mCheck(acts)) {
            return;
        }
        if (acts->mObey(acts)) {
            return;
        }
        if (acts->mWantedYaw >= 0) {
            fn_7F0EB7E8(acts, time);
        }
    }
}

/* Flinches from a hit. */
void fn_7F0EE190(GuardActs* acts, s32 time) {
    s32 sound;
    s32 yaw;
    Vec4 at;

    fn_7F0E9B10(acts, 0x1009);
    fn_7F0E9B2C(acts, 0x800);
    if (acts->mFlagsBefore & 0x80000) {
        fn_7F0E9B10(acts, 0x80000);
    }
    acts->mControl->mStep = lbl_7F493220;
    if (time == 0) {
        if (acts->mMotion == 0xC5 && !(acts->xf0c_ & 8)) {
            acts->xf0c_ &= ~4;
        } else if (acts->mMotion == 0xB0 && !(acts->xf0c_ & 4)) {
            acts->xf0c_ &= ~8;
        }
        fn_7F0EB7BC(acts, 0, acts->mMotion, 0, ALL_BONES, 40, 3);
        switch (acts->mMotion) {
        case 0xC4:
            acts->xf0c_ |= 1;
            fn_7F0EA920(acts, 0);
            fn_7F2D8350(acts->mScars, acts->mHitPart, &acts->mHitTarget->x80_, 90.0f);
            break;
        case 0xAF:
            acts->xf0c_ |= 2;
            fn_7F0EA920(acts, 0);
            fn_7F2D8350(acts->mScars, acts->mHitPart, &acts->mHitTarget->x80_, 90.0f);
            break;
        case 0xC5:
            acts->xf0c_ |= 4;
            fn_7F0EA920(acts, 0);
            fn_7F2D8350(acts->mScars, acts->mHitPart, &acts->mHitTarget->x80_, 90.0f);
            break;
        case 0xB0:
            acts->xf0c_ |= 8;
            fn_7F0EA920(acts, 0);
            fn_7F2D8350(acts->mScars, acts->mHitPart, &acts->mHitTarget->x80_, 90.0f);
            break;
        case 0x88:
        case 0x89:
        case 0xEF:
            MatrixReadPlace(&acts->mBody->mObject->mParts[12].mMatrix, &at);
            break;
        }
        acts->mFace->mStars = 3;
        sound = acts->mFiles->mVoice % 4 + 0x100;
        if (acts->xf0a_ != 15 && acts->mMotion != 0x89) {
            sound = fn_7F173B30(4) + 0x100;
        }
        SoundPlayAt(sound, &acts->mControl->mPosition, 1);
        NoiseMake(8, &acts->mControl->mPosition, acts->mControl->mMapBit);
    }
    switch (acts->mMotion) {
    case 0x88:
    case 0x89:
    case 0xEF:
        if (time < 14) {
            fn_7F0E9B10(acts, 0x1000000000LL);
        }
        if (time < 4) {
            yaw = VecYaw(&acts->mHitTarget->mDamage->x00_) + 0x800;
            acts->mBody->mFlags |= 1;
            acts->mControl->mStep.x = 64.0f * fn_7F174330(yaw);
            acts->mControl->mStep.z = 64.0f * fn_7F17438C(yaw);
        }
        break;
    }
    if (acts->mCheck(acts)) {
        acts->mFace->mStars = 1;
        return;
    }
    if (MOTION_ENDED(acts)) {
        if (acts->mFaint < 0) {
            acts->mMotion = 0x99;
            acts->mLies = 1;
            GuardSetFunc(acts, fn_7F0EE8C0);
        } else {
            acts->xf44_ = 1;
            acts->mFace->mStars = 1;
            acts->mMotion = 0;
            GuardSetFunc(acts, fn_7F0EE09C);
        }
    }
}

/* Is thrown down. */
void fn_7F0EE5A8(GuardActs* acts, s32 time) {
    fn_7F0E9B10(acts, 0x81C0C);
    fn_7F0E9B2C(acts, 0x400);
    if (time < 30) {
        fn_7F0E9B2C(acts, 0x800);
    }
    if (HEIGHT(acts) < 500.0f) {
        fn_7F0EA3D0(acts);
    }
    if (HEIGHT(acts) < 500.0f) {
        fn_7F0E9B10(acts, 0x8000);
        fn_7F0E9B2C(acts, 0x1000);
        fn_7F0E9CAC(acts);
    }
    if (time == 0) {
        fn_7F0EAC64(acts, 0, acts->mMotion, 0, ALL_BONES, 40);
        acts->mControl->mTurn.y = VecYaw(&acts->mHitTarget->mDamage->x00_);
        if (acts->mMotion == 0x7E || acts->mMotion == 0x8F || acts->mMotion == 0x80) {
            acts->mControl->mTurn.y += 0x800;
            acts->mControl->mRotation.y = acts->mControl->mTurn.y;
        }
        if (time < 30) {
            fn_7F0E9B10(acts, 0x40000000000000LL);
        }
        acts->mFace->mStars = 3;
        if (acts->mMotion == 0x8F || acts->mMotion == 0x90) {
            fn_7F0EAAB4(acts);
        }
        if (acts->mLife > 0) {
            SAY(acts, 0x104);
        } else {
            SAY(acts, 0x10C);
        }
        NoiseMake(8, &acts->mControl->mPosition, acts->mControl->mMapBit);
    }
    switch (acts->mMotion) {
    case 0x80:
        if (time < 14) {
            fn_7F0E9B10(acts, 0x1000000000LL);
        }
        if (time > 10 && time < 30) {
            fn_7F0EF7B0(acts, 1);
        }
        break;
    }
    if (fn_7F0EA478(acts)) {
        GuardSetFunc(acts, fn_7F0EEE64);
        return;
    }
    if (time < 15 && fn_7F0EA5CC(acts)) {
        GuardSetFunc(acts, fn_7F0EF3E8);
        return;
    }
    if (fn_7F0EA7A0(acts)) {
        acts->mLife = 0;
        GuardSetFunc(acts, fn_7F0EC524);
    }
    if (MOTION_ENDED(acts)) {
        GuardSetFunc(acts, fn_7F0EBAE4);
        if (acts->mFaint <= 0) {
            SAY(acts, 0x120);
        }
    }
}

/* Falls. */
void fn_7F0EE8C0(GuardActs* acts, s32 time) {
    s32 yaw;
    f32 height;

    fn_7F0E9B10(acts, 0x8140C);
    fn_7F0E9B2C(acts, 0x400);
    fn_7F0E9B10(acts, 0x800);
    if (time < 30) {
        fn_7F0E9B2C(acts, 0x800);
    }
    height = HEIGHT(acts);
    if (height < 500.0f) {
        fn_7F0EA3D0(acts);
        fn_7F0E9B2C(acts, 0x1000);
        fn_7F0E9CAC(acts);
    } else if (acts->mMotion == 0xAA && height > 800.0f && acts->mLife <= 0 && fn_7F0E9E38(acts)) {
        GuardSetFunc(acts, fn_7F0EF0AC);
        return;
    }
    if (fn_7F0EA478(acts)) {
        GuardSetFunc(acts, fn_7F0EEE64);
        return;
    }
    if (fn_7F0EA63C(acts)) {
        GuardSetFunc(acts, fn_7F0EEF88);
        return;
    }
    if (fn_7F0EA7A0(acts)) {
        acts->mLife = 0;
        GuardSetFunc(acts, fn_7F0EC524);
        return;
    }
    if (time == 0) {
        if (acts->mMotion == 0x7D || acts->mMotion == 0xB1) {
            fn_7F0EAC3C(acts, 0, acts->mMotion, 0, ALL_BONES, 40);
        } else {
            fn_7F0EB7BC(acts, 0, acts->mMotion, 0, ALL_BONES, 40, 3);
        }
        acts->mFace->mStars = 3;
        switch (acts->mMotion) {
        case 0x73:
            acts->mHeldTime = 30;
            break;
        case 0x72:
            acts->mHeldTime = 160;
            break;
        }
        if (acts->mLife > 0) {
            SAY(acts, 0x114);
        } else {
            SAY(acts, 0x10C);
        }
    }
    if (HEIGHT(acts) < 500.0f) {
        fn_7F0E9B10(acts, 0x8000);
    }
    switch (acts->mMotion) {
    case 0x73:
        if (time > 10) {
            yaw = fn_7F173BCC(acts->mControl, acts->mControl->mTurn.y);
            if (yaw > 0) {
                acts->mControl->mTurn.y = yaw;
            }
        }
        break;
    case 0x72:
        if (time > 100) {
            yaw = fn_7F173BCC(acts->mControl, acts->mControl->mTurn.y);
            if (yaw > 0) {
                acts->mControl->mTurn.y = yaw;
            }
        }
        break;
    }
    if (MOTION_ENDED(acts)) {
        GuardSetFunc(acts, fn_7F0EBAE4);
        if (acts->mFaint <= 0) {
            SAY(acts, 0x120);
        }
    }
}

/* Falls through the air until he is on the ground. */
void fn_7F0EEC30(GuardActs* acts, s32 time) {
    fn_7F0E9B10(acts, 0x81C0C);
    fn_7F0E9B2C(acts, 0x40);
    fn_7F0E9B2C(acts, 0x400);
    if (time == 0) {
        if (acts->mLies == 1) {
            fn_7F0EAC64(acts, 0, 0x9B, 0, ALL_BONES, 0);
        } else {
            fn_7F0EAC64(acts, 0, 0x8B, 0, ALL_BONES, 0);
        }
        acts->mControl->mFlags |= 0x80;
        SAY(acts, 0x108);
    }
    if (time > 4) {
        fn_7F0EF7B0(acts, 2);
    }
    if (acts->mControl->mOnGround & 1) {
        GuardSetFunc(acts, fn_7F0EED54);
    }
}

/* Hits the ground and is dead. */
void fn_7F0EED54(GuardActs* acts, s32 time) {
    fn_7F0E9B10(acts, 0x81C0C);
    fn_7F0E9B2C(acts, 0x40);
    fn_7F0E9B2C(acts, 0x1000);
    if (time == 0) {
        fn_7F0E9CAC(acts);
        if (acts->mLies == 1) {
            fn_7F0EAC64(acts, 0, 0x9C, 0, ALL_BONES, 40);
        } else {
            fn_7F0EAC64(acts, 0, 0x8A, 0, ALL_BONES, 40);
        }
    }
    if (MOTION_ENDED(acts)) {
        if (acts->mLife > 0) {
            acts->mHitKind = 0x1000000000000000LL;
        }
        acts->mLife = 0;
        acts->xf44_ = 1;
        GuardSetFunc(acts, fn_7F0EBFC8);
    }
}

/* Goes over a railing (a guess): forward or back, */
void fn_7F0EEE64(GuardActs* acts, s32 time) {
    fn_7F0E9B10(acts, 0x881C0C);
    fn_7F0E9B10(acts, 0xC00000);
    fn_7F0E9B2C(acts, 0x40);
    if (time < 30) {
        fn_7F0E9B2C(acts, 0x800);
    }
    if (time == 0) {
        if (acts->mLies == 1) {
            fn_7F0EAC64(acts, 0, 0x9D, 0, ALL_BONES, 40);
        } else {
            fn_7F0EAC64(acts, 0, 0x8C, 0, ALL_BONES, 40);
        }
        acts->mControl->mStep.y = 0.0f;
        acts->mControl->mOnGround &= ~1;
        acts->mBody->mMotion->x5c_ = 0;
    }
    if (MOTION_ENDED(acts)) {
        GuardSetFunc(acts, fn_7F0EEC30);
    }
}

/* and over a low wall. */
void fn_7F0EEF88(GuardActs* acts, s32 time) {
    fn_7F0E9B10(acts, 0x881C0C);
    fn_7F0E9B10(acts, 0xC00000);
    fn_7F0E9B2C(acts, 0x40);
    if (time < 30) {
        fn_7F0E9B2C(acts, 0x800);
    }
    if (time == 0) {
        if (acts->mLies == 1) {
            fn_7F0EAC64(acts, 0, 0xA7, 0, ALL_BONES, 40);
        } else {
            fn_7F0EAC64(acts, 0, 0xA6, 0, ALL_BONES, 40);
        }
        acts->mControl->mStep.y = 0.0f;
        acts->mControl->mOnGround &= ~1;
        acts->mBody->mMotion->x5c_ = 0;
    }
    if (MOTION_ENDED(acts)) {
        GuardSetFunc(acts, fn_7F0EEC30);
    }
}

/* Tumbles down a slope or stairs (a guess): begins, */
void fn_7F0EF0AC(GuardActs* acts, s32 time) {
    fn_7F0E9B10(acts, 0x881C0C);
    if (time < 30) {
        fn_7F0E9B2C(acts, 0x800);
    }
    if (time == 0) {
        if (acts->mLies == 1) {
            fn_7F0EAC64(acts, 0, 0x9E, 0, ALL_BONES, 40);
        } else {
            fn_7F0EAC64(acts, 0, 0x9A, 0, ALL_BONES, 40);
            acts->mLies = 1;
        }
    }
    if (MOTION_ENDED(acts)) {
        GuardSetFunc(acts, fn_7F0EF18C);
    }
}

/* rolls on, */
void fn_7F0EF18C(GuardActs* acts, s32 time) {
    fn_7F0E9B10(acts, 0x81C0C);
    if (time == 0) {
        acts->mMotion = kMotionRolls;
        fn_7F0EAC64(acts, 0, acts->mMotion, 0, ALL_BONES, 0);
        acts->mLies = 1;
    }
    if (time > 6) {
        fn_7F0E9B2C(acts, 0x1000);
        fn_7F0E9CAC(acts);
    }
    if (MOTION_ENDED(acts)) {
        if (!fn_7F0E9E38(acts)) {
            GuardSetFunc(acts, fn_7F0EF2F4);
            return;
        }
        if (acts->mLies == 1) {
            acts->mMotion = acts->mMotion == kMotionRolls ? kMotionRollsAgain : kMotionRolls;
        }
        fn_7F0EAC64(acts, 0, acts->mMotion, 0, ALL_BONES, 0);
    }
    acts->mBody->mFlags |= 1;
    acts->mControl->mStep.x = 64.0f * fn_7F174330(acts->mControl->mTurn.y);
    acts->mControl->mStep.z = 64.0f * fn_7F17438C(acts->mControl->mTurn.y);
}

/* and lies at their end. */
void fn_7F0EF2F4(GuardActs* acts, s32 time) {
    fn_7F0E9B10(acts, 0x81C0C);
    if (time == 0) {
        if (acts->mLies == 1) {
            fn_7F0EAC64(acts, 0, 0xA1, 0, ALL_BONES, 40);
        } else {
            fn_7F0EAC64(acts, 0, 0x9C, 0, ALL_BONES, 40);
        }
    }
    fn_7F0EA3D0(acts);
    if (MOTION_ENDED(acts)) {
        if (acts->mLife > 0) {
            acts->mHitKind = 0;
        }
        acts->mLife = 0;
        acts->xf44_ = 1;
        GuardSetFunc(acts, fn_7F0EBFC8);
    }
}

/* Is thrown against a wall, */
void fn_7F0EF3E8(GuardActs* acts, s32 time) {
    fn_7F0E9B10(acts, 0x81C0C);
    fn_7F0E9B2C(acts, 0x800);
    if (time > 2) {
        fn_7F0E9B2C(acts, 0x1000);
        fn_7F0E9CAC(acts);
    }
    if (time == 0) {
        fn_7F0EAC64(acts, 0, 0x83, 0, ALL_BONES, 40);
        acts->mBody->mMotion->x5c_ = 0;
    }
    if (fn_7F0EA7A0(acts)) {
        acts->mLife = 0;
    }
    if (MOTION_ENDED(acts)) {
        GuardSetFunc(acts, fn_7F0EF4C8);
    }
}

/* and sinks down on it. */
void fn_7F0EF4C8(GuardActs* acts, s32 time) {
    fn_7F0E9B10(acts, 0x81C0C);
    if (time < 30) {
        fn_7F0E9B2C(acts, 0x800);
    }
    if (time == 0) {
        fn_7F0EAC3C(acts, 0, 0x81, 0, ALL_BONES, 40);
    }
    if (fn_7F0EA7A0(acts)) {
        acts->mLife = 0;
        GuardSetFunc(acts, fn_7F0EC524);
        return;
    }
    if (MOTION_ENDED(acts)) {
        acts->mLies = 2;
        GuardSetFunc(acts, fn_7F0EBAE4);
        if (acts->mFaint <= 0) {
            SAY(acts, 0x120);
        }
    }
}

/* Is pushed aside. */
void fn_7F0EF5D8(GuardActs* acts, s32 time) {
    s32 yaw;

    fn_7F0E9B10(acts, 0x1009);
    if (time < 12) {
        fn_7F0E9B10(acts, 0x200000000000LL);
    }
    fn_7F0E9B2C(acts, 0x800);
    if (time == 0) {
        fn_7F0EB7BC(acts, 0, acts->mMotion, 0, ALL_BONES, 40, 3);
        acts->mFace->mStars = 3;
        SAY(acts, 0x100);
        NoiseMake(8, &acts->mControl->mPosition, acts->mControl->mMapBit);
    }
    if (acts->mCheck(acts)) {
        acts->mFace->mStars = 1;
        return;
    }
    if (MOTION_ENDED(acts)) {
        acts->xf44_ = 1;
        acts->mFace->mStars = 1;
        acts->mMotion = 0;
        GuardSetFunc(acts, fn_7F0EE09C);
        return;
    }
    if (time < 4) {
        yaw = fn_7F17427C(&acts->mControl->mPosition, &acts->mHitTarget->x80_) + 0x100;
        acts->mBody->mFlags |= 1;
        acts->mControl->mStep.x = 64.0f * fn_7F174330(yaw);
        acts->mControl->mStep.z = 64.0f * fn_7F17438C(yaw);
    }
}

/* His box gets another size. */
void fn_7F0EF780(Target* target, s32 size) {
    TargetSetSize(target, &lbl_7F479B28[size]);
}

static Vec4 sBlowPlace = {0.0f, 200.0f, 0.0f, 0.0f};
static Vec4 sBlowWay = {0.0f, 200.0f, 600.0f, 0.0f};
static Vec4 sBlowSize = {300.0f, 300.0f, 300.0f, 0.0f};

/* His own body hits others for this frame. 0: a kick or the like (a guess), 1: he is thrown, 2: he falls. */
s32 fn_7F0EF7B0(GuardActs* acts, s32 what) {
    Target* target = &acts->mBlow;
    TargetDamage* damage = &acts->mBlowDamage;
    Vec4* offset = &lbl_7F493220;
    Vec4* size = &sBlowSize;
    Vec4* way = &lbl_7F493220;
    s32 part = 0;
    s32 flags = kTargetAttacks;
    u64 kind = 0x1000000000000000LL;
    Vec4 push;

    if (what == 0) {
        flags |= kTargetOnce | kTargetHasParts;
        way = &sBlowWay;
        part = 20;
        kind |= 0x1000000000000LL;
    } else if (what == 1) {
        kind |= 0x200000000LL;
        offset = &sBlowPlace;
    } else if (what == 2) {
        offset = &sBlowPlace;
        kind |= 0x1000000000000LL;
    }
    TargetInit(target, flags, 0, 2, size, offset);
    TargetSetKind(target, kind);
    TargetSetMatrixPlace(target, &acts->mBody->mObject->mParts[part].mMatrix, gCurrentMap);
    TransformMake(&acts->mControl->mPosition, &acts->mControl->mRotation);
    TransformDirections(way, &push, 1);
    TargetSetDamage(target, damage, 0, 255, 0, 0, &push);
    TargetAdd(target);
    return 0;
}

/* The TargetFunc of his boxes: something hit one. */
void fn_7F0EF90C(Target* attack, Target* target, void* data) {
    GuardHits* hits = data;

    if ((target->mHit & 1) && (attack->mFlags & 1)) {
        target->mDamage->x00_ = lbl_7F493220;
        TargetHurt(attack, target);
        hits->mHitFrom = attack->mPosition;
        if (gPlayStopWait != 0 && target->mDamage->mLife <= 0) {
            target->mDamage->mLife = 1;
        }
    }
}

/* and of the box that notices a touch. */
void fn_7F0EF9E8(Target* attack, Target* target, void* data) {
    if ((target->mHit & 0x80) && (attack->mFlags & 0x80)) {
        target->x80_ = attack->mPosition;
    }
}

/* What a hit in one of his parts does: head, chest and hips, then arms and legs, then the box around the middle (guesses).
 * 1: he does something else now. */
s32 fn_7F0EFA40(GuardActs* acts) {
    Body* body = acts->mBody;
    Control* control = acts->mControl;
    GuardHits* hits = &acts->mHits;
    s32 n;
    Target* target;
    u64 kind;
    HitPlace* place;

    target = acts->mTargets2;
    place = sHitPlaces.mLists[1];
    n = fn_7F0E99F4(target, 3);
    if (n >= 0) {
        target += n;
        place += n;
        kind = target->mKind;
        hits->mHitTarget = target;
        hits->mHitKind = kind;
        hits->mHitPart = place->mPart;
        target->mKind = 0;
        target->mHit = 0;
        if (kind & 2) {
            hits->mWake -= 3000;
            hits->xf12_[5]++;
            fn_7F12BFFC(body, hits->mHitPart, &target->x80_);
            acts->mJerk = 6;
            acts->mFlags |= 0x800000800LL;
            SoundPlayAt(0x86, &control->mPosition, 1);
            return 0;
        } else if (kind & 0x80000000000LL) {
            acts->mFlags |= 0x8000000800LL;
            acts->mJerk = 6;
            return 0;
        } else if (kind & 0x10000000000000LL) {
            GuardSetFunc(acts, fn_7F0ED980);
        } else if (kind & 0x10000000000LL) {
            if (n == 2) {
                hits->mFaint -= 100;
                acts->mLies = 0;
                acts->mMotion = 0xAE;
                GuardSetFunc(acts, fn_7F0EE8C0);
                if (gWeaponFlags[SnakeStance()] & 0x30000) {
                    SoundPlayAt(0x88, &control->mPosition, 1);
                    NewPadVibrationTimed(0xE85AE5, 0);
                } else {
                    SoundPlayAt(0x34, &control->mPosition, 1);
                    NewPadVibrationTimed(0xE85AE4, 0);
                }
            } else {
                if (gWeaponFlags[SnakeStance()] & 0x30000) {
                    SoundPlayAt(0x88, &control->mPosition, 1);
                    NewPadVibrationTimed(0xE85AE4, 0);
                    hits->mFaint -= 100;
                } else if (gWeaponFlags[SnakeStance()] & 0x40000) {
                    SoundPlayAt(0x88, &control->mPosition, 1);
                    NewPadVibrationTimed(0xE85AE5, 0);
                    hits->mFaint -= 100;
                } else {
                    SoundPlayAt(0x34, &control->mPosition, 1);
                    NewPadVibrationTimed(0xE85AE4, 0);
                    hits->mFaint -= 1;
                }
                if (hits->mFaint < 0) {
                    acts->mMotion = 0x99;
                    acts->mLies = 1;
                    acts->mFlags |= 0x800;
                    GuardSetFunc(acts, fn_7F0EE8C0);
                } else {
                    acts->mMotion = 0x89;
                    GuardSetFunc(acts, fn_7F0EE190);
                }
            }
            return 1;
        } else if (kind & 0x20000000000LL) {
            if (gWeaponFlags[SnakeStance()] & 0x40000) {
                hits->mFaint -= 100;
                SoundPlayAt(0x88, &control->mPosition, 1);
                NewPadVibrationTimed(0xE85AE5, 0);
            } else {
                hits->mFaint -= 1;
                SoundPlayAt(0x34, &control->mPosition, 1);
                NewPadVibrationTimed(0xE85AE4, 0);
            }
            if (n == 2) {
                hits->mFaint -= 100;
                acts->mLies = 0;
                acts->mMotion = 0xAE;
                GuardSetFunc(acts, fn_7F0EE8C0);
            } else if (hits->mFaint < 0) {
                acts->mMotion = 0x99;
                acts->mLies = 1;
                acts->mFlags |= 0x800;
                GuardSetFunc(acts, fn_7F0EE8C0);
            } else {
                acts->mMotion = 0x88;
                GuardSetFunc(acts, fn_7F0EE190);
            }
            return 1;
        } else if (kind & 0x10000000) {
            if (n == 2) {
                hits->mFaint -= 100;
            } else {
                hits->mFaint -= 1;
            }
            SoundPlayAt(0x35, &control->mPosition, 1);
            NewPadVibrationTimed(0xF3179E, 0);
            if (hits->mFaint < 0) {
                acts->mMotion = 0x99;
                acts->mLies = 1;
                acts->mFlags |= 0x800;
                GuardSetFunc(acts, fn_7F0EE8C0);
            } else {
                acts->mMotion = 0x89;
                GuardSetFunc(acts, fn_7F0EE190);
            }
        } else if (kind & 0x200000000LL) {
            if ((gWeaponFlags[SnakeStance()] & 0x80000) && !(gSnakeStatus & 0x10000000000000LL)) {
                hits->mFaint -= 10;
                SoundPlayAt(0x35, &control->mPosition, 1);
                NewPadVibrationTimed(0xE85AE6, 0);
            } else {
                if (n == 2) {
                    hits->mFaint -= 100;
                } else {
                    hits->mFaint -= 3;
                }
                SoundPlayAt(0x35, &control->mPosition, 1);
                NewPadVibrationTimed(0xF3179E, 0);
            }
            PSVEC4Subtract(&control->mPosition, &hits->mHitFrom, target->mDamage);
            acts->mMotion = 0x80;
            acts->mLies = 0;
            GuardSetFunc(acts, fn_7F0EE5A8);
            return 1;
        } else {
            if (n == 0) {
                if (hits->xf1a_[0] > 0) {
                    hits->xf1a_[0]--;
                    fn_7F0E9960(hits, control);
                    acts->mFlags |= 0x8000000800LL;
                    acts->mJerk = 6;
                    return 0;
                }
            } else if (hits->xf1a_[1] > 0) {
                hits->xf1a_[1]--;
                fn_7F0E9960(hits, control);
                acts->mFlags |= 0x8000000800LL;
                acts->mJerk = 6;
                return 0;
            }
            hits->mLife = 0;
            hits->xf12_[1]++;
            acts->mMotion = place->mMotion;
            acts->mLies = place->x5_;
            if (n == 0) {
                fn_7F0EA984(acts, 12, &target->x80_);
            }
            if (n == 1 && (kind & BULLET_KINDS)) {
                fn_7F0E9B2C(acts, 0x1000);
            }
            if (kind & BULLET_KINDS) {
                fn_7F2D8350(acts->mScars, hits->mHitPart, &hits->mHitTarget->x80_, 90.0f);
            }
            if (hits->mLife <= 0) {
                fn_7F0EA920(acts, 1);
            }
            if (fn_7F0EA478(acts)) {
                GuardSetFunc(acts, fn_7F0EEE64);
            } else {
                GuardSetFunc(acts, fn_7F0EE8C0);
            }
            return 1;
        }
    }

    target = acts->mTargets3;
    place = sHitPlaces.mLists[2];
    n = fn_7F0E99F4(target, 8);
    if (n >= 0) {
        target += n;
        place += n;
        kind = target->mKind;
        hits->mHitKind = kind;
        fn_8000D214("child2 weapontype [%lx]\n", target->mKind);
        hits->mHitPart = place->mPart;
        hits->mHitTarget = target;
        target->mKind = 0;
        target->mHit = 0;
        if (kind & 2) {
            hits->mWake -= 500;
            hits->xf12_[6]++;
            fn_7F12BFFC(body, hits->mHitPart, &target->x80_);
            acts->mJerk = 6;
            acts->mFlags |= 0x800000800LL;
            SoundPlayAt(0x86, &control->mPosition, 1);
            return 0;
        } else if (kind & 0x80000000000LL) {
            acts->mFlags |= 0x8000000800LL;
            acts->mJerk = 6;
            return 0;
        } else if (kind & 0x10000000000LL) {
            if (gWeaponFlags[SnakeStance()] & 0x30000) {
                SoundPlayAt(0x88, &control->mPosition, 1);
                NewPadVibrationTimed(0xE85AE4, 0);
                hits->mFaint -= 2;
            } else if (gWeaponFlags[SnakeStance()] & 0x40000) {
                SoundPlayAt(0x88, &control->mPosition, 1);
                NewPadVibrationTimed(0xE85AE5, 0);
                hits->mFaint -= 3;
            } else {
                SoundPlayAt(0x34, &control->mPosition, 0);
                NewPadVibrationTimed(0xE85AE4, 0);
                hits->mFaint -= 1;
            }
            if (hits->mFaint < 0) {
                acts->mMotion = 0x99;
                acts->mLies = 1;
                acts->mFlags |= 0x800;
                GuardSetFunc(acts, fn_7F0EE8C0);
            } else {
                acts->mMotion = 0x89;
                GuardSetFunc(acts, fn_7F0EE190);
            }
            return 1;
        } else if (kind & 0x20000000000LL) {
            if (gWeaponFlags[SnakeStance()] & 0x40000) {
                SoundPlayAt(0x88, &control->mPosition, 1);
                NewPadVibrationTimed(0xE85AE5, 0);
                hits->mFaint -= 3;
            } else {
                SoundPlayAt(0x34, &control->mPosition, 1);
                NewPadVibrationTimed(0xE85AE4, 0);
                hits->mFaint -= 1;
            }
            if (hits->mFaint < 0) {
                acts->mMotion = 0x99;
                acts->mLies = 1;
                acts->mFlags |= 0x800;
                GuardSetFunc(acts, fn_7F0EE8C0);
            } else {
                acts->mMotion = 0x88;
                GuardSetFunc(acts, fn_7F0EE190);
            }
            return 1;
        } else if (kind & 0x10000000) {
            SoundPlayAt(0x35, &control->mPosition, 1);
            NewPadVibrationTimed(0xF3179E, 0);
            hits->mFaint -= 1;
            if (hits->mFaint < 0) {
                acts->mMotion = 0x99;
                acts->mLies = 1;
                acts->mFlags |= 0x800;
                GuardSetFunc(acts, fn_7F0EE8C0);
            } else {
                acts->mMotion = 0x89;
                GuardSetFunc(acts, fn_7F0EE190);
            }
        } else if (kind & 0x200000000LL) {
            if ((gWeaponFlags[SnakeStance()] & 0x80000) && !(gSnakeStatus & 0x10000000000000LL)) {
                SoundPlayAt(0xC1, &control->mPosition, 1);
                NewPadVibrationTimed(0xE85AE6, 0);
                hits->mFaint -= 10;
            } else {
                SoundPlayAt(0x35, &control->mPosition, 1);
                NewPadVibrationTimed(0xF3179E, 0);
                hits->mFaint -= 3;
            }
            acts->mMotion = 0x80;
            acts->mLies = 0;
            GuardSetFunc(acts, fn_7F0EE5A8);
            return 1;
        } else if (kind & BULLET_KINDS) {
            if (hits->xf1a_[2] > 0) {
                hits->xf1a_[2]--;
                fn_7F0E9960(hits, control);
                acts->mFlags |= 0x8000000800LL;
                acts->mJerk = 6;
                return 0;
            }
            hits->xf12_[2]++;
            acts->mMotion = place->mMotion;
            hits->xf0a_ += 16;
            if (acts->xf24_ & 0x80) {
                hits->mLife -= 1000;
            } else {
                hits->mLife -= 500;
            }
            if (hits->mLife <= 0) {
                fn_7F0EA920(acts, 1);
                if (fn_7F0EA478(acts)) {
                    GuardSetFunc(acts, fn_7F0EEE64);
                } else {
                    HitPlace* fall = sHitPlaces.mLists[4];

                    fall += gFrames % 5;
                    acts->mMotion = fall->mMotion;
                    acts->mLies = fall->x5_;
                    GuardSetFunc(acts, fn_7F0EE8C0);
                }
                return 1;
            }
            if ((n == 4 || n == 5) && (hits->xf0c_ & 8) && !(hits->xf0c_ & 4)) {
                hits->xf0c_ |= 4;
                acts->mMotion = 0xB1;
                acts->mLies = 1;
                if (hits->mLife <= 0) {
                    fn_7F0EA920(acts, 1);
                }
                GuardSetFunc(acts, fn_7F0EE8C0);
                return 1;
            }
            if ((n == 6 || n == 7) && (hits->xf0c_ & 4) && !(hits->xf0c_ & 8)) {
                hits->xf0c_ |= 8;
                acts->mMotion = 0xB1;
                acts->mLies = 1;
                if (hits->mLife <= 0) {
                    fn_7F0EA920(acts, 1);
                }
                GuardSetFunc(acts, fn_7F0EE8C0);
                return 1;
            }
            if ((n == 0 || n == 1) && (hits->xf0c_ & 2) && !(hits->xf0c_ & 1)) {
                hits->mLife = 0;
                hits->xf0c_ |= 1;
                acts->mMotion = 0x7D;
                acts->mLies = 1;
                if (hits->mLife <= 0) {
                    fn_7F0EA920(acts, 1);
                }
                GuardSetFunc(acts, fn_7F0EE8C0);
                return 1;
            }
            if ((n == 2 || n == 3) && (hits->xf0c_ & 1) && !(hits->xf0c_ & 2)) {
                hits->mLife = 0;
                hits->xf0c_ |= 2;
                acts->mMotion = 0x7D;
                acts->mLies = 1;
                if (hits->mLife <= 0) {
                    fn_7F0EA920(acts, 1);
                }
                GuardSetFunc(acts, fn_7F0EE8C0);
                return 1;
            }
            if (hits->xf0a_ > 32) {
                acts->mMotion = 0x7D;
                acts->mLies = 1;
                GuardSetFunc(acts, fn_7F0EE8C0);
                return 1;
            }
            GuardSetFunc(acts, fn_7F0EE190);
            return 1;
        }
    }

    target = acts->mTargets4;
    place = sHitPlaces.mLists[3];
    n = fn_7F0E99F4(target, 1);
    if (n >= 0) {
        fn_8000D214("child3 weapontype [%lx]\n", target->mKind);
        target += n;
        place += n;
        kind = target->mKind;
        hits->mHitKind = kind;
        hits->mHitPart = place->mPart;
        hits->mHitTarget = target;
        target->mKind = 0;
        target->mHit = 0;
        if (kind & 2) {
            hits->mWake -= 1000;
            hits->xf12_[7]++;
            fn_7F12BFFC(body, hits->mHitPart, &target->x80_);
            acts->mFlags |= 0x800000800LL;
            acts->mJerk = 6;
            SoundPlayAt(0x86, &control->mPosition, 1);
            return 0;
        } else if (kind & 0x2000000000000LL) {
            acts->mFlags |= 0x8000000800LL;
            acts->mJerk = 6;
            return 0;
        } else if (kind & 0x80000000000LL) {
            acts->mFlags |= 0x8000000800LL;
            acts->mJerk = 6;
            return 0;
        } else if (kind & 0x10000000000000LL) {
            GuardSetFunc(acts, fn_7F0ED980);
        } else if (kind & 0x10000000000LL) {
            if (gWeaponFlags[SnakeStance()] & 0x30000) {
                SoundPlayAt(0x88, &control->mPosition, 1);
                NewPadVibrationTimed(0xE85AE4, 0);
                hits->mFaint -= 2;
            } else if (gWeaponFlags[SnakeStance()] & 0x40000) {
                SoundPlayAt(0x88, &control->mPosition, 1);
                NewPadVibrationTimed(0xE85AE5, 0);
                hits->mFaint -= 3;
            } else {
                SoundPlayAt(0x34, &control->mPosition, 0);
                NewPadVibrationTimed(0xE85AE4, 0);
                hits->mFaint -= 1;
            }
            if (hits->mFaint < 0) {
                acts->mMotion = 0x99;
                acts->mLies = 1;
                acts->mFlags |= 0x800;
                GuardSetFunc(acts, fn_7F0EE8C0);
            } else {
                acts->mMotion = 0x89;
                GuardSetFunc(acts, fn_7F0EE190);
            }
            return 1;
        } else if (kind & 0x20000000000LL) {
            if (gWeaponFlags[SnakeStance()] & 0x40000) {
                SoundPlayAt(0x88, &control->mPosition, 1);
                NewPadVibrationTimed(0xE85AE5, 0);
                hits->mFaint -= 3;
            } else {
                hits->mFaint -= 1;
                SoundPlayAt(0x34, &control->mPosition, 1);
                NewPadVibrationTimed(0xE85AE4, 0);
            }
            if (hits->mFaint < 0) {
                acts->mMotion = 0x99;
                acts->mLies = 1;
                acts->mFlags |= 0x800;
                GuardSetFunc(acts, fn_7F0EE8C0);
            } else {
                acts->mMotion = 0x88;
                GuardSetFunc(acts, fn_7F0EE190);
            }
            return 1;
        } else if (kind & 0x10000000) {
            SoundPlayAt(0x35, &control->mPosition, 1);
            NewPadVibrationTimed(0xF3179E, 0);
            hits->mFaint -= 1;
            if (hits->mFaint < 0) {
                acts->mMotion = 0x99;
                acts->mLies = 1;
                acts->mFlags |= 0x800;
                GuardSetFunc(acts, fn_7F0EE8C0);
            } else {
                acts->mMotion = 0x89;
                GuardSetFunc(acts, fn_7F0EE190);
            }
        } else if (kind & 0x200000000LL) {
            if ((gWeaponFlags[SnakeStance()] & 0x80000) && !(gSnakeStatus & 0x10000000000000LL)) {
                hits->mFaint -= 10;
                SoundPlayAt(0xC1, &control->mPosition, 1);
                NewPadVibrationTimed(0xE85AE6, 0);
            } else {
                hits->mFaint -= 3;
                SoundPlayAt(0x35, &control->mPosition, 1);
                NewPadVibrationTimed(0xF3179E, 0);
            }
            acts->mMotion = 0x80;
            acts->mLies = 0;
            GuardSetFunc(acts, fn_7F0EE5A8);
            return 1;
        } else if (kind & BULLET_KINDS) {
            if (hits->xf1a_[1] > 0) {
                hits->xf1a_[1]--;
                fn_7F0E9960(hits, control);
                acts->mFlags |= 0x8000000800LL;
                acts->mJerk = 6;
                return 0;
            }
            hits->mLife -= 1000;
            hits->xf12_[3]++;
            fn_7F0E9B2C(acts, 0x1000);
            if (hits->mLife <= 0) {
                fn_7F0EA920(acts, 1);
                if (fn_7F0EA478(acts)) {
                    GuardSetFunc(acts, fn_7F0EEE64);
                } else {
                    HitPlace* fall = sHitPlaces.mLists[4];

                    fall += gFrames % 5;
                    acts->mMotion = fall->mMotion;
                    acts->mLies = fall->x5_;
                    GuardSetFunc(acts, fn_7F0EE8C0);
                }
            } else {
                if (acts->mMotion == 0x71) {
                    acts->mMotion = 0x6F;
                } else if (acts->mMotion == 0x6F) {
                    acts->mMotion = 0x70;
                } else {
                    acts->mMotion = 0x71;
                }
                GuardSetFunc(acts, fn_7F0EE190);
            }
        } else {
            hits->mLife -= 3000;
            acts->mMotion = 0x7E;
            acts->mLies = 1;
            GuardSetFunc(acts, fn_7F0EE5A8);
        }
        return 1;
    }
    return 0;
}

/* Looks at everything that hit or touched him. A GuardCheckFunc. */
s32 fn_7F0F1118(GuardActs* acts) {
    Control* control = acts->mControl;
    Body* body = acts->mBody;
    Target* target;
    GuardHits* hits = &acts->mHits;
    u64 kind;

    if (fn_7F0EFA40(acts)) {
        fn_7F0E9B10(acts, 0x800);
        fn_7F0E9C78(acts);
        return 1;
    }
    target = &acts->mTarget;
    if (target->mHit & 1) {
        kind = target->mKind;
        hits->mHitKind = kind;
        hits->mHitTarget = target;
        fn_7F0E9C78(acts);
        target->mKind = 0;
        fn_7F0E9B10(acts, 0x800);
        if (kind & 2) {
            hits->mWake -= 1000;
            hits->xf12_[7]++;
            fn_7F12BFFC(body, hits->mHitPart, &hits->mHitTarget->x80_);
            acts->mFlags |= 0x800000800LL;
            acts->mJerk = 6;
            SoundPlayAt(0x86, &control->mPosition, 1);
            return 0;
        } else if (kind & 0x2000000000000LL) {
            acts->mFlags |= 0x8000000800LL;
            acts->mJerk = 6;
            return 0;
        } else if (kind & 0x80000000000LL) {
            acts->mFlags |= 0x8000000800LL;
            acts->mJerk = 6;
            return 0;
        } else if (kind & 0x10000000000000LL) {
            GuardSetFunc(acts, fn_7F0ED980);
        } else if (kind & BULLET_KINDS) {
            if (hits->xf1a_[1] > 0) {
                hits->xf1a_[1]--;
                fn_7F0E9960(hits, control);
                acts->mFlags |= 0x8000000800LL;
                acts->mJerk = 6;
                return 0;
            }
            fn_7F0E9B2C(acts, 0x1000);
            hits->xf12_[3]++;
            hits->mLife -= 1000;
            if (hits->mLife <= 0) {
                if (fn_7F0EA478(acts)) {
                    GuardSetFunc(acts, fn_7F0EEE64);
                } else {
                    HitPlace* fall = sHitPlaces.mLists[4];

                    fall += gFrames % 5;
                    acts->mMotion = fall->mMotion;
                    acts->mLies = fall->x5_;
                    if (hits->mLife <= 0) {
                        fn_7F0EA920(acts, 1);
                    }
                    GuardSetFunc(acts, fn_7F0EE8C0);
                }
            } else {
                if (acts->mMotion == 0x71) {
                    acts->mMotion = 0x6F;
                } else if (acts->mMotion == 0x6F) {
                    acts->mMotion = 0x70;
                } else {
                    acts->mMotion = 0x71;
                }
                GuardSetFunc(acts, fn_7F0EE190);
            }
        } else if (kind & 0x203E0) {
            hits->mLife -= 3000;
            acts->mMotion = control->mRotation.y % 2 ? kMotionThrownBack : kMotionThrown;
            acts->mLies = 1;
            GuardSetFunc(acts, fn_7F0EE5A8);
        } else if (kind & 0x800) {
            if (acts->xf24_ & 0x20) {
                acts->mFaint -= 3;
            } else {
                hits->mFaint = 0;
            }
            acts->mMotion = 0x96;
            acts->mLies = 0;
            acts->mSleepTime = (acts->mNumber + 1) * (fn_7F173B30(20) + 50);
            GuardSetFunc(acts, fn_7F0EE8C0);
        } else if (kind & 0x400000000000000LL) {
            hits->mLife -= 500;
            if (hits->mLife <= 0) {
                acts->mMotion = 0x73;
                acts->mLies = 0;
                GuardSetFunc(acts, fn_7F0EE8C0);
            } else {
                acts->mMotion = 0x97;
                GuardSetFunc(acts, fn_7F0ED7A4);
            }
        } else if (kind & 0x80000000000000LL) {
            acts->mMotion = 0x97;
            GuardSetFunc(acts, fn_7F0ED7A4);
            if (acts->x1124_ > 0 && acts->x1128_ < 0) {
                acts->x1128_ = acts->x1124_;
            }
        } else if (kind & 0x400000000000LL) {
            acts->mMotion = 0x95;
            GuardSetFunc(acts, fn_7F0ED8BC);
        } else if (kind & 0x10000000000LL) {
            if (gWeaponFlags[SnakeStance()] & 0x30000) {
                SoundPlayAt(0x88, &control->mPosition, 1);
                NewPadVibrationTimed(0xE85AE4, 0);
                hits->mFaint -= 2;
            } else if (gWeaponFlags[SnakeStance()] & 0x40000) {
                SoundPlayAt(0x88, &control->mPosition, 1);
                NewPadVibrationTimed(0xE85AE5, 0);
                hits->mFaint -= 3;
            } else {
                SoundPlayAt(0x34, &control->mPosition, 1);
                NewPadVibrationTimed(0xE85AE4, 0);
                hits->mFaint -= 1;
            }
            if (hits->mFaint < 0) {
                acts->mMotion = 0x99;
                acts->mLies = 1;
                acts->mFlags |= 0x800;
                GuardSetFunc(acts, fn_7F0EE8C0);
            } else {
                acts->mMotion = 0x89;
                GuardSetFunc(acts, fn_7F0EE190);
            }
        } else if (kind & 0x20000000000LL) {
            if (gWeaponFlags[SnakeStance()] & 0x40000) {
                SoundPlayAt(0x88, &control->mPosition, 1);
                NewPadVibrationTimed(0xE85AE5, 0);
                hits->mFaint -= 3;
            } else {
                hits->mFaint -= 1;
                SoundPlayAt(0x34, &control->mPosition, 1);
                NewPadVibrationTimed(0xE85AE4, 0);
            }
            if (hits->mFaint < 0) {
                acts->mMotion = 0x99;
                acts->mLies = 1;
                acts->mFlags |= 0x800;
                GuardSetFunc(acts, fn_7F0EE8C0);
            } else {
                acts->mMotion = 0x88;
                GuardSetFunc(acts, fn_7F0EE190);
            }
        } else if (kind & 0x10000000) {
            SoundPlayAt(0x35, &control->mPosition, 1);
            NewPadVibrationTimed(0xF3179E, 0);
            hits->mFaint -= 1;
            if (hits->mFaint < 0) {
                acts->mMotion = 0x99;
                acts->mLies = 1;
                acts->mFlags |= 0x800;
                GuardSetFunc(acts, fn_7F0EE8C0);
            } else {
                acts->mMotion = 0x89;
                GuardSetFunc(acts, fn_7F0EE190);
            }
        } else if (kind & 0x200000000LL) {
            if ((gWeaponFlags[SnakeStance()] & 0x80000) && !(gSnakeStatus & 0x10000000000000LL)) {
                hits->mFaint -= 10;
                SoundPlayAt(0xC1, &control->mPosition, 1);
                NewPadVibrationTimed(0xE85AE6, 0);
            } else {
                hits->mFaint -= 3;
                SoundPlayAt(0x35, &control->mPosition, 1);
                NewPadVibrationTimed(0xF3179E, 0);
            }
            PSVEC4Subtract(&control->mPosition, &hits->mHitFrom, hits->mHitTarget->mDamage);
            acts->mMotion = 0x80;
            acts->mLies = 0;
            GuardSetFunc(acts, fn_7F0EE5A8);
        } else if (kind & 0x40000000000000LL) {
            hits->mFaint -= 3;
            acts->mMotion = 0x80;
            acts->mLies = 0;
            GuardSetFunc(acts, fn_7F0EE5A8);
            SoundPlayAt(0x35, &control->mPosition, 0);
        } else if (kind & 0x1000000000000LL) {
            NewPadVibrationTimed(0x39E2C8, 0);
            hits->mFaint -= 100;
            acts->mMotion = 0x91;
            acts->mLies = 0;
            GuardSetFunc(acts, fn_7F0EE5A8);
            SoundPlayAt(0x35, &control->mPosition, 0);
        } else {
            hits->mLife -= 1000;
            if (hits->mLife <= 0) {
                acts->mMotion = 0x73;
                acts->mLies = 0;
                if (hits->mLife <= 0) {
                    fn_7F0EA920(acts, 1);
                }
                GuardSetFunc(acts, fn_7F0EE8C0);
            } else {
                acts->mMotion = 0x6F;
                GuardSetFunc(acts, fn_7F0EE190);
            }
        }
        return 1;
    }
    if (gState->mDifficulty < 30 && !(acts->xf24_ & 0x20) && !(acts->mFlagsBefore & 0x100000000800LL) && (gGameStatus & 0x20)) {
        acts->mFaint = 0;
        acts->mMotion = 0x96;
        acts->mLies = 0;
        acts->mFlags |= 0x800000000800LL;
        acts->mHitTarget = target;
        GuardSetFunc(acts, fn_7F0EE8C0);
        return 1;
    }
    if (acts->mTarget.mHit & 2) {                          /* somebody takes hold of him */
        fn_7F0E9B74(acts);
        if (acts->mTouch.mOther != NULL) {
            if (acts->mTouch.xc_ & 0x1000) {
                fn_7F0E9B10(acts, 0x800);
                GuardSetFunc(acts, fn_7F0EC6A0);
                fn_7F0E9BF4(acts);
                return 1;
            }
            if (acts->mTouch.xc_ & 0x8000) {
                fn_7F0E9B10(acts, 0x800);
                GuardSetFunc(acts, fn_7F0ED114);
                fn_7F0E9BF4(acts);
                return 1;
            }
        }
    }
    target = &acts->mTouchBox;
    if (target->mHit & 0x80) {
        kind = target->mKind;
        acts->mHitKind = kind;
        acts->mHitTarget = target;
        fn_8000D214("touch def weapon type [%lx]  \n", kind);
        fn_7F0E9C78(acts);
        target->mKind = 0;
        fn_7F0E9B10(acts, 0x800);
        if (kind & 0x4000000000LL) {
            s32 yaw = fn_7F17427C(&acts->mControl->mPosition, &target->x80_);

            fn_8000D214("touch dir = %d\n", yaw);
            acts->mMotion = AngleBetween(acts->mControl->mTurn.y, yaw) > 0x400 ? kMotionPushedBack : kMotionPushed;
            GuardSetFunc(acts, fn_7F0EF5D8);
        }
        return 1;
    }
    if (acts->mWake < 0) {
        if (gFrames % 2) {
            acts->mMotion = 0x8E;
            acts->mLies = 0;
        } else {
            acts->mMotion = 0x8D;
            acts->mLies = 1;
        }
        GuardSetFunc(acts, fn_7F0ED314);
        acts->mFlags |= 0x400000800LL;
        return 1;
    }
    return 0;
}

/* 1: Snake hides and looks another way (a guess). */
s32 fn_7F0F1DD0(s16 yaw) {
    if ((gSnakeStatus & 0x800000000LL) && __abs(fn_7F379FC0(yaw, gSnakeControl->mTurn.y)) > 0x200) {
        return 1;
    }
    return 0;
}
