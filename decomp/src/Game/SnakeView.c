#include "Engine/Channel.h"
#include "Engine/Ease.h"
#include "Engine/GameState.h"
#include "Engine/Matrix.h"
#include "Engine/Object.h"
#include "Engine/Script.h"
#include "Engine/System.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/AimTarget.h"
#include "Game/CameraWork.h"
#include "Game/GameTask.h"
#include "Game/Ground.h"
#include "Game/HitEffects.h"
#include "Game/HudFlags.h"
#include "Game/Items.h"
#include "Game/JeepSnake.h"
#include "Game/MapBoxes.h"
#include "Game/MotionSounds.h"
#include "Game/QuickChange.h"
#include "Game/ScriptPlace.h"
#include "Game/Situation.h"
#include "Game/Snake.h"
#include "Game/SnakeLook.h"
#include "Game/SnakeOrder.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"
#include "Game/TimeBomb.h"
#include "Game/Torture.h"
#include "Game/WeaponUse.h"
#include "Sdk/MTX.h"

/* The first part of what Snake's acts have in common (the file goes on after it, up to 7F2BB3F4): his motions' frames, the first person,
 * the camera at a corner, the walls he leans on, the box around him. */

#define NOWHERE 1000000.0f          /* above and below everything */
#define SNAKE_PARTS 21
#ifdef __MWERKS__
#define ABS(x) __abs(x)
#else
#define ABS(x) __builtin_abs(x)
#endif
#define ANGLE_OF_RADIANS (2048.0f / 3.14159265f)

enum { kItemDisguise = 6, kItemCigarettes = 17, kItemTimeBomb = 27 };     /* of gItemNames; 6 has no name there (a guess, see Game/SnakeSteps.c) */
enum { kSnakeHead = 12 };           /* a part of him; a guess */
enum { kWallNoLeaning = 0x400 };    /* ControlWall.mFlags (a guess) */

/* Turns two cameras off when the first person ends, once the game goes on. */
typedef struct EyeSwitch {
    Actor mActor;                   /* 0x00 */
    Camera* mFirst;                 /* 0x30 */
    Camera* mSecond;                /* 0x34 */
    u8 x38_[4];
    s32 mWaits;                     /* 0x3C  they stay on */
    s32 x40_;                       /* 0x40  not 0: nobody changes mWaits any more */
} EyeSwitch;
CHECK_SIZEOF(EyeSwitch, 0x44);

extern EyeSwitch* lbl_80580768;
extern Vec4 lbl_80580860;           /* where FindWall looked to last, */
extern Vec4 lbl_80580870;           /* and from where */

extern s16* lbl_7F485B90[22];       /* the numbers of his motions by weapon, */
extern s16* lbl_7F485C7C[22];       /* more of them, or NULL, */
extern s16 lbl_7F485BE8[], lbl_7F485BF8[];          /* two sets of these for weapon 1 */
extern s16 lbl_7F485CD4[];          /* and those that are the same with all */
extern Vec4 lbl_7F485DB8;           /* his eyes in the jeep, seen from the gun */

void SnakeRiseAct(SnakeActor* self, s32 time);

s32 SnakeFramePassed(SnakeActor* self, s32 frame) {
    return MotionPassed(self->mBody.mMotion->mLayers, frame * 5);
}

s32 SnakeHighFramePassed(SnakeActor* self, s32 frame) {
    return MotionPassed(&self->mBody.mMotion->mLayers[1], frame * 5);
}

f32 SnakeMotionPart(SnakeActor* self) {
    MotionLayer* layer = self->mBody.mMotion->mLayers;

    return layer->mTime / layer->mLength;
}

void SnakePartPlace(SnakeActor* self, s32 part, Vec4* to) {
    MatrixGetPlace(&self->mBody.mObject->mParts[part].mMatrix, to);
}

s32 SnakeIsHidden(SnakeActor* self) {
    return self->mBody.mObject->mFlags & (kObjectNotIn << self->mView);
}

void SnakeSetMotionFile(SnakeActor* self, s32 file) {
    if (file != self->xfb4_) {
        self->mBody.mMotion->mFile = MotionFileGet(file);
        fn_7F10E25C(self->mBody.mMotion->mSounds);
        self->mBody.mMotion->mSounds = fn_7F10E19C(self->mBody.mMotion->mLayerCount, file, 0);
        self->mLowMotion = -1;
        self->xfb4_ = file;
        VibrationControlStop(&self->mVibration);
        self->mVibration.mFile = VibrationFileGet(file);
    }
}

void fn_7F290F68(SnakeActor* self) {
    lbl_805808D8->mYaw = -1;
    lbl_805808D8->x14_ = 0;
    SnakeOwnSet(0x80);
}

void fn_7F290FB0(SnakeActor* self, s32 layer) {
    self->mBody.mMotion->mLayers[layer].mFlags |= 2;
}

void fn_7F290FD0(SnakeActor* self, s32 layer) {
    self->mBody.mMotion->mLayers[layer].mFlags &= ~2;
}

void fn_7F290FF0(SnakeActor* self) {
    if (PlayHasStopped() || SnakeSharedHas(0x8000) != 0) {
        HudFlagsSet(0x2F);
        SnakeSharedSet(0x6000000);
        SnakeOwnSet(0x4F00);
        if (SnakeSharedHas(0x8000) != 0) {
            SnakeOwnSet(0x22);
        }
    }
}

void fn_7F29108C(SnakeActor* self, s32 flags, s32 x42c) {
    self->mStatus |= 0x80;
    if (flags >= 0) {
        lbl_80580B64->x434_ = flags;
    }
    if (x42c >= -1) {
        lbl_80580B64->x42c_ = x42c;
    }
}

void SnakeOrderAdd(SnakeOrder* order, s32 number, SnakeOrderFunc run, SnakeAct act) {
    order->mNumber = number;
    order->mRun = run;
    order->mAct = act;
    order->mNext = lbl_80580ADC.mNext;
    lbl_80580ADC.mNext = order;
}

void SnakeTriggerAdd(SnakeTrigger* trigger, SnakeTriggerFunc ask) {
    trigger->mAsk = ask;
    trigger->mNext = lbl_80580AD4.mNext;
    lbl_80580AD4.mNext = trigger;
}

void SnakeTriggerRemove(SnakeTrigger* trigger) {
    SnakeTrigger* before = NULL;
    SnakeTrigger* now;

    for (now = &lbl_80580AD4; now != NULL; now = now->mNext) {
        if (now == trigger) {
            before->mNext = trigger->mNext;
            return;
        }
        before = now;
    }
}

static void EyeSwitchUpdate(EyeSwitch* self) {
    if (gPause == 0) {
        if (!self->mWaits) {
            if (self->mFirst->mIsOn == 1 || self->mSecond->mIsOn == 1) {
                self->mFirst->mIsOn = 0;
                self->mSecond->mIsOn = 0;
                ViewChange(0);
            }
        }
        ActorAddFlags(self, kActorPaused);
    }
}

void* NewEyeSwitch(Camera* first, Camera* second, s32 r5) {
    EyeSwitch* self = ActorNew(10, 0x2000, sizeof(EyeSwitch), 0xFE);

    ActorSetFuncs(self, (ActorFunc)EyeSwitchUpdate, NULL);
    self->mActor.mFlags |= 0x80;
    self->mActor.mSibling = NULL;
    self->mActor.mOwner = NULL;
    self->mActor.mChild = NULL;
    self->mActor.mMessage = ActorDefaultMessage;
    self->mFirst = first;
    self->mSecond = second;
    self->mWaits = first->mIsOn != 0 || r5 != 0;
    self->x40_ = r5;
    lbl_80580768 = self;
    return self;
}

void EyeSwitchWait(void) {
    if (lbl_80580768->x40_ == 0 && lbl_80580768 != NULL) {
        lbl_80580768->mWaits = 1;
        ActorClearFlags(lbl_80580768, kActorPaused);
    }
}

void EyeSwitchGo(void) {
    if (lbl_80580768->x40_ == 0 && lbl_80580768 != NULL) {
        lbl_80580768->mWaits = 0;
        ActorClearFlags(lbl_80580768, kActorPaused);
    }
}

void fn_7F291320(void) {
    lbl_7F485C7C[1] = lbl_7F485BE8;
}

void fn_7F291338(void) {
    lbl_7F485C7C[1] = lbl_7F485BF8;
}

void SnakeEyesOn(SnakeActor* self) {
    if (lbl_805594B8) {
        self->mBody.mObject->mFlags |= 0x3000;
    } else {
        SnakeSharedSet(1);
        self->xb10_ = self->mEye;
        FirstPersonPitch[0].x = self->mLook.x = self->mSlope;
        if (FirstPersonFlag[0] == 0) {
            fn_7F29015C(self, -6);
        }
        FirstPersonFlag[0] = 1;
        if (self->mEyeCameras[0]->mIsOn == 0) {
            ViewChange(self->mEyeCameras[0]->mView);
            SnakeSharedSet(0x6000000);
            if (SnakeStatus(0, 0x8000000000000002LL) != 0) {
                self->mBody.mObject->mFlags |= kObjectNotIn << self->mView;
            }
        }
        self->mEyeCameras[0]->mIsOn = 1;
        EyeSwitchWait();
        self->mLook.y = self->mLook.w = self->mControl.mRotation.y;
        fn_7F03C1BC(&self->mMark, 2);
    }
}

void SnakeEyesOff(SnakeActor* self) {
    SnakeSharedClear(1);
    SnakeOwnClear(4);
    self->mLook.x = self->mSlope;
    if (SnakeSharedHas(2) == 0) {
        if (FirstPersonFlag[0] == 1) {
            fn_7F29015C(self, 2);
        }
        FirstPersonFlag[0] = 0;
        if (SnakeOwnHas2(0x2000) != 0) {
            CameraSetBlend(self->mEyeCameras[0], 5, 6, 0, 0);
            CameraSetBlend(self->mEyeCameras[2], 5, 6, 0, 0);
            SnakeOwnClear2(0x2000);
        }
        EyeSwitchGo();
        fn_7F03C1CC(&self->mMark, 2);
    }
}

void SnakeForcedEyesOn(SnakeActor* self) {
    if (SnakeSharedHas(2) == 0) {
        if (FirstPersonFlag[0] == 0) {
            fn_7F29015C(self, -6);
        }
        FirstPersonFlag[0] = 1;
        ViewChange(self->mEyeCameras[0]->mView);
        EyeSwitchWait();
        self->mEyeCameras[0]->mIsOn = 1;
        SnakeSharedClear(1);
        SnakeSharedSet(2);
        SnakeOwnSet(0x10);
        SnakeStopTurning(self);
        fn_7F03C1BC(&self->mMark, 2);
    }
}

void SnakeForcedEyesOff(SnakeActor* self) {
    if (SnakeSharedHas(2) != 0) {
        if (FirstPersonFlag[0] == 1) {
            fn_7F29015C(self, 2);
        }
        FirstPersonFlag[0] = 0;
        EyeSwitchGo();
        SnakeSharedClear(3);
        SnakeOwnClear(4);
        SnakeOwnSet(0x10);
        SnakeStopTurning(self);
        fn_7F03C1CC(&self->mMark, 2);
    }
}

void SnakeLeanReset(SnakeActor* self) {
    self->mLeanTime = 0;
    SnakeSharedClear(0x20000000);
    SnakeSharedClear(0x40);
    lbl_80580B08[0] = -1;
    self->xf44_ = 474;
    fn_7F02406C(&self->mControl);
}

void SnakeSetUnhurt(SnakeActor* self, s32 frames) {
    self->mUnhurt = frames;
    TargetForget(&self->mTarget);
    self->mTouched.mHit = 0;
    if (SnakeOwnHas(0x100000000000000LL) == 0) {
        SnakeSharedSet(0x10000000000LL);
        if (self->xffc_ != NULL) {
            self->xffc_();
        }
    }
}

void SnakeEndUnhurt(SnakeActor* self) {
    SnakeOwnClear(0x100000000000000LL);
    SnakeSharedClear(0x10000000000LL);
    self->mUnhurt = 0;
}

void SnakeSendMessage(s32 to, s32* words, s32 count) {
    Message message;

    message.mTo = to;
    message.mWords = words;
    message.mWordCount = count;
    MessageSend(&message);
}

void SnakeTellScript(SnakeActor* self, s32 kind, s32 time, s32 isDone) {
    ScriptArgs args;
    s32 values[8];
    SnakeWork* work = lbl_805808D8;
    s32 hasEnded = 0;
    s32 tells = 0;

    if (work->mScript != 0) {
        if (!isDone) {
            if (time == 0 || work->mScriptFlags & 1) {
                tells = 1;
            }
        } else if (work->mScriptFlags & 2) {
            tells = 1;
            hasEnded = 1;
        }
    }
    if (tells == 1) {
        s32 name;
        s32 script, flags;

        if (time == 0) {
            name = 0x88DD18;
        } else if (isDone) {
            name = 0x346D94;
        } else {
            name = 0x1B31BE;
        }
        args.mValues = values;
        args.mCount = 6;
        values[0] = self->mControl.mPosition.x;
        values[1] = self->mControl.mPosition.y;
        values[2] = self->mControl.mPosition.z;
        values[3] = time;
        values[4] = kind;
        values[5] = name;
        script = work->mScript;
        flags = work->mScriptFlags;
        if (isDone) {
            SnakeForgetScript();
        }
        if (flags & 0x10) {
            GameScriptRunInPlay((char*)script, &args);
        } else {
            GameScriptCallInPlay(script, &args);
        }
    }
    if (!hasEnded) {
        hasEnded = work->mDoneScript;   /* from here on the script to call */
        if (hasEnded != 0 && isDone && (work->x20_ < 0 || work->x20_ == work->x0_)) {
            SnakeForgetScript();
            args.mValues = values;
            args.mCount = 5;
            values[0] = kind;
            values[1] = work->mArgs[0];
            values[2] = work->mArgs[1];
            values[3] = work->mArgs[2];
            values[4] = work->mArgs[3];
            GameScriptCallInPlay(hasEnded, &args);
        }
    }
}

void SnakeForgetScript(void) {
    lbl_805808D8->mScript = 0;
    lbl_805808D8->mScriptFlags = 0;
    lbl_805808D8->mDoneScript = 0;
    lbl_805808D8->x20_ = -1;
}

void SnakeFindGround(SnakeActor* self) {
    s32 found = fn_7F106A30(self->mControl.mMap, &self->mControl.mPosition, self->mControl.xc0_, self->mControl.xb4_);

    if (found) {
        fn_7F106FC0(&self->mControl.mGround);
        fn_7F106DDC(self->mControl.mFloor, self->mControl.mGroundKinds);
    }
    if (!(found & 1)) {
        self->mControl.mGround = -NOWHERE;
    }
    if (!(found & 2)) {
        self->mControl.mAbove = NOWHERE;
    }
    self->mControl.mFound = found;
}

void SnakeLetGo(SnakeActor* self) {
    if (self->mHeld != NULL) {
        self->mHeld->xc_ |= 1;
        self->mHeld = NULL;
        self->mTarget.mHit &= ~2LL;
        self->x87c_ = 0;
        self->mControl.mFlags &= ~0x40;
    }
}

void SnakeBonesReach(SnakeActor* self, f32* front, f32* back, s32 bones) {
    Matrix turned;
    Vec4 place, along, middle;
    Vec4 way = {0.0f, 0.0f, 1.0f, 0.0f};
    Angles turn;
    s32 i;
    ObjectPart* part;
    f32 length;

    turn.x = self->mSlope;
    turn.y = turn.z = 0;
    TransformMake(&lbl_7F493220, &turn);
    TransformDirections(&way, &way, 1);
    part = self->mBody.mObject->mParts;
    MTX44Transpose(&self->mBody.mObject->mMatrix, &turned);
    MatrixGetPlace(&self->mBody.mObject->mMatrix, &middle);
    turned.mRow[3].x = 0.0f;
    turned.mRow[3].y = 0.0f;
    turned.mRow[3].z = 0.0f;
    TransformSet(&turned);
    if (front != NULL) {
        *front = 0.0f;
    }
    if (back != NULL) {
        *back = 0.0f;
    }
    for (i = 0; i < SNAKE_PARTS; i++, part++) {
        if (bones >> i & 1) {
            MatrixGetPlace(&part->mMatrix, &place);
            PSVEC4Subtract(&place, &middle, &place);
            TransformPoints(&place, &place, 1);
            PSVEC4Scale(&way, &along, PSVECDotProduct(&way, &place));
            length = VecLength(&along);
            if (place.z > 0.0f) {
                if (front != NULL && length > *front) {
                    *front = length;
                }
            } else {
                if (back != NULL && length > *back) {
                    *back = length;
                }
            }
        }
    }
}

void SnakeReach(SnakeActor* self, f32* front, f32* back) {
    SnakeBonesReach(self, front, back, 0x1FFFFF);
}

/* How far the stick is pushed, or the strongest of the direction buttons. */
s32 PadPush(Pad* pad) {
    s32 push, other;

    if (pad->mSticks & 4) {
        push = pad->mLeftX - 0x80;
        other = pad->mLeftY - 0x80;
        if (push < 0) {
            push = -push;
        }
        if (other < 0) {
            other = -other;
        }
        if (push < other) {
            push = other;
        }
        if (push >= 1) {
            return 256.0f * (push - 1) / 127.0f;
        }
        return 0;
    }
    push = pad->mPressures[2];
    other = pad->mPressures[3];
    if (push < other) {
        push = other;
    }
    other = pad->mPressures[1];
    if (push < other) {
        push = other;
    }
    other = pad->mPressures[0];
    if (push < other) {
        push = other;
    }
    return push;
}

/* The sound of his clothes when he takes another pose (a guess), once until he takes another. */
static void PoseSound(SnakeActor* self, s32 pose) {
    u64 sounds = 0;

    switch (pose) {
    case 0:
        sounds = SnakeSharedHas(0x10);
        SnakeSharedClear(0x30);
        break;
    case 1:
        sounds = SnakeSharedHas(0x30) == 0;
        SnakeSharedClear(0x20);
        SnakeSharedSet(0x10);
        break;
    case 2:
        SnakeSharedClear(0x10);
        SnakeSharedSet(0x20);
        break;
    }
    if (sounds != 0 && SnakeOwnHas2(0x800) == 0) {
        if (SnakeStatus(0, 0x8000000000000002LL) != 0) {
            SnakeSound(0x58A, &gSnakePosition, 1);
        } else {
            MaterialSound material;
            s32 sound = 8;

            fn_7F114248(&material, 8, 0, self->mBody.mMotion->mStepSounds[0], self->mBody.mMotion->mStepSounds[1]);
            if (material.mSound != 0) {
                sound = material.mSound;
            }
            if (sound != 0xFFFF) {
                SnakeSound(sound, &gSnakePosition, 1);
            }
        }
    }
}

void SnakeSetPose(SnakeActor* self, s32 pose) {
    if (pose == 0 && gState->x15b0_ != 12) {
        gItemsBarred2 &= ~0x8000000LL;
    } else {
        gItemsBarred2 |= 0x8000000LL;
    }
    if (pose != self->xf40_) {
        self->xf40_ = pose;
        self->mHeight = lbl_7F485D54[pose];
        PoseSound(self, pose);
        lbl_80580A90.y = self->mControl.x38_[1] + lbl_7F485D64[pose];
        if (pose != 2) {
            self->mSlope = 0;
            fn_7F02406C(&self->mControl);
        } else {
            fn_7F024068(&self->mControl, 300.0f, 1000.0f);
            SnakeArmsMotion(self, 0);
        }
    }
}

void SnakeSetWeaponMotions(u32 weapon) {
    lbl_80580B64->mMotions = lbl_7F485B90[weapon];
    lbl_80580B64->mMoreMotions = lbl_7F485C7C[weapon];
    lbl_80580B64->x410_ = lbl_7F485CD4;
    SnakeOwnSet(0x40000000000000LL);
}

s32 SnakePushStrength(SnakeActor* self) {
    s32 push = lbl_80580B64->mStickPush;

    if (!(self->mPad->mSticks & 4)) {
        push = push * 2.4f;
    }
    if (push == 0) {
        return 0;
    }
    return push < 180 ? 1 : 2;
}

/* Looks for a wall between two places; the way from the first one on turns as angles say. */
static s32 FindWall(s32 maps, Vec4* at, Vec4* from, const Angles* angles, s32 kinds, s32 mask, s32 r9, f32 length) {
    Vec4 turned, to, end, way, seen;
    s32 hit;

    lbl_80580B64->x3e0_ = NULL;
    lbl_80580B64->mFacedDistance = 10000000.0f;
    TransformMake(at, angles);
    if (0.0f != from->x || 0.0f != from->y || 0.0f != from->z) {
        TransformDirections(from, &turned, 1);
        PSVEC4Add(at, &turned, &to);
        hit = fn_7F10B744(maps, at, &to, kinds, mask, r9);
        if (hit) {
            lbl_80580870 = *at;
            lbl_80580860 = to;
            return hit;
        }
    } else {
        to = *at;
    }
    way.x = way.y = 0.0f;
    way.z = length;
    TransformDirections(&way, &way, 1);
    PSVEC4Add(&to, &way, &end);
    lbl_80580870 = to;
    lbl_80580860 = end;
    hit = fn_7F10B744(maps, &to, &end, kinds, mask, r9);
    if (hit) {
        lbl_80580B64->x3e0_ = &lbl_80580B64->mFacedWall;
        fn_7F10B784(lbl_80580B64->x3e0_, &lbl_80580B64->x3e4_);
        fn_7F10B7C4(&lbl_80580B64->mFacedAt);
        fn_7F10B7A4(&seen);
        lbl_80580B64->mFacedDistance = VecLength(&seen);
    }
    return hit;
}

f32 SnakeNearestTarget(void) {
    f32 nearest = NOWHERE;
    AimTarget* target;

    for (target = AimTargetFirst(); target != NULL; target = target->mNext) {
        if (target->mFlags & 2 && !(target->mFlags & 8)) {
            f32 distance = VecDistance(&target->mMatrix->mRow[3], &gSnakePosition);

            if (distance < nearest) {
                nearest = distance;
            }
        }
    }
    return nearest;
}

s32 SnakeFindWall(s32 maps, Vec4* at, Vec4* from, const Angles* angles, s32 kinds, s32 mask, s32 r9, f32 length) {
    return FindWall(maps, at, from, angles, kinds, mask, r9, length);
}

void fn_7F2924AC(SnakeActor* self) {
    Vec4 eye = self->mControl.mPosition;

    if (SnakeSharedHas(3) == 0) {
        PSVEC4Add(&eye, &self->x4e0_, &eye);
    }
    if (SnakeOwnHas(1) == 0) {
        eye.y = self->mBody.mObject->mParts[kSnakeHead].mMatrix.mRow[3].y;
    }
    self->mEye = eye;
}

void FirstPersonView(SnakeActor* self) {
    Vec4 lean, eye, offset, goal, way, back;
    f32 heights[2];
    Angles turn, eyeTurn;
    f32 length;

    if (SnakeSharedHas(1) != 0) {
        if (SnakeOwnHas(4) != 0) {
            PSVEC4Subtract(&self->mLeanEye, &self->mEye, &lean);
            if (SnakeOwnHas(0x40000000) == 0) {
                if (fn_7F106A30(self->mControl.mMap, &self->mLeanEye, 15, 0x10) & 1) {
                    fn_7F106FC0(heights);
                } else {
                    heights[0] = -NOWHERE;
                }
                lean.y = 0.0f;
                if (AbsF(self->mControl.mGround - heights[0]) < 999.0f) {
                    self->mLean = lean;
                }
                fn_7F297094(self, &self->mLean);
                lbl_805808E8 = lean;
                lbl_805808E8.w = 1.0f;
                SnakeOwnSet2(0x8000);
            }
            self->mEye = self->mLeanEye;
            self->mTarget.mPosition.x = self->mEye.x;
            self->mTarget.mPosition.z = self->mEye.z;
            if (SnakeOwnHas(0x40000000) != 0) {
                self->mTarget.mPosition.y = self->mEye.y;
            }
        } else {
            self->mLean = lbl_7F493220;
        }
        if (SnakeOwnHas(0x400000) == 0) {
            lbl_80580A90.x = self->mEye.x;
            lbl_80580A90.z = self->mEye.z;
            if (SnakeOwnHas(0x40000000) != 0 || SnakeSharedHas(0x800) != 0) {
                lbl_80580A90.y = self->mEye.y;
            }
        }
        if (SnakeIsHidden(self)) {
            turn = self->mLook;
            turn.x -= self->mSlope;
            turn.y = 0;
            if (SnakeOwnHas(0x8000000) != 0) {
                fn_7F297100(self, &turn, kSnakeHead);
                fn_7F297100(self, &turn, 4);
                fn_7F297100(self, &turn, 8);
            } else {
                fn_7F297100(self, &turn, kSnakeHead);
            }
        }
    } else {
        self->mLean = lbl_7F493220;
    }
    gCameraFollowed[0] = self->mEye;
    FirstPersonPitch[0].x = EaseAngleBy4(FirstPersonPitch[0].x, self->mLook.x);
    if (SnakeOwnHas(8) != 0) {
        FirstPersonPitch[0].y = EaseAngleBy4(FirstPersonPitch[0].y, self->mLook.y);
    } else {
        FirstPersonPitch[0].y = self->mLook.y = self->mControl.mRotation.y;
    }
    FirstPersonPitch[0].z = 0;
    if (SnakeSharedHas(0x400000000000LL) != 0 && SnakeSharedHas(1) != 0 && SnakeSharedHas(2) == 0 && self->xf40_ == 2) {
        gCameraFollowed[0].y += 250.0f;
    }
    eye = gCameraFollowed[0];
    if (SnakeSharedHas(1) != 0) {
        if (SnakeSharedHas(2) != 0 && self->mUpperAct == NULL && SnakeOwnHas(0x800000000000000LL) != 0) {
            PSVEC4Add(&eye, &lbl_80580A7C, &eye);
        } else if (JeepSnakeIsThere()) {
            offset = lbl_7F485DB8;
            FirstPersonPitch[0].x += lbl_805596C2;
            eye = lbl_7F47836C;
            FirstPersonPitch[0].x = -(s32)(ANGLE_OF_RADIANS * Atan2F(lbl_7F478384.mRow[2].y, lbl_7F478384.mRow[1].y));
            FirstPersonPitch[0].z = -lbl_7F47837C.z;
            eyeTurn = FirstPersonPitch[0];
            TransformMake(&eye, &eyeTurn);
            fn_7F115684(&offset, JeepSnakeScale(), &offset);
            TransformPoints(&offset, &goal, 1);
            FirstPersonPitch[0].x -= lbl_805596C0;
            if (fn_7F10B744(self->mControl.mMap, &eye, &goal, 15, 4, 4)) {
                fn_7F10B7A4(&way);
                length = VecLength(&way);
                if (length > 100.0f) {
                    VecSetLength(&way, &way, 0.0f, length - 100.0f);
                    PSVEC4Add(&eye, &way, &eye);
                }
            } else {
                eye = goal;
            }
        }
    }
    self->mEyeCameras[0]->mEye = eye;
    if (SnakeSharedHas(1) != 0 && self->mAct == SnakeRiseAct) {
        PSVEC4Scale(&gChannels[0].mCamera.mRow[2], &back, -600.0f);
        PSVEC4Subtract(&self->mEyeCameras[0]->mEye, &back, &self->mEyeCameras[0]->mEye);
    }
}

/* How far the right stick moves a camera to the sides, up and down; not back over the target. */
static void StickShift(Vec4* to, Vec4* eye, Vec4* target, Pad* pad) {
    *to = lbl_7F493220;
    if (pad->mSticks & 2) {
        Vec4 push, way;
        Angles turn;
        f32 along, length, part;

        push.x = -(f32)(pad->mRightX - 0x80);
        push.y = -(f32)(pad->mRightY - 0x80);
        fn_7F28F58C(&push.y, NULL);
        if (AbsF(push.x) < 1.0f) {
            push.x = 1.0f;
        }
        if (AbsF(push.y) < 1.0f) {
            push.y = 1.0f;
        }
        push.x = push.x > 0.0f ? push.x - 1.0f : 1.0f + push.x;
        push.y = push.y > 0.0f ? push.y - 1.0f : 1.0f + push.y;
        push.x *= 8.0f;
        push.y *= 8.0f;
        push.z = 0.0f;
        push.w = 1.0f;
        PSVEC4Subtract(target, eye, &way);
        part = VecLength(&way);
        push.x *= part / 2000.0f;
        push.y *= part / 2000.0f;
        VecToAngles(&way, &turn);
        TransformMake(&lbl_7F493220, &turn);
        TransformPoints(&push, to, 1);
        way.y = 0.0f;
        length = VecLength(&way);
        VecNormalize(&way, &way);
        along = PSVECDotProduct(&way, to);
        if (-along < length) {
            return;
        }
        length *= 0.8f;
        PSVEC4Scale(to, to, AbsF(length / along));
    }
}

static void CornerShift(Vec4* to, FacedView* view, Pad* pad) {
    Vec4 eye, target;

    if (lbl_80580B64->mCornerTime < 60) {
        *to = lbl_7F493220;
    } else {
        target.x = view->mTarget.x;
        target.y = view->mTarget.y;
        target.z = view->mTarget.z;
        eye.x = view->mEye.x;
        eye.y = view->mEye.y;
        eye.z = view->mEye.z;
        StickShift(to, &eye, &target, pad);
    }
}

void fn_7F292FF0(SnakeActor* self) {
    Vec4 shift;
    FacedBox* box;
    Camera* camera;

    if (SnakeOwnHas(0x1000) != 0) {
        box = lbl_80580B64->mFacedBox;
        if (box != NULL) {
            self->mCornerTime++;
            CornerShift(&shift, &box->mView, self->mPad);
            camera = self->mEyeCameras[1];
            camera->mTarget.x = box->mView.mTarget.x;
            camera->mTarget.y = box->mView.mTarget.y;
            camera->mTarget.z = box->mView.mTarget.z;
            camera->mEye.x = box->mView.mEye.x;
            camera->mEye.y = box->mView.mEye.y;
            camera->mEye.z = box->mView.mEye.z;
        }
        return;
    }
    lbl_80580B64->mFacedBox = NULL;
    if (SnakeSharedHas(0x40) != 0) {
        FacedBox* boxes[2];
        s32 count;

        if (++self->mLeanTime == 24) {
            SnakeSharedSet(0x20000000);
        }
        if (SnakeOwnHas2(0x400) == 0) {
            Vec4 at;

            PSVEC4Add(&self->mControl.mPosition, &self->x4e0_, &at);
            count = FacedBoxesAt(self->mControl.mMap, boxes, &at, &self->mControl.mRotation);
        } else {
            count = FacedBoxesAt(self->mControl.mMap, boxes, &self->mControl.mPosition, &self->mControl.mRotation);
        }
        if (count > 0) {
            if (count == 1) {
                lbl_80580B64->mFacedBox = box = boxes[0];
            } else {
                Vec4 middle, way;
                s32 first;
                s32 second;
                s32 firstAngle, secondAngle;

                middle.x = (boxes[0]->mMin.x + boxes[0]->mMax.x) / 2.0f;
                middle.y = 0.0f;
                middle.z = (boxes[0]->mMin.z + boxes[0]->mMax.z) / 2.0f;
                PSVEC4Subtract(&middle, &self->mControl.mPosition, &way);
                first = VecYaw(&way);
                middle.x = (boxes[1]->mMin.x + boxes[1]->mMax.x) / 2.0f;
                middle.y = 0.0f;
                middle.z = (boxes[1]->mMin.z + boxes[1]->mMax.z) / 2.0f;
                PSVEC4Subtract(&middle, &self->mControl.mPosition, &way);
                second = VecYaw(&way);
                firstAngle = AngleBetween(first, self->mControl.mRotation.y);
                secondAngle = AngleBetween(second, self->mControl.mRotation.y);
                if (firstAngle < secondAngle) {
                    box = boxes[1];
                } else {
                    box = boxes[0];
                }
                lbl_80580B64->mFacedBox = box;
            }
            camera = self->mEyeCameras[1];
            if ((++self->mCornerTime >= 24 || SnakeSharedHas(0x20000000) != 0) && camera->mIsOn == 0) {
                SnakeSharedSet(0x40000000000LL);
                if (box->mFlags & 0x10) {
                    CameraSetBlend(camera, 9, 9, 0, 0);
                } else if (box->mFlags & 0x20) {
                    CameraSetBlend(camera, 0, 0, 0, 0);
                } else if (box->mFlags & 0x40) {
                    CameraSetBlend(camera, 2, 0, 0, 0);
                } else if (box->mFlags & 0x80) {
                    CameraSetBlend(camera, 9, 0, 0, 0);
                } else {
                    CameraSetBlend(camera, 2, 8, 0, 0);
                }
                ViewChange(self->mEyeCameras[1]->mView);
                camera->mIsOn = 1;
            }
            EaseFAllBy16(&self->mCornerEye, &lbl_7F493220, 3);
            EaseFAllBy16(&self->mCornerTarget, &lbl_7F493220, 3);
            CornerShift(&shift, &box->mView, self->mPad);
            camera->mTarget.x = shift.x + (box->mView.mTarget.x + self->mCornerTarget.x);
            camera->mTarget.y = shift.y + (box->mView.mTarget.y + self->mCornerTarget.y);
            camera->mTarget.z = shift.z + (box->mView.mTarget.z + self->mCornerTarget.z);
            camera->mEye.x = box->mView.mEye.x + self->mCornerEye.x;
            camera->mEye.y = box->mView.mEye.y + self->mCornerEye.y;
            camera->mEye.z = box->mView.mEye.z + self->mCornerEye.z;
            return;
        }
    }
    self->mCornerTime = 0;
    if (SnakeSharedHas(0x40000000000LL) != 0) {
        SnakeSharedClear(0x40000000000LL);
        self->mEyeCameras[1]->mIsOn = 0;
        ViewChange(self->mEyeCameras[1]->mView);
        self->mCornerTarget = lbl_7F493220;
        self->mCornerEye = lbl_7F493220;
    }
}

s32 CornerHasView(s32 way) {
    FacedBox* box = lbl_80580B64->mFacedBox;

    if (box != NULL) {
        if (way == 0) {
            if (0.0f == box->mLeft.mTarget.x && 0.0f == box->mLeft.mTarget.y && 0.0f == box->mLeft.mTarget.z) {
                return 0;
            }
        } else {
            if (0.0f == box->mRight.mTarget.x && 0.0f == box->mRight.mTarget.y && 0.0f == box->mRight.mTarget.z) {
                return 0;
            }
        }
        return 1;
    }
    return 0;
}

void CornerViewMove(SnakeActor* self, s32 way) {
    FacedView view;
    Vec4 target, eye, shift;
    Camera* camera;
    FacedBox* box;

    if (CornerHasView(way) && self->mCornerTime >= 60) {
        camera = self->mEyeCameras[1];
        PSVEC4Subtract(&camera->mEye, &camera->mTarget, &target);
        target.y = 0.0f;
        VecLength(&target);
        VecYaw(&target);
        box = lbl_80580B64->mFacedBox;
        if (box != NULL) {
            if (way == 0) {
                target.x = box->mLeft.mTarget.x - camera->mTarget.x;
                target.y = box->mLeft.mTarget.y - camera->mTarget.y;
                target.z = box->mLeft.mTarget.z - camera->mTarget.z;
                eye.x = box->mLeft.mEye.x - camera->mEye.x;
                eye.y = box->mLeft.mEye.y - camera->mEye.y;
                eye.z = box->mLeft.mEye.z - camera->mEye.z;
            } else if (way == 1) {
                target.x = box->mRight.mTarget.x - camera->mTarget.x;
                target.y = box->mRight.mTarget.y - camera->mTarget.y;
                target.z = box->mRight.mTarget.z - camera->mTarget.z;
                eye.x = box->mRight.mEye.x - camera->mEye.x;
                eye.y = box->mRight.mEye.y - camera->mEye.y;
                eye.z = box->mRight.mEye.z - camera->mEye.z;
            }
            EaseFAllBy16(&self->mCornerTarget, &target, 3);
            camera->mTarget.x += self->mCornerTarget.x;
            camera->mTarget.y += self->mCornerTarget.y;
            camera->mTarget.z += self->mCornerTarget.z;
            EaseFAllBy16(&self->mCornerEye, &eye, 3);
            camera->mEye.x += self->mCornerEye.x;
            camera->mEye.y += self->mCornerEye.y;
            camera->mEye.z += self->mCornerEye.z;
            view.mTarget.x = camera->mTarget.x;
            view.mTarget.y = camera->mTarget.y;
            view.mTarget.z = camera->mTarget.z;
            view.mEye.x = camera->mEye.x;
            view.mEye.y = camera->mEye.y;
            view.mEye.z = camera->mEye.z;
            CornerShift(&shift, &view, self->mPad);
            PSVEC4Add(&camera->mTarget, &shift, &camera->mTarget);
        }
    }
}

void CornerViewBack(SnakeActor* self) {
    Camera* camera = self->mEyeCameras[1];

    EaseFAllBy16(&self->mCornerTarget, &lbl_7F493220, 3);
    camera->mTarget.x += self->mCornerTarget.x;
    camera->mTarget.y += self->mCornerTarget.y;
    camera->mTarget.z += self->mCornerTarget.z;
    EaseFAllBy16(&self->mCornerEye, &lbl_7F493220, 3);
    camera->mEye.x += self->mCornerEye.x;
    camera->mEye.y += self->mCornerEye.y;
    camera->mEye.z += self->mCornerEye.z;
}

void fn_7F29385C(SnakeActor* self) {
    if (SnakeOwnHas(0x10) != 0) {
        self->mControl.mStep.x = 0.0f;
        self->mControl.mStep.z = 0.0f;
    } else if (SnakeSharedHas(1) != 0 && SnakeOwnHas2(0x1000) == 0) {
        if (SnakeSharedHas(0x1000) == 0) {
            self->mControl.mStep.x = 0.0f;
        self->mControl.mStep.z = 0.0f;
        }
    } else if (SnakeOwnHas(0x2000000) != 0) {
        self->mControl.mStep.x -= self->mBody.mMotion->mStep.x;
        self->mControl.mStep.z -= self->mBody.mMotion->mStep.z;
    }
}

enum { kPadLeanLeft = 0x200000, kPadLeanRight = 0x400000 };         /* Pad.mButtons: the buttons behind (L1 and R1, guesses) */

s32 fn_7F293974(SnakeActor* self, s32 way) {
    if (SnakeOwnHas(0x100000000000LL) != 0) {
        if (self->mPad->mPressed & (kPadLeanLeft | kPadLeanRight)) {
            SnakeOwnClear(0x100000000000LL);
        } else {
            return 0;
        }
    }
    if (way == 0) {
        if (self->mPad->mButtons & kPadLeanLeft && gFrames - self->mL1Frame >= 12) {
            return 1;
        }
    } else {
        if (self->mPad->mButtons & kPadLeanRight && gFrames - self->mR1Frame >= 12) {
            return 1;
        }
    }
    return 0;
}

void fn_7F293A54(void) {
    if (ItemCount(kItemTimeBomb) > 0) {
        NewTimeBomb(0, 0);
    }
}

void fn_7F293A8C(SnakeActor* self) {
    s32 yaw;
    s32 count, kind, way;

    if (self->mPad->mPressed & kPadLeanRight) {
        self->mR1Frame = gFrames;
    }
    if (self->mPad->mPressed & kPadLeanLeft) {
        self->mL1Frame = gFrames;
    }
    lbl_80580B64->mLeanWall = NULL;
    lbl_80580B64->mLeanYaw = -1;
    lbl_80580B64->x3fc_ = -1;
    lbl_80580B64->mGoalYaw = self->mPad->mDirection;
    lbl_80580B64->mStickPush = PadPush(self->mPad);
    count = self->mControl.mWallCount;
    if (count == 0 || lbl_80580B64->mGoalYaw == -1) {
        return;
    }
    if (self->xf40_ == 1 && ((s8*)self->mControl.mWallKinds)[0] == 1) {
        return;
    }
    lbl_80580B64->mLeanWall = self->mControl.mWalls;
    lbl_80580B64->mLeanYaw = VecYaw(&self->mControl.mToWalls[0]);
    lbl_80580B64->mLeanWay = &self->mControl.mToWalls[0];
    lbl_80580B64->mLeanFlags = self->mControl.mWallFlags[0];
    kind = ((s8*)self->mControl.mWallKinds)[0];
    if (count == 2 && ((s8*)self->mControl.mWallKinds)[1] == 0 && !(self->mControl.mWallFlags[1] & kWallNoLeaning)) {
        s32 first, second;

        yaw = VecYaw(&self->mControl.mToWalls[1]);
        first = AngleBetween(lbl_80580B64->mGoalYaw, lbl_80580B64->mLeanYaw);
        second = AngleBetween(lbl_80580B64->mGoalYaw, yaw);

        if (ABS(first - second) < 4) {
            first = AngleBetween(self->mControl.mRotation.y + 0x800, lbl_80580B64->mLeanYaw);
            second = AngleBetween(self->mControl.mRotation.y + 0x800, yaw);
        }
        if (second < first) {
            lbl_80580B64->mLeanYaw = yaw;
            lbl_80580B64->mLeanWall = self->mControl.mStopWall;
            lbl_80580B64->mLeanWay = &self->mControl.mToWalls[1];
            lbl_80580B64->mLeanFlags = self->mControl.mWallFlags[1];
            kind = ((s8*)self->mControl.mWallKinds)[1];
        }
    }
    if (kind != 0 || lbl_80580B64->mLeanFlags & kWallNoLeaning || SnakeOwnHas(0x4000000) != 0) {
        return;
    }
    way = AngleWay(lbl_80580B64->mGoalYaw, lbl_80580B64->mLeanYaw);
    if (way > 0x380 || way < -0x380) {
        return;
    }
    lbl_80580B64->x3fc_ = 0;
    if (way >= 0) {
        if (way > 0x100) {
            lbl_80580B64->x3fc_ = 3;
        }
    } else if (way < -0x100) {
        lbl_80580B64->x3fc_ = 2;
    }
    if (lbl_80580B64->x3fc_ == 0) {
        if (fn_7F293974(self, 0)) {
            lbl_80580B64->x3fc_ = 2;
        } else if (fn_7F293974(self, 1)) {
            lbl_80580B64->x3fc_ = 3;
        }
    }
}

/* A yaw that is too near to the way to a wall or away from it goes along it. */
static s32 YawAlong(s32 yaw, s32 to) {
    s32 between;

    if (to < 0) {
        return yaw;
    }
    between = (yaw - to) & 0xFFF;
    if (between < 0x400) {
        yaw = to + 0x400;
    }
    if (between > 0xC00) {
        yaw = to - 0x400;
    }
    return yaw;
}

s32 SnakeYawAlong(s32 yaw) {
    if (lbl_80580B64->mLeanFlags & kWallNoLeaning) {
        return yaw;
    }
    return YawAlong(yaw, lbl_80580B64->mLeanYaw);
}

void SnakeTiltInTurn(SnakeActor* self) {
    if (lbl_80580B64->mGoalYaw < 0) {
        self->mControl.mTurn.z = 0;
    } else {
        s32 way = AngleWay(self->mControl.mTurn.y, self->mControl.mRotation.y);

        if (way > 0x80) {
            way = 0x80;
        } else if (way < -0x80) {
            way = -0x80;
        }
        self->mControl.mTurn.z = way;
    }
}

void fn_7F293E9C(SnakeActor* self) {
    if (SnakeSharedHas(0x20) != 0) {
        if (SnakeSharedHas(2) == 0) {
            Angles turn;
            s32 fails;

            self->mEye.y += 250.0f;
            fn_7F29800C(self, 500.0f);
            turn = self->mControl.mTurn;
            fails = fn_7F297C04(self, &turn);
            self->xa80_ = self->mControl.mRotation.y;
            if (fails) {
                self->mControl.mTurn.y = self->mControl.mRotation.y = self->xa80_;
            }
        } else {
            self->mSlope = fn_7F2971E0(self, self->mControl.mRotation.y, 750.0f);
            self->mEye.y = 150.0f + self->mControl.mGround;
        }
    }
}

void fn_7F293F94(SnakeActor* self) {
    SnakeOwnSet(0x400000000000LL);
    self->xf43_ = 0;
}

void fn_7F293FD0(SnakeActor* self) {
    if (self->xf43_ <= 0) {
        self->xf43_ = 4;
    }
}

void fn_7F293FE8(SnakeActor* self) {
    self->xf43_ = 1;
}

/* Whether mEyeCameras[2] is on. */
static void ThirdEyeUpdate(SnakeActor* self) {
    if (self->xf43_ != 0 && --self->xf43_ == 0) {
        SnakeOwnClear(0x400000000000LL);
    }
    if (SnakeOwnHas(0x400000000000LL) != 0) {
        if (SnakeSharedHas(3) != 0) {
            if (self->mEyeCameras[2]->mIsOn == 0) {
                ViewChange(self->mEyeCameras[2]->mView);
            }
            self->mEyeCameras[2]->mIsOn = 1;
        } else {
            if (self->mEyeCameras[2]->mIsOn != 0) {
                ViewChange(self->mEyeCameras[2]->mView);
            }
            self->mEyeCameras[2]->mIsOn = 0;
        }
    } else {
        if (self->mEyeCameras[2]->mIsOn != 0) {
            ViewChange(self->mEyeCameras[2]->mView);
        }
        self->mEyeCameras[2]->mIsOn = 0;
    }
}

void fn_7F2940F8(SnakeActor* self) {
    ThirdEyeUpdate(self);
    if (self->xf42_ == 0) {
        return;
    }
    if (self->xf42_ > 0) {
        Camera* camera;
        Camera* now;

        if (FirstPersonFlag[0] == 1) {
            return;
        }
        camera = self->mEyeCameras[0];
        if (camera->mIsOn != 0 || self->mEyeCameras[2]->mIsOn != 0) {
            return;
        }
        now = ViewGet(camera->mView);
        VecDistance(&camera->mEye, &now->mEye);
        if (!GameStatus(0x78000000)) {
            self->xf42_++;
        }
        self->xf42_ = 0;
        self->mBody.mObject->mFlags &= ~(kObjectNotIn << self->mView);
        JeepSnakeHide(0);
        self->xac4_ |= 1;
        self->x9c0_ = &self->mBody;
        self->x9c4_ = 6;
        if (SnakeOwnHas(0x1000000000000LL) != 0) {
            ObjectShowInView(self->mBody.mObject, self->mView);
            if (self->mItem == kItemDisguise && gState->x138_ & 0x40) {
                fn_7F28FE10(0, self->mBody.mObject, -1);
            }
        }
    } else {
        Camera* now;
        f32 distance, near;
        s32 hides;

        if (FirstPersonFlag[0] == 0 && self->mEyeCameras[0]->mIsOn == 0 && self->mEyeCameras[2]->mIsOn == 0) {
            return;
        }
        now = ViewGet(self->mEyeCameras[0]->mView);
        distance = VecDistance(&now->mEye, self->mEyeCameras[2]->mIsOn != 0 ? &self->mEyeCameras[2]->mEye : &self->mEyeCameras[0]->mEye);
        if (!GameStatus(0x78000000)) {
            self->xf42_--;
        }
        near = 650.0f;
        if (self->xf40_ == 0 && self->mUpperAct == fn_7F2AB418) {
            if (self->mWeapon == 18 || self->mWeapon == 15) {
                near = 200.0f;
            } else if (self->mWeapon == 5) {
                near = 100.0f;
            }
        }
        if (self->mUpperAct == SnakeThrowAct) {
            if (self->xf40_ != 2) {
                near = 200.0f;
            } else {
                near = 70.0f;
            }
        }
        hides = 0;
        if (distance < near || self->xf42_ < -0x30) {
            hides = 1;
        } else if (SnakeSharedHas(0x40) != 0 && SnakeOwnHas(0x20000) == 0) {
            if (AngleBetween(self->mControl.mRotation.y, self->mEyeCameras[0]->mAngles.y) < 0x80) {
                if (SnakeFindWall(self->mControl.mMap, &self->mBody.mObject->mParts[kSnakeHead].mMatrix.mRow[3], &lbl_7F493220,
                                &self->mControl.mRotation, 15, 4, 4, -350.0f)) {
                    hides = 1;
                }
            }
        }
        if (hides) {
            self->xf42_ = 0;
            self->mBody.mObject->mFlags |= kObjectNotIn << self->mView;
            self->xac4_ &= ~1;
            self->x9c0_ = lbl_80580B5C;
            self->x9c4_ = 6;
            JeepSnakeHide(1);
            ObjectHideInView(self->mBody.mObject, self->mView);
            SnakeOwnSet(0x1000000000000LL);
        }
    }
}

void fn_7F294488(SnakeActor* self) {
    s32 frames = self->mUnhurt;

    if (frames > 0) {
        s32 left = frames - 1;

        if (left == 0) {
            SnakeEndUnhurt(self);
        }
        self->mUnhurt = left;
        if (self->x1000_ != NULL && !self->x1000_()) {
            SnakeEndUnhurt(self);
            self->mUnhurt = 0;
        }
    } else if (SnakeSharedHas(0x3010000000000LL) != 0) {
        self->mTouched.mHit = 0;
    }
}

void fn_7F294528(SnakeActor* self) {
    if (lbl_80580B64->x3fc_ != -1) {
        if (SnakeSharedHas(0x40) == 0) {
            if (SnakeStatus(0, 0x8000000000000002LL) != 0) {
                SoundPlayAt(0x589, &self->mControl.mPosition, 1);
            } else {
                MaterialSound material;
                s32 sound;

                fn_7F114248(&material, 7, 0, self->mBody.mMotion->mStepSounds[0], self->mBody.mMotion->mStepSounds[1]);
                sound = material.mSound;
                if (sound != 0 && sound != 0xFFFF) {
                    SoundPlayAt(sound, &self->mControl.mPosition, 1);
                }
            }
        }
        SnakeSharedSet(0x40);
        self->mControl.mTurn.y = lbl_80580B64->mLeanYaw + 0x800;
        self->xf44_ = 249;
        self->mWallTime = 0;
        fn_7F024068(&self->mControl, 450.0f, 300.0f);
    }
}

void fn_7F294660(SnakeActor* self) {
    Vec4 way = *lbl_80580B64->mLeanWay;

    way.y = 0.0f;
    if (lbl_80580B64->mLeanWall != NULL) {
        if ((self->mControl.mTurn.y & 0xFFF) != ((lbl_80580B64->mLeanYaw + 0x800) & 0xFFF)
            || (self->mWallTime > 16 && VecLength(&way) > 249.0f)) {
            self->mControl.mTurn.y = lbl_80580B64->mLeanYaw + 0x800;
            lbl_80580B08[0] = self->mControl.mTurn.y & 0xFFF;
            self->mWallTime = 0;
        }
    }
}

void fn_7F294740(SnakeActor* self) {
    if (++self->mWallTime < 0x40 && lbl_80580B64->mLeanWall != NULL) {
        self->mControl.mStep.x += lbl_80580B64->mLeanWay->x / 8.0f;
        self->mControl.mStep.z += lbl_80580B64->mLeanWay->z / 8.0f;
    }
}

void fn_7F2947A4(SnakeActor* self) {
    s32 yaw;

    SnakeOwnSet(0x300);
    SnakeOwnSet(0x20000000);
    SnakeSharedSet(0x20000006000000LL);
    self->mControl.x40_ = 249;
    if (lbl_80580B64->x3fc_ == -1) {
        lbl_80580B64->x3fc_ = 0;
    }
    yaw = self->mControl.mRotation.y + 0x800;
    if (self->mControl.mWallCount > 0) {
        lbl_80580B64->mLeanWall = self->mControl.mWalls;
        lbl_80580B64->mLeanYaw = VecYaw(&self->mControl.mToWalls[0]);
        lbl_80580B64->mLeanWay = &self->mControl.mToWalls[0];
        lbl_80580B64->mLeanFlags = self->mControl.mWallFlags[0];
    } else {
        lbl_80580B64->mLeanYaw = yaw;
    }
    if (self->mControl.mWallCount == 2) {
        s32 first;
        s32 second;

        lbl_80580B64->x3fc_ = 0;
        first = AngleBetween(yaw, lbl_80580B64->mLeanYaw);
        second = VecYaw(&self->mControl.mToWalls[1]);
        if (first > AngleBetween(yaw, second)) {
            lbl_80580B64->mLeanWall = self->mControl.mStopWall;
            lbl_80580B64->mLeanYaw = second;
            lbl_80580B64->mLeanWay = &self->mControl.mToWalls[1];
            lbl_80580B64->mLeanFlags = self->mControl.mWallFlags[1];
        }
    }
    if (SnakeSharedHas(1) == 0) {
        if (lbl_80580B64->mGoalYaw >= 0) {
            s32 way = AngleWay(lbl_80580B64->mGoalYaw, yaw);

            if (way > 0x80) {
                lbl_80580B64->x3fc_ = 3;
            } else if (way < -0x80) {
                lbl_80580B64->x3fc_ = 2;
            }
        } else if (fn_7F293974(self, 0)) {
            lbl_80580B64->x3fc_ = 2;
        } else if (fn_7F293974(self, 1)) {
            lbl_80580B64->x3fc_ = 3;
        }
    }
}

void fn_7F2949E0(SnakeActor* self) {
}

s32 fn_7F2949E4(SnakeActor* self, Vec4* from, Vec4* to) {
    s32 hit = fn_7F10B744(self->mControl.mMap, from, to, 15, 0x10, 0x4010);

    return hit | fn_7F10B744(self->mControl.mMap, from, to, 15, 0x20, 0x4020);
}

/* How high his highest and lowest bones are. */
void BoneHeights(SnakeActor* self, f32* highest, f32* lowest) {
    ObjectPart* part = self->mBody.mObject->mParts;
    s32 i;

    *highest = -NOWHERE;
    *lowest = NOWHERE;
    for (i = 0; i < SNAKE_PARTS; i++, part++) {
        f32 height = part->mMatrix.mRow[3].y;

        if (height > *highest) {
            *highest = height;
        } else if (height < *lowest) {
            *lowest = height;
        }
    }
}

/* The box around his bones, as he is turned. */
static void BoneBox(SnakeActor* self, Vec4* max, Vec4* min) {
    Matrix turned, matrix;
    Vec4 place, middle;
    Angles turn;
    s32 i;
    ObjectPart* part = self->mBody.mObject->mParts;

    MatrixGetPlace(&part->mMatrix, &middle);
    turn = self->mControl.mRotation;
    turn.x = self->mSlope;
    TransformMake(&middle, &turn);
    TransformGet2(&matrix);
    MTX44Transpose(&matrix, &turned);
    turned.mRow[3].x = 0.0f;
    turned.mRow[3].y = 0.0f;
    turned.mRow[3].z = 0.0f;
    TransformSet(&turned);
    max->x = max->y = max->z = -NOWHERE;
    min->x = min->y = min->z = NOWHERE;
    for (i = 0; i < SNAKE_PARTS; i++, part++) {
        MatrixGetPlace(&part->mMatrix, &place);
        PSVEC4Subtract(&place, &middle, &place);
        TransformPoints(&place, &place, 1);
        if (place.x < min->x) {
            min->x = place.x;
        } else if (place.x > max->x) {
            max->x = place.x;
        }
        if (place.y < min->y) {
            min->y = place.y;
        } else if (place.y > max->y) {
            max->y = place.y;
        }
        if (place.z < min->z) {
            min->z = place.z;
        } else if (place.z > max->z) {
            max->z = place.z;
        }
    }
}

static void SnakeSizeTarget(SnakeActor* self) {
    Vec4 max, min, size, eye;
    Target* target = &self->mTarget;

    BoneBox(self, &max, &min);
    if (SnakeSharedHas(0x40) != 0) {
        if (SnakeOwnHas(0x1000) == 0) {
            max.x *= 0.5f;
            min.x *= 0.5f;
        }
        if (SnakeSharedHas(0x10) != 0) {
            max.z *= 0.25f;
        } else {
            max.z *= 0.5f;
        }
    } else if (SnakeSharedHas(0x2000000000LL) == 0 && SnakeSharedHas(0x10000000000000LL) != 0) {
        PSVEC4Scale(&max, &max, 2.0f / 3.0f);
        PSVEC4Scale(&min, &min, 2.0f / 3.0f);
    }
    if (SnakeSharedHas(0x200000000000LL) == 0 && SnakeSharedHas(3) != 0) {
        PSVEC4Subtract(&lbl_80580A90, &self->mBody.mObject->mMatrix.mRow[3], &eye);
        if (eye.x <= min.x) {
            min.x = eye.x - 50.0f;
        } else if (eye.x >= max.x) {
            max.x = 50.0f + eye.x;
        }
        if (eye.y <= min.y) {
            min.y = eye.y - 50.0f;
        } else if (eye.y >= max.y) {
            max.y = 50.0f + eye.y;
        }
        if (eye.z <= min.z) {
            min.z = eye.z - 50.0f;
        } else if (eye.z >= max.z) {
            max.z = 50.0f + eye.z;
        }
    }
    target->mOffset.x = (max.x + min.x) / 2.0f;
    size.x = AbsF((max.x - min.x) / 2.0f);
    target->mOffset.y = (max.y + min.y) / 2.0f;
    size.y = 100.0f + AbsF((max.y - min.y) / 2.0f);
    target->mOffset.z = (max.z + min.z) / 2.0f;
    size.z = AbsF((max.z - min.z) / 2.0f);
    TargetSetSize(target, &size);
    if (SnakeSharedHas(0x4000) != 0) {
        size.x = 250.0f;
        size.y = 250.0f;
        size.z = 250.0f;
    } else {
        size.x = 160.0f;
        size.y = 400.0f;
        size.z = 160.0f;
    }
    TargetSetSize(&self->mTouched, &size);
}

void SnakeMoveTarget(SnakeActor* self) {
    Matrix matrix;
    Vec4 place;
    Angles turn;

    MatrixGetPlace(&self->mBody.mObject->mMatrix, &place);
    turn = self->mControl.mRotation;
    turn.x = self->mSlope;
    TransformMake(&place, &turn);
    TransformGet2(&matrix);
    TargetSetMatrix(&self->mTarget, &matrix, gCurrentMap);
    SnakeSizeTarget(self);
}

f32 fn_7F295038(SnakeActor* self) {
    f32 highest, lowest;

    BoneHeights(self, &highest, &lowest);
    return self->mBody.mObject->mMatrix.mRow[3].y - lowest;
}

s32 SnakePoseMotion(s32 pose) {
    switch (pose) {
    case 0:
        return lbl_80580B64->mMotions[0];
    case 1:
        return lbl_80580B64->mMotions[12];
    case 2:
        return lbl_80580B64->mMotions[13];
    }
    return -1;
}

void fn_7F2950F0(SnakeActor* self) {
}

#define THIRD_OF_LIFE (gState->mMaxLife / 3)

void fn_7F2950F4(SnakeActor* self) {
    if (self->mDamage.mLife <= 0) {
        return;
    }
    if (self->mItem == kItemCigarettes && gState->mLife > THIRD_OF_LIFE && gFrames % 60 == 0 && SnakeSharedHas(0x3010000000000LL) == 0) {
        lbl_80580940--;
        if (fn_7F2BBB3C() && !fn_7F03C214(&self->mControl, 0x3D2A8A)) {
            SoundPlay(0x20, 0x3F, 0x6A);
        }
        self->x2c6_ |= 0x10;
    }
    if (SnakeOwnHas(0x20000000) == 0 || SnakeSharedHas(0x800) != 0) {
        if (SnakeSharedHas(0x1000000) != 0 && SnakeSharedHas(0x10000000000LL) == 0 && ++self->mGasTime >= 180) {
            if (SnakeSharedHas(0x3010000000000LL) == 0) {
                self->mGasTime = 0;
                if (fn_7F2BBB3C() && !fn_7F03C214(&self->mControl, 0x3D2A8A)) {
                    SoundPlay(0x20, 0x3F, 0x6A);
                }
                lbl_80580940--;
            }
        }
    } else {
        s32 mends = 0;
        s16 story = gState->x15b0_;

        if (story != 1 && story != 4 && story != 9 && story != 38) {
            mends = 1;
        } else if (story == 38 && !fn_7F03C214(&self->mControl, 0x3D2A8A)) {
            mends = 1;
        } else if ((SnakeStatus(2, 0) != 0 && lbl_80580B64->mEye.y > lbl_80556DEC)
                   || (SnakeStatus(2, 0) == 0 && SnakeActorPtr->mObject->mParts[kSnakeHead].mMatrix.mRow[3].y > lbl_80556DEC)) {
            mends = 1;
        }
        if (mends == 1 && gState->mLife < THIRD_OF_LIFE && gFrames - self->mHitTime > 180 && ++self->mAirTime >= 48) {
            self->mAirTime = 0;
            lbl_8058093C += 2;
        }
    }
}

void fn_7F295468(SnakeActor* self) {
    if (self->xff8_ > 0) {
        self->xff8_--;
    }
    if (lbl_8058094C > 0) {
        lbl_8058094C--;
    }
    if (0.0f != lbl_7F470418[self->mView]) {
        if (lbl_8058094C > 0) {
            ViewSetSizes(self->mView, EaseFStep(gViewFirstSize[self->mView], 0.0f, 0.5f), -1.0f);
        } else {
            ViewSetSizes(self->mView, EaseFStep(gViewFirstSize[self->mView], lbl_7F470418[self->mView], 0.5f), -1.0f);
        }
    }
}

s32 SnakeFindWallAhead(SnakeActor* self, s32 isHeight, s32 mask, s32 r6, Vec4* from, s32 kinds, f32 height, f32 length) {
    ControlWall floors[2];
    Vec4 at;
    f32 usual[4] = {1500.0f, 1100.0f, 380.0f, 250.0f};
    f32 low[4] = {1500.0f, 950.0f, 380.0f, 250.0f};
    f32 long_[4] = {1100.0f, 750.0f, 380.0f, 250.0f};
    Vec4* eye = &at;
    Angles turn;
    s32 floorKinds[2];
    f32* heights;
    s32 pose;

    if (SnakeOwnHas(0x800000) != 0) {
        return 1;
    }
    heights = SnakeSharedHas(0x2000000000LL) != 0 ? usual : low;
    pose = SnakeSharedHas(2) != 0 ? 3 : self->xf40_;
    if (!isHeight) {
        height = SnakeWeaponFlags(self) & 0x8000000 ? long_[pose] : heights[pose];
    }
    turn = self->mControl.mRotation;
    if (SnakeSharedHas(3) != 0) {
        if (SnakeOwnHas(4) != 0) {
            *eye = self->mLeanEye;
        } else {
            *eye = self->mEye;
        }
        at.y = self->mControl.x38_[1] + height;
        if (SnakeOwnHas(4) != 0) {
            at.y += self->mLeanEye.y - self->mEye.y;
        }
        at.y += SnakePartHeight(self, 0) - self->mControl.mPosition.y;
        turn.x = self->mLook.x;
    } else {
        at = self->mControl.mPosition;
        at.y = self->mControl.x38_[1] + height;
        at.y += SnakePartHeight(self, 0) - self->mControl.mPosition.y;
        turn.x = self->mSlope;
    }
    if (self->xf40_ == 2 && fn_7F106A30(self->mControl.mMap, &at, 15, self->mControl.xb4_) & 1) {
        fn_7F106DDC(floors, floorKinds);
        if (floorKinds[0] & 0x8000) {
            at.y += 270.0f;
        }
    }
    if (from == NULL) {
        from = &lbl_7F493220;
    }
    return SnakeFindWall(self->mControl.mMap, &at, from, &turn, kinds, mask, r6, length);
}

s32 fn_7F2958C0(SnakeActor* self, s32 isHeight, f32 height, f32 length) {
    s32 hit = SnakeFindWallAhead(self, isHeight, 0, 0, NULL, 0x4F, height, length);

    if (hit && lbl_80580B64->x3e4_ & 0x1000000 && lbl_80580B64->x3e4_ & 0x40) {
        hit = 0;
    }
    return hit;
}

s32 SnakeHasRoomAbove(SnakeActor* self, f32 height) {
    if (self->mControl.mFound & 2 && self->mControl.mAbove - self->mControl.mGround < height) {
        return 0;
    }
    return 1;
}
