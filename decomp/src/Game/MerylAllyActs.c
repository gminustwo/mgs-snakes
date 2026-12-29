#include "Engine/Ease.h"
#include "Engine/GameState.h"
#include "Engine/Script.h"
#include "Engine/System.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Camera.h"
#include "Game/CameraWork.h"
#include "Game/Effects.h"
#include "Game/GameTask.h"
#include "Game/Ground.h"
#include "Game/Items.h"
#include "Game/MantisBoss.h"
#include "Game/MantisThing.h"
#include "Game/MerylAlly.h"
#include "Game/SoundPlace.h"
#include "Game/SpeechQueue.h"
#include "Game/Status.h"

/* What Meryl does at Snake's side, first part: the tools that the others use, and the acts of shooting and of being hit. */

extern s32 lbl_7F470F58;


void fn_7F07CF30(MerylAlly* self, MerylAct act) {
    self->mAct = act;
    self->mActTime = 0;
    self->mStepTime = 0;
    self->mStep = 0;
    self->mControl.mTurn.z = 0;
    self->mControl.mTurn.x = 0;
}

/* It takes 40 frames to get there, whatever is asked for. */
void fn_7F07CF50(MerylAlly* self, s32 motion, s32 frames) {
    if (self->mBody.mMotion->mLayers[0].mNumber != motion) {
        fn_7F042C94(&self->mBody, 0, motion, 0, 0xFFFFFF, 40);
    }
}

void fn_7F07CFA4(MerylAlly* self, s32 motion, s32 frames, s32 bones) {
    if (self->mBody.mMotion->mLayers[1].mNumber != motion) {
        fn_7F042C94(&self->mBody, 1, motion, 0, bones, frames);
    }
}

void fn_7F07CFF4(MerylAlly* self, s32 motion) {
    s32 i;

    for (i = 0; i <= 2; i++) {
        fn_7F110AA0(self->mBody.mMotion, i);
    }
    fn_7F042C94(&self->mBody, 0, motion, 0, 0xFFFFFF, 0);
    self->mBody.mMotion->mLayers[0].mFlags |= 0x80000000;
}

void fn_7F07D074(MerylAlly* self, s32 mode) {
    fn_7F07D0AC(self, 0x100);
    self->mNextMode = mode;
}

void fn_7F07D0AC(MerylAlly* self, s32 bits) {
    self->mState2 |= bits;
}

void fn_7F07D0BC(MerylAlly* self) {
    s32 i;

    for (i = 0; i < 21; i++) {
        self->mTurns[i] = gNoAngles;
    }
}

s32 fn_7F07D0F4(MerylAlly* self, s32 bits) {
    return (self->mState & bits) != 0;
}

void fn_7F07D108(MerylAlly* self, s32 bits) {
    self->mState &= ~bits;
}

void fn_7F07D118(MerylAlly* self, s32 time) {
    self->mHideTime = time;
}

void fn_7F07D120(MerylAlly* self, s32 bits) {
    self->mState |= bits;
}

void fn_7F07D130(MerylAlly* self, s32 bits) {
    self->mState2 &= ~bits;
}

s32 fn_7F07D140(MerylAlly* self, s32 bits) {
    return (self->mState2 & bits) != 0;
}

void fn_7F07D154(MerylAlly* self) {
}

s32 fn_7F07D158(MerylAlly* self) {
    return (self->mBody.mMotion->mLayers[1].mFlags & 4) != 0;
}

s32 fn_7F07D16C(MerylAlly* self) {
    return (self->mBody.mMotion->mLayers[0].mFlags & 4) != 0;
}

/* The zones it is in stand behind the control. */
s32 fn_7F07D180(Control* control, u32 area, s32 on) {
    ControlZones* zones;
    u32* at;
    s32 i;

    if (!on) {
        return 0;
    }
    zones = (ControlZones*)control;
    at = zones->mNames;
    area &= 0xFFFFFF;
    for (i = zones->mCount; i > 0; i--) {
        if ((*at & 0xFFFFFF) == area) {
            return 1;
        }
        at++;
    }
    return 0;
}

/* Snake is in the second area of the option t, and the stick or the pad is held down. */
s32 fn_7F07D1D0(MerylAlly* self) {
    if (fn_7F07D180(gSnakeControl, self->mAreas[1],
            self->mAct != fn_7F081D54 && !FirstPersonFlag[0] && (self->mPad->mButtons & kPadDown))) {
        fn_7F07D0AC(self, 0x20000);
        return 1;
    }
    return 0;
}

/* He is in the fifth one. */
s32 fn_7F07D268(MerylAlly* self) {
    return fn_7F07D180(gSnakeControl, self->mAreas[4], self->mAct != fn_7F081EA8 && !FirstPersonFlag[0]) != 0;
}

void fn_7F07D2CC(MerylAlly* self) {
    Vec4 way;
    Vec4 here;
    Vec4 snake;

    snake = gSnakePosition;
    snake.y = gSnakeControl->mGround;
    here = self->mControl.mPosition;
    here.y = self->mControl.mGround;
    VecSubtract(&snake, &here, &way);
    self->mSnakeDistance = VecLength(&way);
    self->mToSnake = way;
    if (gFrames % 120 == 0) {
        self->mWay.mHere = -1;
    }
    self->mWay.mHere = fn_7F1025F8(self->mControl.mMap, &self->mControl.mPosition, self->mWay.mHere);
}

/* The same for the camera of the first view. */
static void AllyFaceCamera(MerylAlly* self) {
    Vec4 way;
    Vec4 camera;

    camera.x = gState->mCameraEye[0];
    camera.y = gState->mCameraEye[1];
    camera.z = gState->mCameraEye[2];
    VecSubtract(&camera, &self->mControl.mPosition, &way);
    VecLength(&way);
    self->mSnakeDistance = 0;
    self->mToSnake = way;
}

void fn_7F07D4AC(MerylAlly* self) {
    s32 turn = AngleWay(self->mControl.mTurn.y, self->mControl.mRotation.y);

    if (turn > 128) {
        turn = 128;
    } else if (turn < -128) {
        turn = -128;
    }
    self->mControl.mTurn.z = turn;
}

static void AllyHide(MerylAlly* self, s32 on) {
    if (on) {
        if (gState->mItem != 13 && gState->mItem != 12 && self->mStealth == NULL) {
            self->mStealth = fn_7F2CF3B4();
        }
    } else {
        if (self->mStealth != NULL) {
            ActorEndIfAlive(self->mStealth);
        }
        self->mStealth = NULL;
    }
}

/* mHideTime goes to 0: from above she is seen again then, from below she goes. */
static void AllyCountHideTime(MerylAlly* self) {
    if (self->mHideTime != 0) {
        if (self->mHideTime > 0) {
            if (--self->mHideTime == 0 && !fn_7F07D0F4(self, 1)) {
                self->mBody.mObject->mFlags &= ~0x3000;
                AllyHide(self, 0);
            }
        } else {
            if (++self->mHideTime == 0 && fn_7F07D0F4(self, 1)) {
                self->mBody.mObject->mFlags |= 0x3000;
                AllyHide(self, 1);
            }
        }
    }
}

/* With these weapons and items first person stays Snake's. */
#define KEEPS_EYES(weapon, item) \
    ((weapon) == 7 || (weapon) == 5 || (item) == 14 || (item) == 15 || (item) == 21)

/* While first person is held long enough, the picture is what Meryl sees. */
void fn_7F07D638(MerylAlly* self) {
    s32 isHeld = 0;
    s32 isLeft = 0;
    s32 weapon = SnakeStance();
    s32 item = SnakeItemInUse();

    if (gState->mFlags & 0x8000) {
        if (gSnakeStatus & 1) {
            isHeld = 1;
        } else {
            isHeld = 0;
        }
    } else if ((self->mPad->mPressed & kPadR1) || (self->mPad->mButtons & kPadR1)) {
        isHeld = 1;
    }
    if (isHeld) {
        self->mFirstPersonTime++;
    } else {
        self->mFirstPersonTime = 0;
        lbl_805577E8 = 0;
        if (self->x1234_ != NULL) {
            ActorEnd(self->x1234_);
            self->x1234_ = NULL;
        }
        if (self->x1238_ != NULL) {
            self->x1238_ = NULL;
        }
    }
    if (self->mFirstPersonTime == self->mFirstPersonMost - 30 && !KEEPS_EYES(weapon, item)) {
        if (self->x1238_ == NULL && fn_7F191DD8() == 0) {
            self->x1238_ = fn_7F1A74DC(60);
        }
        if (self->x1234_ == NULL) {
            self->x1234_ = fn_7F1A9A28(120, 4, 100, 128, 10);
        }
    }
    if (self->mFirstPersonTime > self->mFirstPersonMost && !KEEPS_EYES(weapon, item)) {
        lbl_805577E8 = 1;
        if (self->x1234_ != NULL && self->mFirstPersonTime >= self->mFirstPersonMost + 30) {
            ActorEnd(self->x1234_);
            self->x1234_ = NULL;
        }
    } else {
        lbl_805577E8 = 0;
    }
    if ((gSnakeStatus & 0x8000) || (gSnakeStatus & 0x200)) {
        lbl_805577E8 = 0;
    }
    AllyCountHideTime(self);
    if (!fn_7F07D0F4(self, 1) && lbl_805577E8) {
        if (isHeld && !lbl_7F470F58 && SnakeItemInUse() != 14 && SnakeItemInUse() != 15 && SnakeItemInUse() != 21) {
            fn_7F07D120(self, 1);
            lbl_80558EF4 = 1;
            lbl_80580780 = 1;
            fn_7F07D118(self, -1);
            AllyHide(self, 1);
            if (gSnakeStatus & 0x40) {
                ButtonsGive(0xF000);
            }
            if (self->mHideTime == 0) {
                self->mBody.mObject->mFlags |= 0x3000;
            }
        }
    } else if (fn_7F07D0F4(self, 1)) {
        if (gSnakeStatus & 0x40) {
            ButtonsGive(0xF043);
        } else {
            ButtonsTake(0xF043);
        }
        if (gFrames % 120 == 0) {
            SoundPlay(0, 63, 0x6D3);
        }
        SnakeActorPtr->mObject->mFlags &= ~0x3000;
        SnakeActorPtr->mObject->mFlags &= ~0x1000;
        ObjectShowInView(SnakeActorPtr->mObject, 0);
        if (!fn_7F07D0F4(self, 4)) {
            fn_7F07DC24(self);
        }
        self->mCamera->mTarget = gSnakePosition;
        self->mCamera->mEye.x = self->mBody.mObject->mParts[12].mMatrix.mRow[3].x;
        self->mCamera->mEye.y = self->mBody.mObject->mParts[12].mMatrix.mRow[3].y;
        self->mCamera->mEye.z = self->mBody.mObject->mParts[12].mMatrix.mRow[3].z;
        self->mCamera->mIsOn = 1;
        gSnakeControl->mStep.x = 0.0f;
        gSnakeControl->mStep.z = 0.0f;
        gSnakeControl->mTurn.y = gSnakeControl->mRotation.y;
        gSnakeControl->mRotation.x = 0;
        gSnakeControl->mRotation.z = 0;
        gSnakeControl->mTurn.x = 0;
        gSnakeControl->mTurn.z = 0;
        if (gState->mFlags & 0x8000) {
            if (!(gSnakeStatus & 1)) {
                isLeft = 1;
            }
        } else if (!(self->mPad->mButtons & kPadR1)) {
            isLeft = 1;
        }
        if (isLeft || !lbl_805577E8) {
            fn_7F07D108(self, 1);
            self->mCamera->mIsOn = 0;
            ButtonsGive(-9);
            AllyHide(self, 0);
            fn_7F07D118(self, 1);
            lbl_805577E8 = 0;
        }
        if (self->mHideTime == 0) {
            self->mBody.mObject->mFlags |= 0x3000;
        } else {
            self->mBody.mObject->mFlags &= ~0x3000;
        }
    }
}

void fn_7F07DC24(MerylAlly* self) {
    Vec4 way;

    VecSubtract(&gSnakePosition, &self->mControl.mPosition, &way);
    self->mControl.mTurn.y = VecYaw(&way);
}

static Vec4 sHand = {20.0f, -370.0f, 60.0f, 0.0f};

/* Where the end of her gun is; nothing is made of it. */
void fn_7F07DC6C(MerylAlly* self) {
    Matrix at;

    TransformSet(&self->mBody.mObject->mParts[4].mMatrix);
    TransformMove(&sHand);
    TransformGet(&at);
}

void fn_7F07DCA8(MerylAlly* self) {
    if (fn_7F07D140(self, 0x100)) {
        fn_7F07D130(self, 0x100);
        if (self->mNextMode < 0) {
            if (self->mOptionE >= 0 && gState->mLife != 0 && !gPlayStopWait) {
                fn_7F07DD44(self);
            }
        } else {
            self->mMode = self->mNextMode;
            self->mModeTime = 0;
        }
    }
}

/* Tells the script how it ended: her life, Mantis's, and where she is. */
void fn_7F07DD44(MerylAlly* self) {
    s32 values[4];
    ScriptArgs args;

    args.mCount = 4;
    args.mValues = values;
    values[0] = self->mTargets[0].mDamage->mLife;
    values[1] = lbl_805577E4;
    values[2] = self->mControl.mPosition.x;
    values[3] = self->mControl.mPosition.z;
    ScriptCall(self->mOptionE, &args);
}

void fn_7F07DDBC(s32 r3, s32 r4) {
}

/* Her last words. */
void fn_7F07DDC0(MerylAlly* self) {
    s32 i;

    SpeechClear();
    if (gState->mLife == 0) {
        return;
    }
    fn_7F07D154(self);
    switch (self->mScene) {
    case 0:
    case 1:
    case 4:
        i = RandomUnsigned(8) % 3 + 11;
        SpeechAddLater(self->mVoices[i], 8);
        SpeechSetLaterText(self->mTexts[i]);
        break;
    case 2:
        SpeechAddLater(self->mVoices[8], 8);
        SpeechSetLaterText(self->mTexts[8]);
        break;
    case 3:
        SpeechAddLater(self->mVoices[3], 8);
        SpeechSetLaterText(self->mTexts[3]);
        break;
    }
}

/* Snake looks at her in first person for too long. */
void fn_7F07DEA4(MerylAlly* self) {
    if (self->mMode == kAllyFollows || self->mMode == kAllyWarns) {
        if (!(gSnakeStatus & 1) || (gSnakeStatus & 0x800)) {
            self->x10ae_ = 0;
        } else if (self->mSnakeDistance <= 4000 && AngleBetween(gSnakeControl->mRotation.y, VecYaw(&self->mToSnake)) > 1800) {
            s16 time = self->x10ae_ + 1;

            self->x10ae_ = time;
            if (time > 150) {
                if (self->x10ac_ < 4) {
                    self->x10ac_++;
                }
                self->x10ae_ = 0;
                fn_7F07CF30(self, fn_7F082170);
            }
        }
    }
}

/* The same with his status bit 0x800. */
void fn_7F07DFA8(MerylAlly* self) {
    if (self->mMode == kAllyFollows || self->mMode == kAllyWarns) {
        if (!(gSnakeStatus & 1) || !(gSnakeStatus & 0x800)) {
            self->x10b2_ = 0;
        } else if (self->mSnakeDistance <= 4000 && AngleBetween(gSnakeControl->mRotation.y, VecYaw(&self->mToSnake)) > 1800) {
            s16 time = self->x10b2_ + 1;

            self->x10b2_ = time;
            if (time > 150) {
                if (self->x10b0_ < 1) {
                    self->x10b0_++;
                }
                self->x10b2_ = 0;
                fn_7F07CF30(self, fn_7F082254);
            }
        }
    }
}

void fn_7F07E0AC(void) {
    if (gPlayStopWait == 0 && gState->mLife != 0) {
        gPlayStopWait = -2;
    }
}

s32 fn_7F07E0E4(void) {
    if (gPlayStopWait == 0 || gPlayStopWait == -2) {
        return 1;
    }
    return 0;
}

/* The sound of her steps, by the ground's kind. */
void fn_7F07E10C(MerylAlly* self) {
    s32 sound;
    s32 frame;
    s32 first, second;
    s32 kind;

    if (self->mControl.mOnGround & 1) {
        sound = 0;
        kind = (s32)self->mControl.mToWalls[0].w & 3;
        first = self->mSteps[kind * 2];
        second = self->mSteps[kind * 2 + 1];
        frame = self->mBody.mMotion->mLayers[0].mFrame;
        switch (self->mBody.mMotion->mLayers[0].mNumber) {
        case 1:
            if (frame == 0) {
                sound = second;
            } else if (frame == 69) {
                sound = first;
            }
            break;
        case 26:
            if (frame == 0) {
                sound = first;
            } else if (frame == 22) {
                sound = second;
            }
            break;
        }
        if (sound != 0) {
            SoundPlayAt(sound, &self->mControl.mPosition, 1);
        }
    }
}

void fn_7F07E1D4(MerylAlly* self) {
    s32 more;

    if (self->mMode != kAllyFollows && self->mMode != kAllyWarns) {
        more = 0;
    } else {
        more = self->x10ac_ * 5;
    }
    self->mLighting.mPower[0] += more;
}

void fn_7F07E230(MerylAlly* self) {
    Target* target;
    s32 i;

    for (i = kFigureTargets - 1; i >= 0; i--) {
        target = &self->mTargets[i];
        target->mDamage->x00_ = self->mControl.mStep;
        TargetsPushApart(target, lbl_80580B44);
    }
}

void fn_7F07E2A8(MerylAlly* self, s32 time) {
    s32 i;

    fn_7F07D120(self, 2);
    self->mSafeTime = time;
    for (i = kFigureTargets - 1; i >= 0; i--) {
        self->mTargets[i].mFlags &= ~0x13;
    }
}

void fn_7F07E308(MerylAlly* self) {
    s32 i;

    fn_7F07D108(self, 2);
    self->mSafeTime = 0;
    for (i = kFigureTargets - 1; i >= 0; i--) {
        self->mTargets[i].mFlags |= 0x13;
    }
}

void fn_7F07E364(MerylAlly* self) {
    if (self->mSafeTime != 0 && --self->mSafeTime == 0) {
        fn_7F07E308(self);
    }
}

void fn_7F07E3A0(Target* targets) {
    s32 i;

    for (i = kFigureTargets - 1; i >= 0; i--) {
        targets[i].mHit &= ~0x83LL;
        targets[i].mDamage->x10_ = 0;
        targets[i].mDamage->mForce = 0;
        targets[i].mDamage->x00_ = lbl_7F493220;
        targets[i].mKind = 0;
    }
}

/* Her head and her arms go up and down with what she aims at: 1: Snake, 2: the camera. */
static void AllyAim(MerylAlly* self, s32 what) {
    Vec4 way;
    Vec4 at;
    Vec4 from;
    Vec4 side;
    s32 pitch;

    if (what == 1) {
        at.x = SnakeActorPtr->mObject->mParts[11].mMatrix.mRow[3].x;
        at.y = SnakeActorPtr->mObject->mParts[11].mMatrix.mRow[3].y;
        at.z = SnakeActorPtr->mObject->mParts[11].mMatrix.mRow[3].z;
    } else if (what == 2) {
        at.x = gState->mCameraEye[0];
        at.y = gState->mCameraEye[1] + 1000;
        at.z = gState->mCameraEye[2];
    }
    from.x = self->mBody.mObject->mParts[11].mMatrix.mRow[3].x;
    from.y = self->mBody.mObject->mParts[11].mMatrix.mRow[3].y;
    from.z = self->mBody.mObject->mParts[11].mMatrix.mRow[3].z;
    VecSubtract(&at, &from, &way);
    side.z = SqrtAbs(way.x * way.x + way.z * way.z);
    side.x = way.y;
    pitch = -VecYaw(&side);
    if (pitch < -0x800) {
        pitch += 0x1000;
    }
    self->mTurns[12].x = EaseBy4(self->mTurns[12].x, pitch);
    if (what != 0) {
        from.x = self->mBody.mObject->mParts[4].mMatrix.mRow[3].x;
        from.y = self->mBody.mObject->mParts[4].mMatrix.mRow[3].y;
        from.z = self->mBody.mObject->mParts[4].mMatrix.mRow[3].z;
        VecSubtract(&at, &from, &way);
        side.z = SqrtAbs(way.x * way.x + way.z * way.z);
        side.x = way.y;
        pitch = -VecYaw(&side);
        if (pitch < -0x800) {
            pitch += 0x1000;
        }
        self->mTurns[4].x = EaseFBy4(self->mTurns[4].x, pitch);
        self->mTurns[8].x = EaseFBy4(self->mTurns[8].x, pitch);
    }
}

/* She takes up her gun. */
void fn_7F07E680(MerylAlly* self, s32 time) {
    if (time == 0) {
        fn_7F07D108(self, 0x1000);
        fn_7F07CF50(self, 0, 4);
        fn_7F07CFA4(self, 2, 4, 0x1FFE);
        self->mShootStep = 1;
        fn_7F07D154(self);
    }
    fn_7F07D2CC(self);
    self->mControl.mTurn.y = VecYaw(&self->mToSnake);
    if (time == 100) {
        fn_7F07CF30(self, fn_7F07E960);
    }
}

/* She may shoot at the camera (a guess): in the second scene, when nothing else goes on. */
static s32 AllyMayTease(MerylAlly* self) {
    s32 result = 0;
    s32 isFirst = !(self->x123c_ & 1);
    s32 isNear = self->mSnakeDistance < 3000;
    s32 isUsual = (gSnakeStatus & 1) == 0;
    s32 isSeen = !fn_7F07D0F4(self, 1);
    s32 isOut = ChannelsMissPoint(&self->mControl.mPosition, 0);
    s32 isScene = self->mScene == 2;

    if (isFirst && isNear && isUsual && isSeen && isOut && isScene && !lbl_805577E8) {
        result = 1;
    }
    return result;
}

/* What both kinds of shooting begin with. 1: she does something else now. */
static s32 AllyShootBegin(MerylAlly* self, s32 time, s32 atCamera) {
    if (time == 0) {
        fn_7F07CF50(self, 0, 4);
        fn_7F07CFA4(self, 2, 4, 0x1FFE);
        self->mShootStep = 1;
        fn_7F07D154(self);
        if (atCamera) {
            self->x1240_ = 0;
            self->x123c_ &= ~4;
        } else {
            self->mShotsUntil = (u32)Random() % 3 + 1;
        }
    }
    if (atCamera) {
        AllyFaceCamera(self);
    } else {
        fn_7F07D2CC(self);
    }
    if (self->mSnakeDistance > 3000) {
        fn_7F07CF30(self, fn_7F082690);
        fn_7F07CFA4(self, 0, 4, 0);
        fn_7F07D0BC(self);
        return 1;
    }
    if (self->mShots == 0) {
        fn_7F07CF30(self, fn_7F07ED2C);
        return 1;
    }
    if (atCamera) {
        AllyAim(self, 2);
    } else {
        AllyAim(self, 1);
    }
    return 0;
}

/* Shoots at Snake: aims for 32 frames, then a shot. */
void fn_7F07E960(MerylAlly* self, s32 time) {
    s32 bits;

    if (AllyShootBegin(self, time, 0)) {
        return;
    }
    bits = 1;
    switch (self->mShootStep) {
    case 1:
        if (++self->mStep > 32) {
            fn_7F07CFA4(self, 3, 4, 0x1FFE);
            bits |= 2;
            self->mShootStep = 2;
            self->mShots--;
            self->mStep = 0;
        }
        break;
    default:
        if (fn_7F07D158(self)) {
            fn_7F07CFA4(self, 2, 4, 0x1FFE);
            self->mShootStep = 1;
            self->mStep = 0;
            if (AllyMayTease(self) && self->mShots >= self->mShotsUntil && !(Random() & 3)) {
                fn_7F07CF30(self, fn_7F07EA88);
                return;
            }
        }
        break;
    }
    self->mGunBits = bits;
    self->mControl.mTurn.y = VecYaw(&self->mToSnake);
}

#define CAMERA_EYE(at)                  \
    at.x = gState->mCameraEye[0];       \
    at.y = gState->mCameraEye[1];       \
    at.z = gState->mCameraEye[2]

/* Shoots at the camera. */
void fn_7F07EA88(MerylAlly* self, s32 time) {
    s32 bits;
    s32 mayTease;
    Vec4 at;

    if (AllyShootBegin(self, time, 1)) {
        return;
    }
    bits = 1;
    switch (self->mShootStep) {
    case 1:
        if (++self->mStep > 50) {
            mayTease = AllyMayTease(self);
            fn_7F07CFA4(self, 3, 4, 0x1FFE);
            bits |= 0x10;
            self->mShootStep = 2;
            self->mShots--;
            self->mStep = 0;
            self->x1240_++;
            if (mayTease && self->x1240_ >= self->mShotsUntil) {
                CAMERA_EYE(at);
                ActorLink(self, fn_7F21E1A0(0, 0));
                self->x123c_ |= 3;
                self->mShotWait = 240;
                SoundPlayAt(0x206, &at, 1);
            } else if (!mayTease) {
                self->x123c_ |= 4;
            }
        }
        break;
    default:
        if (fn_7F07D158(self)) {
            fn_7F07CFA4(self, 2, 4, 0x1FFE);
            self->mShootStep = 1;
            self->mStep = 0;
            if (self->x123c_ & 5) {
                fn_7F07CF30(self, fn_7F07E960);
                if (!(self->x123c_ & 4)) {
                    CAMERA_EYE(at);
                    SoundPlayAt(0x209, &at, 1);
                    SoundPlay(0, 63, 0x6B5);
                }
                self->x123c_ &= ~4;
                return;
            }
        }
        break;
    }
    self->mGunBits = bits;
    self->mControl.mTurn.y = VecYaw(&self->mToSnake);
}

/* Loads her gun again. */
void fn_7F07ED2C(MerylAlly* self, s32 time) {
    if (time == 0) {
        fn_7F07CFA4(self, 0, 4, 0);
        fn_7F07CF50(self, 4, 4);
        fn_7F07D0BC(self);
        self->mShots = 7;
    }
    if (time == 185) {
        SoundPlayAt(0x43, &self->mControl.mPosition, 1);
    }
    if (time == 244) {
        SoundPlayAt(0x2F, &self->mControl.mPosition, 1);
    }
    if (fn_7F07D16C(self)) {
        fn_7F07CF30(self, fn_7F07E960);
    }
}

/* Is hit and stays on her feet. */
void fn_7F07EDDC(MerylAlly* self, s32 time) {
    MerylAct next;

    if (time == 0) {
        s32 motion = 6;

        if (gFrames & 1) {
            motion = 5;
        }
        self->mBody.mMotion->mLayers[0].mNumber = -1;
        fn_7F07CF50(self, motion, 4);
    }
    if (fn_7F07D16C(self)) {
        switch (self->mMode) {
        case kAllyFollows:
        case kAllyWarns:
            next = fn_7F082E80;
            break;
        case kAllyPossessed:
            next = fn_7F082690;
            break;
        case kAllyShootsHerself:
            next = fn_7F0829BC;
            break;
        default:
            next = fn_7F082350;
            break;
        }
        if (next != NULL) {
            fn_7F07CF30(self, next);
        }
    }
}

/* Sinks down. */
void fn_7F07EECC(MerylAlly* self, s32 time) {
    if (time == 0) {
        fn_7F07E2A8(self, 0);
        fn_7F07CFA4(self, 0, 4, 0);
        if (self->mHolder != NULL) {
            self->mHolder->mFlags |= 1;
            fn_7F07D130(self, 4);
        }
        self->mHeldFlags |= kHeldEnds;
        switch (self->mHurtKind) {
        case 2:
            fn_7F07CF50(self, 43, 4);
            break;
        case 0:
            fn_7F07CF50(self, 31, 4);
            break;
        case 3:
            fn_7F07CF50(self, 44, 4);
            break;
        default:
            fn_7F07CF50(self, 7, 4);
            break;
        }
    }
    if (self->mControl.mHeight < 500.0f) {
        self->mShakeStrength = 1;
    }
    switch (self->mHurtKind) {
    case 2:
        if (time == 44) {
            SoundPlayAt(0x51, &self->mControl.mPosition, 1);
        }
        if (time == 100) {
            SoundPlayAt(0x33, &self->mControl.mPosition, 1);
        }
        break;
    case 0:
        if (time == 102) {
            SoundPlayAt(0x51, &self->mControl.mPosition, 1);
        }
        if (time == 157) {
            SoundPlayAt(0x33, &self->mControl.mPosition, 1);
        }
        break;
    case 3:
        if (time == 45) {
            SoundPlayAt(0x51, &self->mControl.mPosition, 1);
        }
        if (time == 88) {
            SoundPlayAt(0x33, &self->mControl.mPosition, 1);
        }
        break;
    default:
        if (time == 88) {
            SoundPlayAt(0x33, &self->mControl.mPosition, 1);
        }
        break;
    }
    if (fn_7F07D16C(self)) {
        self->mHeldFlags &= ~kHeldEnds;
        self->mFall = 3;
        fn_7F07CF30(self, fn_7F07F4F4);
    }
}

#define TARGETS_LIE(self, i)                            \
    self->mLies = 1;                                    \
    for (i = kFigureTargets - 1; i >= 0; i--) {         \
        self->mTargets[i].mFlags |= 0x20;               \
    }

/* Is knocked over. */
void fn_7F07F0E8(MerylAlly* self, s32 time) {
    s32 i;

    if (time == 0) {
        fn_7F0B1F08(self->mTargets, 0x13);
        TargetClearFlagsCopy(self->mTargets, 0x80000);
        if (self->mHurtKind == 1) {
            fn_7F07CF50(self, 9, 4);
        } else {
            fn_7F07CF50(self, 9, 4);
        }
        fn_7F07E2A8(self, 0);
        SoundPlayAt(0x6BE, &self->mControl.mPosition, 1);
        if (self->mTargets[0].mDamage->mLife <= 0) {
            fn_7F07D120(self, 8);
            if (self->mScene == 2 || self->mScene == 3) {
                fn_7F07DDC0(self);
            }
        }
    }
    if (fn_7F07D16C(self)) {
        fn_7F07CF30(self, fn_7F07F4F4);
        self->mFall = 1;
        return;
    }
    if (self->mControl.mHeight < 500.0f) {
        TARGETS_LIE(self, i)
    }
    if (time == 39) {
        SoundPlayAt(0x33, &self->mControl.mPosition, 1);
    }
    if (time == 77) {
        SoundPlayAt(0x33, &self->mControl.mPosition, 1);
    }
}

/* Is thrown down by Snake. */
void fn_7F07F250(MerylAlly* self, s32 time) {
    Target* target;
    s32 i;

    if (time == 0) {
        fn_7F07CF50(self, 13, 4);
        self->mControl.mTurn.y = gSnakeControl->mTurn.y + 0x800;
        fn_7F07E2A8(self, 0);
        fn_7F07D120(self, 0x4000);
    }
    if (self->mControl.mHeight < 500.0f && time == 50) {
        self->mLies = 1;
        for (i = kFigureTargets - 1; i >= 0; i--) {
            target = &self->mTargets[i];
            target->mFlags |= 0x20;
        }
        target->mDamage->mLife -= 17;
        target->mDamage->x16_ -= 34;
    }
    if (time == 55) {
        SoundPlayAt(0x33, &self->mControl.mPosition, 1);
        if (self->mTargets[0].mDamage->mLife <= 0) {
            fn_7F07D120(self, 8);
            if (self->mScene == 2 || self->mScene == 3) {
                fn_7F07DDC0(self);
            } else {
                SoundPlayAt(0x6BE, &self->mControl.mPosition, 1);
            }
            gState->x15dc_ = 5;
            PlayEnd(self);
        } else {
            SoundPlayAt(0x6BD, &self->mControl.mPosition, 1);
        }
    }
    if (self->mTargets[0].mDamage->x16_ <= 0) {
        fn_7F07D120(self, 0x8000);
    }
    if (fn_7F07D16C(self)) {
        fn_7F07CF30(self, fn_7F07F4F4);
        self->mFall = 2;
    }
}

/* Falls while the game's status says so (0x20). */
void fn_7F07F404(MerylAlly* self, s32 time) {
    s32 i;

    if (time == 0) {
        fn_7F07CF50(self, 31, 4);
        fn_7F07E2A8(self, 0);
    }
    if (self->mControl.mHeight < 500.0f) {
        TARGETS_LIE(self, i)
    }
    if (fn_7F07D16C(self)) {
        fn_7F07CF30(self, fn_7F07F4F4);
        self->mFall = 1;
        self->mTargets[0].mDamage->x16_ = 0;
        return;
    }
    if (time == 102) {
        SoundPlayAt(0x51, &self->mControl.mPosition, 1);
    }
    if (time == 157) {
        SoundPlayAt(0x33, &self->mControl.mPosition, 1);
    }
}

/* Lies on the floor until she gets up again (fn_7F07F98C). mStep: for how long; 300: she is out. */
void fn_7F07F4F4(MerylAlly* self, s32 time) {
    s32 motion;
    s32 i;

    if (time == 0) {
        fn_7F07E2A8(self, 0);
        self->mHeldFlags &= ~kHeldEnds;
        if (fn_7F07D0F4(self, 0x100) || self->mMode == kAllyShootsHerself) {
            gAllyFalls++;
        }
        fn_7F07D0AC(self, 1);
        fn_7F07D120(self, 4);
        switch (self->mHurtKind) {
        case 2:
            motion = 39;
            self->mHurtKind = -1;
            break;
        case 0:
        case 1:
        case 3:
            self->mFall = 1;
            motion = 10;
            self->mHurtKind = -1;
            break;
        case 4:
            self->mControl.mRotation.y += 0x800;
            self->mControl.mRotation.y &= 0xFFF;
            self->mControl.mTurn.y = self->mControl.mRotation.y;
            self->mHurtKind = -1;
        default:
            switch (self->mFall) {
            case 1:
                motion = 10;
                break;
            case 2:
                motion = 14;
                break;
            case 3:
            default:
                motion = 8;
                break;
            }
            break;
        }
        if (self->mScene == 3) {
            fn_7F07E2A8(self, 0);
        }
        fn_7F07CFF4(self, motion);
        if (self->mTargets[0].mDamage->x16_ <= 0) {
            self->mTargets[0].mDamage->x16_ = gState->mMaxLife;
            if (self->mTargets[0].mDamage->mLife > 0) {
                if (self->mMarks != NULL) {
                    if (self->x1214_ || lbl_80558F10) {
                        if (self->mMarksKind != 0x20000006) {
                            self->mMarksKind = 0x20000006;
                            fn_7F22DA88(self->mMarks, self->mMarksKind);
                        }
                    } else {
                        self->mMarksKind = 0x20000005;
                        fn_7F22DA88(self->mMarks, self->mMarksKind);
                    }
                }
                self->mStep = 300;
            }
            fn_7F07D120(self, 0x1000);
            for (i = kFigureTargets - 1; i >= 0; i--) {
                self->mTargets[i].mFlags |= 0x100;
            }
            if (self->mTargets[0].mDamage->mLife > 0 && (!self->x1214_ || !lbl_80558F10)) {
                SoundPlayAt(0x6BF, &self->mControl.mPosition, 1);
            }
        } else {
            self->mStep = 30;
        }
        if (self->mTargets[0].mDamage->mLife <= 0) {
            fn_7F07D120(self, 8);
            if (self->mScene < 2 || self->mScene == kAllyScene4) {
                SpeechClear();
                if (gState->mLife != 0) {
                    i = RandomUnsigned(8) % 3 + 11;
                    SpeechAddLater(self->mVoices[i], 8);
                    SpeechSetLaterText(self->mTexts[i]);
                }
            }
            fn_7F07CF30(self, fn_7F080D44);
            return;
        }
    }
    if (self->mControl.mPosition.y - self->mControl.mGround < 500.0f) {
        self->mShakeStrength = 1;
    }
    if (time == 20) {
        fn_7F07D108(self, 0x4000);
    }
    fn_7F07D130(self, 1);
    fn_7F07E308(self);
    if (self->mStep == 300 || fn_7F07D0F4(self, 0x1000)) {
        fn_7F081C4C(&self->mControl.mPosition);
    }
    if (fn_7F07D140(self, 0x40000)) {
        fn_7F07D130(self, 0x40000);
        fn_7F07D108(self, 0x1000);
    }
    if (self->mMode == kAllyShootsHerself && fn_7F07D0F4(self, 0x1000)) {
        fn_7F07D120(self, 0x800);
        return;
    }
    if ((self->mScene == 2 || self->mScene == 3) && self->mStep == 300) {
        fn_7F07D130(self, 0x40000);
        return;
    }
    if (time >= self->mStep) {
        self->mMarksKind = 0x60000000;
        fn_7F22DA88(self->mMarks, self->mMarksKind);
        fn_7F07D130(self, 1);
        fn_7F07D108(self, 0x1000);
        self->x1214_ = 0;
        fn_7F07CF30(self, fn_7F07F98C);
        for (i = kFigureTargets - 1; i >= 0; i--) {
            self->mTargets[i].mFlags &= ~0x100;
        }
    }
}
