#include "Engine/Ease.h"
#include "Engine/GameState.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Engine/View.h"
#include "Game/CameraWork.h"
#include "Game/FogCommands.h"
#include "Game/HudFlags.h"
#include "Game/MerylAlly.h"
#include "Game/Situation.h"
#include "Game/SnakeActor.h"
#include "Game/SnakeLook.h"
#include "Game/Status.h"
#include "Game/WeaponUse.h"

/* Snake's actor, a part of its file: how he aims a rifle and a Stinger through his own eyes, and how he throws. */

enum { kWeaponMagazine = 16 };          /* of gWeaponNames */
enum { kStands = 0, kSquats = 1, kLies = 2 };       /* SnakeActor.xf40_ */
enum { kPartHand = 6 };                 /* a part of him, the one that holds things */
enum { kFogFrames = 32 };

#define IS_DONE(self, layer) ((self)->mBody.mMotion->mLayers[layer].mFlags & 4)     /* that motion has come to its end */

extern s32 lbl_80580794;            /* frames in which the fog has moved to what a script wants, up to kFogFrames */

/* With the PSG1: he looks through its scope, and his hands tremble. */
void SnakeAimRifleAct(SnakeActor* self, s32 time) {
    s32 before;
    s32 state;

    if (time == 0) {
        switch (self->xf40_) {
        case kStands:
            SnakeSetMotionAt(self, 0xD4, 0, Random01());
            self->xa70_ = 0x60;
            break;
        case kSquats:
            SnakeSetMotionAt(self, 0xD5, 0, Random01());
            self->xa70_ = 0x80;
            break;
        case kLies:
        case 3:
            SnakeSetMotionAt(self, 0xD6, 0, Random01());
            self->xa70_ = 0xA0;
            break;
        }
        fn_7F110BF4(self->mBody.mMotion, 0.625f);
        fn_7F290FB0(self, 0);
        self->xa90_ = self->xa92_ = 0;
        FirstPersonPitch[0].x = self->mLook.x = self->mSlope;
        SnakeEyesOn(self);
        self->xa80_ = 0;
        NoiseMake(3, &self->mControl.mPosition, self->mControl.mMapBit);
        lbl_80580794 = 0;
    }
    SnakeSharedSet(0x800);
    SnakeOwnSet(0x2202);
    if (SnakeSharedHas(0x20) != 0 && SnakeSharedHas(2) == 0) {
        SnakeOwnSet(8);
    }
    if (lbl_8059F250 != 0) {
        if ((gCameraWork->mViews[0].mFlags & kViewBlends) && lbl_80580794 < kFogFrames) {
            f32 part;

            lbl_80580794++;
            lbl_80580794 = lbl_80580794 < kFogFrames ? lbl_80580794 : kFogFrames;
            part = lbl_80580794 / 32.0f;
            FogSetRangeNow(gFogStart + part * (lbl_8059F254 - gFogStart), gFogEnd + part * (lbl_8059F258 - gFogEnd));
        } else {
            FogSetRangeNow(lbl_8059F254, lbl_8059F258);
        }
    }
    lbl_7F4860CC[0] = -1;
    lbl_7F4860CC[1] = 1;
    fn_7F2994D4(self);
    if (SnakeSharedHas(0x20) != 0 && SnakeSharedHas(2) == 0) {
        Angles turn;

        turn.x = turn.z = 0;
        turn.y = AngleWay(self->mControl.mRotation.y, self->mLook.y);
        fn_7F297100(self, &turn, 0);
    }
    before = self->xa80_;
    self->xa80_ = self->mPad->mButtons & kPadDirections;
    if (self->xa80_ != 0 && before == self->xa80_) {
        if (++self->xa74_ > 12) {
            fn_7F290FB0(self, 0);
            if (self->xa70_ < 0x60) {
                self->xa70_ = 0x60;
            }
        }
    } else {
        self->xa74_ = 0;
    }
    if (self->xa70_ > 0) {
        if (--self->xa70_ <= 0 && gState->mDifficulty > 10) {
            fn_7F290FD0(self, 0);
        }
    } else if (IS_DONE(self, 0)) {
        self->xa70_ = (self->xf40_ + 1) * 32 + 0x60;
        fn_7F290FB0(self, 0);
    }
    if ((lbl_8058094C <= 0 && gState->mDifficulty > 10 && self->xa4c_ > 32) || (self->xff8_ > 0 && self->xa4c_ > 32)) {
        Vec4 way = {0.0f, -10.0f, 0.0f, 1.0f};
        Angles angles;
        f32 zoom;
        f32 strength;
        s16 pitch, yaw;
        s16 nextPitch, nextYaw;

        TransformSet(&self->mBody.mObject->mParts[kPartHand].mMatrix);
        TransformDirections(&way, &way, 1);
        VecToAngles(&way, &angles);
        zoom = ViewGet(0)->mZoom;
        strength = 0.5f;
        if (self->xf40_ == kSquats) {
            strength = 1.25f;
        } else if (self->xf40_ == kStands) {
            strength = 1.75f;
        }
        if (zoom < 16.0f) {
            strength *= 1.5f;
        }
        if (self->xff8_ > 0) {
            strength *= 10.0f;
        }
        pitch = (s32)(2.5f * (strength * AngleWay(self->mSlope, angles.x)));
        yaw = (s32)(strength * AngleWay(self->mControl.mRotation.y, angles.y));
        if (self->xff8_ > 0) {
            nextPitch = EaseAngleBy2(self->xa90_, pitch);
            nextYaw = EaseAngleBy2(self->xa92_, yaw);
        } else {
            nextPitch = EaseAngleBy4(self->xa90_, pitch);
            nextYaw = EaseAngleBy4(self->xa92_, yaw);
        }
        self->mLook.x = nextPitch + (self->mLook.x - self->xa90_);
        if (SnakeSharedHas(0x20) != 0 && SnakeSharedHas(2) == 0) {
            self->mLook.y = nextYaw + (self->mLook.y - self->xa92_);
        } else {
            self->mControl.mTurn.y = nextYaw + (self->mControl.mTurn.y - self->xa92_);
        }
        if (self->xff8_ > 0) {
            self->xa92_ = self->xa90_ = 0;
        } else {
            self->xa90_ = nextPitch;
            self->xa92_ = nextYaw;
        }
    }
    state = 1;
    if (self->mPad->mPressed & kPadSquare) {
        state = 2;
    }
    self->mWeaponState = state;
    if (self->xf40_ == kLies) {
        SnakeOwnSet(1);
        fn_7F293E9C(self);
    }
}

/* He puts it away: he lies as he looked, if there is room, and the fog is as before. */
void SnakeRifleDown(SnakeActor* self, s32 r4) {
    if (SnakeSharedHas(0x20) != 0 && SnakeSharedHas(2) == 0 && self->mAct == SnakeLieAct) {
        SnakeSetMotion(self, 7, 0, 0);
        self->mTurns[0].y = 0;
        if (SnakeHasRoomAbove(self, 2000.0f)) {
            self->mControl.mTurn.y = self->mControl.mRotation.y = self->mLook.y;
            if (fn_7F297B24(self, &self->mControl.mRotation, 2400.0f)) {
                SnakeBeginAct(self, SnakeSquatAct);
                self->mActName = 0x407324;
            }
        } else {
            Angles angles;

            angles.x = 0;
            angles.y = self->mLook.y;
            angles.z = 0;
            if (!fn_7F297B24(self, &angles, 2400.0f)) {
                self->mControl.mTurn.y = self->mControl.mRotation.y = self->mLook.y;
            }
        }
    }
    if (lbl_8059F250 != 0) {
        FogSetRange(gFogStartSet, gFogEndSet);
    }
}

/* What the first person's arms are told about something in front of him: 0x400: very near, 0x200: near. */
#define ARMS_KEEP_BACK(self, veryNear, near)            \
    if ((self)->mFacedDistance < veryNear) {            \
        (self)->xac4_ |= 0x400;                         \
    } else if ((self)->mFacedDistance < near) {         \
        (self)->xac4_ |= 0x200;                         \
    }

/* With the Stinger. */
void SnakeAimStingerAct(SnakeActor* self, s32 time) {
    s32 state;

    SnakeOwnSet(0x2202);
    SnakeSharedSet(0x800);
    if (time == 0) {
        SnakeSetMotion(self, 0x13B, 0, 6);
        SnakeArmsMotion(self, 1);
        SnakeSetPose(self, 0);
        SnakeEyesOn(self);
        NoiseMake(3, &self->mControl.mPosition, self->mControl.mMapBit);
    }
    SnakeFindWallAhead(self, 0, 0x84, 0x84, NULL, 15, 1248.0f, 950.0f);
    ARMS_KEEP_BACK(self, 800.0f, 900.0f);
    SnakeSetMotion(self, 0x13B, 0, 6);
    SnakeArmsMotion(self, 1);
    fn_7F293F94(self);
    state = 1;
    if ((self->mBody.mObject->mFlags & kObjectNotIn) && (self->mPad->mPressed & kPadSquare)) {
        state = 2;
    }
    fn_7F2994D4(self);
    self->mWeaponState = state;
    fn_7F07AA5C(0, 0x8000000000000100LL);
}

/* How he throws. His arms begin to swing (0), wait while the button is held (1), and let go (2). xa7c_ has the frames they wait in its upper half
 * and how far he will throw in its lower one. */
#define THROW_BEGIN()                                                                           \
    SnakeSharedSet(0x6000800);                                                                     \
    SnakeOwnSet(0x4000100);                                                                     \
    SnakeOwnSet2(0x10);                                                                          \
    number = SnakeSharedHas(0x20) != 0 ? 4 : 0;                                                    \
    n = self->mBody.mMotion->mLayers[1].mBones;                                            \
    bones = SnakeSharedHas(0x80000000010LL) != 0 ? 0x1FFE : 0xFFFFFF

#define KEEP_HEIGHT()                                                                           \
    if (SnakeSharedHas(0x10) != 0) {                                                               \
        self->mBody.mMotion->x44_ = self->mBody.mMotion->mHeight;                               \
    }

#define THROW_FOLLOW()                                                                          \
    if (self->xa84_ == 0) {                                                                     \
        fn_7F293F94(self);                                                                      \
    }                                                                                           \
    if (n != bones) {                                                                      \
        self->mBody.mMotion->mLayers[1].mBones = bones;                                         \
        fn_7F110B00(self->mBody.mMotion, 30, bones);                                            \
    }                                                                                           \
    if (bones & 1) {                                                                            \
        SnakeOwnSet(0x20000000000000LL);                                                        \
    }

#define THROW_END()                                                                             \
    SnakeOwnClear(0x4000100);                                                                     \
    SnakeOwnClear2(0x10);                                                                          \
    fn_7F293FD0(self);                                                                          \
    SnakeArmsMotion(self, 0);                                                                       \
    SnakeSetMotion(self, SnakePoseMotion(self->xf40_), 0, 6);                                          \
    SnakeBeginUpperAct(self, NULL)

/* His arms, with a grenade or an empty magazine. */
void SnakeThrowAct(SnakeActor* self, s32 time) {
    s32 number;
    s32 bones;
    s32 n;                              /* the bones before, how far he throws, a frame */

    THROW_BEGIN();
    if (time == 0) {
        if (self->mWeapon != kWeaponMagazine) {
            SnakeSetHighMotionAt(self, lbl_80580B64->mMoreMotions[number], 0, 6, bones, 0.0f);
            SnakeArmsMotionFrom(self, number + 1, 0, 6);
        } else {
            SnakeSetHighMotionAt(self, lbl_80580B64->mMoreMotions[number], -1, 6, bones, 0.8f);
            SnakeArmsMotionAt(self, number + 1, 6, 0.8f);
            self->mWeaponState = 1;
        }
        KEEP_HEIGHT();
        self->xa84_ = self->xf9c_ = self->xa78_ = self->xa7c_ = 0;
        if (self->mControl.mPosition.y <= lbl_80556DEC) {
            fn_7F110BF4(self->mBody.mMotion, 3.25f);
        }
    }
    THROW_FOLLOW();
    if (!fn_7F2BBB3C() || SnakeStatus(0, 0x8000000000008000LL) != 0) {
        SnakeSharedClear(0x800);
        if (SnakeStatus(1, 0) == 0) {
            SnakeSharedClear(0x6000000);
        }
        THROW_END();
        return;
    }
    SnakeFindWallAhead(self, 0, 0x84, 0x84, NULL, 15, 0.0f, 600.0f);
    ARMS_KEEP_BACK(self, 400.0f, 500.0f);
    switch (self->xa78_) {
    case 0:
        if (self->mWeapon != kWeaponMagazine && SnakeHighFramePassed(self, 9)) {
            self->mWeaponState = 1;
        }
        if (IS_DONE(self, 1)) {
            SnakeSetHighMotionAt(self, lbl_80580B64->mMoreMotions[number + 3], 0, 6, bones, 0.0f);
            SnakeArmsMotionFrom(self, number + 4, 0, 6);
            KEEP_HEIGHT();
            self->xa78_ = 1;
        }
        break;
    case 1: {
        u32 frames = (u32)self->xa7c_ >> 16;
        u32 old = self->xa7c_ & 0xFFFF;

        if (frames < 30) {
            n = 0;
        } else if (frames < 60) {
            n = 1;
        } else {
            n = 2;
        }
        self->xa7c_ = (frames + 1) << 16 | (n & 0xFFFF);
        if (old < (n & 0xFFFF)) {
            self->xf9c_ = 6;
        }
        self->mHighMotion = -1;
        self->xac4_ |= 4;
        SnakeSetHighMotionAt(self, lbl_80580B64->mMoreMotions[number + 3], n & 0xFFFF, self->xf9c_, bones, 0.0f);
        SnakeArmsMotionFrom(self, number + 4, n & 0xFFFF, self->xf9c_);
        KEEP_HEIGHT();
        self->mBody.mMotion->x24_ = 0xFFFFF;
        lbl_80580B5C->mMotion->x24_ = 0xFFFFFF;
        if (self->xf9c_ > 0) {
            self->xf9c_ = 0;
        }
        if (!(self->mPad->mButtons & kPadSquare)) {
            if (n < 2) {
                SnakeSetHighMotion(self, lbl_80580B64->mMoreMotions[number + 1], 6, bones);
                SnakeArmsMotionFrom(self, number + 2, 0, 6);
            } else {
                SnakeSetHighMotion(self, lbl_80580B64->mMoreMotions[number + 2], 6, bones);
                SnakeArmsMotionFrom(self, number + 3, 0, 6);
            }
            KEEP_HEIGHT();
            self->xa78_++;
        }
        break;
    }
    case 2:
        self->xac4_ |= 0x40;
        if (SnakeHighFramePassed(self, SnakeSharedHas(0x20) != 0 ? 20 : 38)) {
            self->mWeaponState = (self->xa7c_ & 0xFFFF) * 2 + 12;
        }
        n = SnakeSharedHas(0x20) != 0 ? 40 : 60;
        if (SnakeHighFrame(self) > n) {
            fn_7F293FE8(self);
            self->xa84_ = 1;
            fn_7F07AA5C(0, 0x8000000000000100LL);
        }
        if (IS_DONE(self, 1)) {
            SnakeSharedClear(0x800);
            if (SnakeStatus(1, 0) == 0) {
                SnakeSharedClear(0x6000000);
            }
            THROW_END();
            fn_7F110BF4(self->mBody.mMotion, -1.0f);
        }
        break;
    }
}

/* The same with the time bomb (Game/TimeBomb.c). */
s32 fn_7F2B0C28(SnakeActor* self, s32 time) {
    s32 result = -1;
    s32 number;
    s32 bones;
    s32 n;                              /* the bones before, how far he throws, a frame */

    THROW_BEGIN();
    if (time == 0) {
        SnakeSetHighMotionAt(self, 0xB5, -1, 6, bones, 0.8f);
        SnakeArmsMotionAt(self, 0, 6, 0.8f);
        self->mWeaponState = 1;
        KEEP_HEIGHT();
        self->xa84_ = self->xf9c_ = self->xa78_ = self->xa7c_ = 0;
    }
    THROW_FOLLOW();
    if (!fn_7F2BBB3C() || SnakeStatus(0, 0x8000000000008000LL) != 0) {
        SnakeSharedClear(0x6000800);
        THROW_END();
        return -1;
    }
    SnakeFindWallAhead(self, 0, 0x84, 0x84, NULL, 15, 0.0f, 600.0f);
    ARMS_KEEP_BACK(self, 400.0f, 500.0f);
    switch (self->xa78_) {
    case 0:
        if (IS_DONE(self, 1)) {
            SnakeSetHighMotionAt(self, 0xB6, 0, 6, bones, 0.0f);
            SnakeArmsMotionFrom(self, number + 4, 0, 6);
            KEEP_HEIGHT();
            self->xa78_ = 1;
        }
        break;
    case 1: {
        u32 frames = (u32)self->xa7c_ >> 16;
        u32 old = self->xa7c_ & 0xFFFF;

        if (frames < 30) {
            n = 0;
        } else if (frames < 60) {
            n = 1;
        } else {
            n = 2;
        }
        self->xa7c_ = (frames + 1) << 16 | (n & 0xFFFF);
        if (old < (n & 0xFFFF)) {
            self->xf9c_ = 6;
        }
        self->mHighMotion = -1;
        self->xac4_ |= 4;
        SnakeSetHighMotionAt(self, 0xB6, n & 0xFFFF, self->xf9c_, bones, 0.0f);
        SnakeArmsMotionFrom(self, number + 4, n & 0xFFFF, self->xf9c_);
        KEEP_HEIGHT();
        self->mBody.mMotion->x24_ = 0xFFFFF;
        lbl_80580B5C->mMotion->x24_ = 0xFFFFFF;
        if (self->xf9c_ > 0) {
            self->xf9c_ = 0;
        }
        if (n < 2) {
            SnakeSetHighMotion(self, 0xB7, 6, bones);
            SnakeArmsMotionFrom(self, number + 2, 0, 6);
        } else {
            SnakeSetHighMotion(self, 0xB8, 6, bones);
            SnakeArmsMotionFrom(self, number + 3, 0, 6);
        }
        KEEP_HEIGHT();
        self->xa78_++;
        break;
    }
    case 2:
        self->xac4_ |= 0x40;
        if (SnakeHighFramePassed(self, SnakeSharedHas(0x20) != 0 ? 20 : 38)) {
            result = 1;
        }
        n = SnakeSharedHas(0x20) != 0 ? 40 : 60;
        if (SnakeHighFrame(self) > n) {
            fn_7F293FE8(self);
            self->xa84_ = 1;
            fn_7F07AA5C(0, 0x8000000000000100LL);
        }
        if (IS_DONE(self, 1)) {
            SnakeSharedClear(0x6000800);
            THROW_END();
            HudFlagsClear(0x20000);
            return 2;
        }
        break;
    }
    return result;
}
