#include "Engine/Matrix.h"
#include "Engine/Pad.h"
#include "Engine/Vector.h"
#include "Game/Effects.h"
#include "Game/GameTask.h"
#include "Game/Situation.h"
#include "Game/SnakeActor.h"
#include "Game/SoundPlace.h"

/* Snake's actor, a part of its file: how he comes down when he has let go (fn_7F2B6A0C in Game/SnakeHang.c): softly, hard, or dead; and how he pulls
 * himself up to look over the edge. The parts before and after this one are other units. */

enum { kChest = 11 };                               /* a part of his body (a guess) */

/* SnakeActor.xa70_ in fn_7F2B73B4 */
enum { kLookRises = 0, kLookIsUp = 1, kLookSinks = 2, kLookGivesUp = 3 };

enum { kSideR = 2, kSideL = 4 };                    /* as in Game/SnakeHang.c */

void fn_7F2B6F94(SnakeActor* self, s32 time) {
    SnakeActor* snake = lbl_80580B64;
    s32 isDone = 0;

    if (time == 0) {
        SnakeSetMotion(self, snake->mLimits.x05_[5], 0, 6);
        VibrationControlStart(&self->mVibration, snake->mLimits.x05_[5], 0);
        self->mControl.mFlags &= ~1;
        self->mBody.mMotion->x44_ = self->mControl.mHeight;
        self->mBody.mMotion->x4c_ = self->mControl.mHeight;
        self->mActName = 0x2C5D78;
    }
    fn_7F2B4EF8(self);
    SnakeOwnClear(0x20);
    SnakeOwnSet(2);
    self->mControl.mStep.y = -96.0f;
    if (self->mBody.mMotion->mLayers[0].mFlags & 4) {
        isDone = 1;
        HangEnd(self);
        SnakeBeginAct(self, SnakeStandAct);
    }
    SnakeTellScript(self, 7, 1, isDone);
}

void fn_7F2B7090(SnakeActor* self, s32 time) {
    SnakeActor* snake = lbl_80580B64;
    s32 isDone = 0;

    if (time == 0) {
        SnakeSetMotion(self, snake->mLimits.x05_[3], 0, 6);
        VibrationControlStart(&self->mVibration, snake->mLimits.x05_[3], 0);
        self->mControl.mFlags &= ~1;
        self->mBody.mMotion->x44_ = self->mControl.mHeight;
        self->mBody.mMotion->x4c_ = self->mControl.mHeight;
        self->mActName = 0x2C5D78;
    }
    if (SnakeFramePassed(self, 10)) {
        SoundPlayAt(0x47, &gSnakePosition, 1);
        NoiseMake(6, &self->mControl.mPosition, self->mControl.mMapBit);
    }
    fn_7F2B4EF8(self);
    SnakeOwnSet(2);
    SnakeOwnClear(0x20);
    self->mControl.mStep.y = -96.0f;
    if (self->mBody.mMotion->mLayers[0].mFlags & 4) {
        isDone = 1;
        HangEnd(self);
        SnakeBeginAct(self, SnakeStandAct);
    }
    SnakeTellScript(self, 7, 1, isDone);
}

void fn_7F2B71C4(SnakeActor* self, s32 time) {
    SnakeActor* snake = lbl_80580B64;

    if (time == 0) {
        Vec4 at;
        Vec4 way;

        SnakeSetMotion(self, snake->mLimits.x05_[4], 0, 6);
        VibrationControlStart(&self->mVibration, snake->mLimits.x05_[4], 0);
        self->mControl.mFlags &= ~1;
        NoiseMake(10, &self->mControl.mPosition, self->mControl.mMapBit);
        PlayOver(self);
        SnakeEyesOff(self);
        if (!SnakeSharedHas(0x8000)) {
            SoundPlayAt(0x1A, &gSnakePosition, 1);
        }
        SnakeSharedSet(0x8000);
        fn_7F290FF0(self);
        self->mDamage.mLife = 0;
        MatrixGetPlace(&self->mBody.mObject->mParts[kChest].mMatrix, &at);
        way.x = way.z = 0.0f;
        way.y = -320.0f;
        fn_7F1E50F0(&self->mBody.mObject->mParts[kChest].mMatrix, &at, &way, 1, 0);
        self->mBody.mMotion->x44_ = self->mControl.mHeight;
        self->mBody.mMotion->x4c_ = self->mControl.mHeight;
        self->mActName = 0x2C5D78;
    }
    fn_7F2B4EF8(self);
    SnakeSharedSet(0x8000);
    fn_7F290FF0(self);
    self->mControl.mStep.y = -96.0f;
    fn_7F29800C(self, 500.0f);
    fn_7F297DBC(self, 200.0f, 0.0f);
    if (self->xa70_ == 0 && (self->mBody.mMotion->mLayers[0].mFlags & 4)) {
        self->mBody.mMotion->mLayers[0].mFlags |= 2;
        VibrationControlStart(&self->mVibration, -1, 0);
        PlayOverContinue(self);
        self->xa70_ = 1;
    }
}

/* He looks as long as both buttons for the sides are held. */
void fn_7F2B73B4(SnakeActor* self, s32 time) {
    SnakeActor* snake = lbl_80580B64;
    s32 isHeld;

    if (time == 0) {
        HangKeepOnLine(self, 0);
        SnakeSetMotion(self, snake->mLimits.x0c_[0], 0, 6);
        self->mActName = 0x7B73C4;
    }
    fn_7F2B4EF8(self);
    if (SnakeSharedHas(1)) {
        fn_7F2994D4(self);
    }
    fn_7F2B59C8(self, kSideR);
    fn_7F2B59C8(self, kSideL);
    isHeld = (self->mPad->mButtons & kPadL2) && (self->mPad->mButtons & kPadR2);
    switch (self->xa70_) {
    case kLookRises:
        if (!isHeld) {
            f32 part = SnakeMotionPart(self);

            if (part < 0.2f) {
                break;
            }
            VibrationControlStop(&self->mVibration);
            SnakeSetMotionAt(self, snake->mLimits.x0c_[2], 6, 1.0f - part);
            HangKeepOnLine(self, 1);
            SnakeOwnSet(0x2000000);
            self->xa70_ = kLookGivesUp;
        } else if (self->mBody.mMotion->mLayers[0].mFlags & 4) {
            SnakeSetMotion(self, snake->mLimits.x0c_[1], 0, 6);
            fn_7F2B5BF8(self);
            self->xa70_ = kLookIsUp;
        }
        break;
    case kLookIsUp:
        if (!isHeld) {
            SnakeSetMotion(self, snake->mLimits.x0c_[2], 0, 6);
            self->xa70_ = kLookSinks;
        }
        break;
    case kLookSinks:
        if (self->mBody.mMotion->mLayers[0].mFlags & 4) {
            if (isHeld) {
                HangKeepOnLine(self, 0);
                SnakeSetMotion(self, snake->mLimits.x0c_[0], 0, 6);
                SnakeOwnSet(0x2000000);
                self->xa70_ = kLookRises;
            } else {
                SnakeBeginAct(self, fn_7F2B6630);
                SnakeOwnSet(0x2000000);
            }
        }
        break;
    case kLookGivesUp:
        SnakeOwnSet(0x2000000);
        if (self->mBody.mMotion->mLayers[0].mFlags & 4) {
            if (isHeld) {
                HangKeepOnLine(self, 0);
                SnakeSetMotion(self, snake->mLimits.x0c_[0], 0, 6);
                self->xa70_ = kLookRises;
            } else {
                SnakeBeginAct(self, fn_7F2B6630);
            }
        }
        break;
    }
    if (!fn_7F2B55C4(self) && !fn_7F2B52F0(self) && (self->xa70_ == kLookSinks || self->xa70_ == kLookGivesUp)) {
        fn_7F2B4FCC(self, 15);
    }
}
