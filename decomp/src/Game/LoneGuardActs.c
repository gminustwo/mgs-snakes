#include "Engine/Ease.h"
#include "Engine/GameState.h"
#include "Engine/Message.h"
#include "Engine/Script.h"
#include "Engine/System.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Effects.h"
#include "Game/Ground.h"
#include "Game/HudFlags.h"
#include "Game/LoneGuard.h"
#include "Game/OtaconVisit.h"
#include "Game/PadVibration.h"
#include "Game/Situation.h"
#include "Game/SoundPlace.h"
#include "Game/SpeechQueue.h"
#include "Game/Status.h"
#include "Game/TankCamera.h"
#include "Game/Walls.h"
#include "Sdk/MTX.h"

/* The lone guard's later acts, being held and hurt, and his modes. The first half of the file is LoneGuard.c. */

enum { kPadsHeld = 0x103 };             /* Pad.mFlags: Snake stands still meanwhile */
enum { kInTheScene = 0x20000000 };      /* gGameStatus, a guess */
enum { kSceneOut = 4 };                 /* mScene: he never goes back to his post (a guess) */
enum { kMotionFrames = 40 };            /* to get into a new motion */
enum {                                  /* motions, guesses */
    kMotionHitA = 11, kMotionHitB = 12,
    kMotionPushedAhead = 42, kMotionPushedBack = 43
};
enum { kBox1 = 0x565AF5, kBox2 = 0xD6E214, kDoor = 0x7047D0 };

#define HOLDER(self) ((Control*)(self)->mTouched.mOther->x0_)

static u8 sHeldLongShake[4] = {0xFF, 4, 0, 0};
static u8 sShake1[4] = {7, 20, 0, 0};
static u8 sShake2[4] = {7, 20, 0, 0};

static Vec4 sBlowWay = {0.0f, -100.0f, 100.0f, 0.0f};
static Vec4 sBlowSize = {300.0f, 300.0f, 300.0f, 0.0f};
static Vec4 sHeldPlace = {34.0f, 65.0f, 223.0f, 0.0f};

static void fn_7F438CF8(LoneGuard* self, s32 time);
static void fn_7F4390B8(LoneGuard* self, s32 time);
static void fn_7F43949C(LoneGuard* self, s32 time);
static void fn_7F4398B8(LoneGuard* self, s32 time);
static void fn_7F43A754(LoneGuard* self, s32 time);
static void fn_7F43A87C(LoneGuard* self, s32 time);
static void fn_7F43ADA8(LoneGuard* self, s32 time);
static void fn_7F43AE90(LoneGuard* self, s32 time);
static void fn_7F43AFF0(LoneGuard* self, s32 time);
static void fn_7F43B4D0(LoneGuard* self, s32 time);
static void fn_7F43B590(LoneGuard* self, s32 time);
static void fn_7F43B9F4(LoneGuard* self, s32 time);

/* He goes back to his post, and through the door when Snake is far away. */
void fn_7F438918(LoneGuard* self, s32 time) {
    Vec4 way;
    s32 length;
    s32 i;

    if (time == 0) {
        LoneClearFlags(self, kLoneFlag80000000);
        TargetAddFlags(&self->mTarget, 0x2000013);
        TargetAddFlags(&self->mTouch, 0x2000080);
        LoneSetMotion(self, 2, kMotionFrames);
        CaveWaySetGoal(&self->mWay, self->mControl.mMap, self->mPost);
        LoneSetAlarm(self, 1);
    }
    CaveWayTurn(&self->mWay, &self->mControl);
    if (CaveWayIsNear(&self->mWay, &self->mControl.mPosition, 450)) {
        VecSubtract(&gSnakePosition, &self->mControl.mPosition, &way);
        length = VecLength(&way);
        if ((self->mSnakeBits & kSnakeInZone1) && length > 2500) {
            self->mControl.mTurn.y = -1024;
            LoneGoToDoor(self, kDoor, 0, fn_7F43845C);
            LoneSetAct(self, fn_7F438188);
            for (i = 0; i < 4; i++) {
                gPads[i].mFlags |= kPadsHeld;
            }
        } else {
            LoneSetAct(self, fn_7F4385AC);
        }
    } else if (time == 48) {
        if (self->mSnakeBits & kSnakeInZone1) {
            self->mNextAct = fn_7F438918;
            LoneSetAct(self, fn_7F438AC4);
        }
    }
}

/* He shoots at Snake. */
void fn_7F438AC4(LoneGuard* self, s32 time) {
    s32 motion;
    s32 flags;

    if (self->mSnakeBits & kSnakeInZone2) {
        LoneSetAct(self, fn_7F439740);
        return;
    }
    if (time == 0) {
        LoneClearFlags(self, kLoneFlag80000000);
        TargetAddFlags(&self->mTarget, 0x2000013);
        TargetAddFlags(&self->mTouch, 0x2000080);
        if (gSnakeStatus & 2) {
            self->mCount = 1;
            motion = 10;
        } else {
            motion = 0;
        }
        LoneSetMotion(self, motion, kMotionFrames);
        LoneSetAlarm(self, 1);
    }
    LoneTurnToSnake(self);
    if (self->mCount == 1) {
        self->mTurns[5].x = -self->mTurns[4].x;
    }
    flags = kLoneGunShown;
    if (time == 8) {
        self->mStep = 1;
        if (self->mCount == 0) {
            LoneSetMotion(self, 9, kMotionFrames);
        }
    }
    if (time > 8) {
        LoneAimAtSnake(self);
        LoneTurnBones(self);
    }
    if (self->mBody.mMotion->mLayers->mNumber == 10) {
        if (time == 32 || time == 44 || time == 56) {
            flags |= kLoneGunShoots;
        }
    } else if (time == 24 || time == 34 || time == 44) {
        if (LoneWallBefore(self) < 0) {
            flags |= kLoneGunShoots;
        } else {
            LoneClearTurns(self);
            LoneSetAct(self, self->mNextAct);
        }
    }
    if (LoneMotionEnded(self) && self->mStep == 1) {
        if (self->mStep == 1 && (gSnakeStatus & 2)) {
            LoneSetAct(self, fn_7F438AC4);
        } else {
            LoneClearTurns(self);
            LoneSetAct(self, self->mNextAct);
        }
    } else {
        self->mGunFlags = flags;
    }
}

/* He stands and looks at Snake before he shoots. */
static void fn_7F438CF8(LoneGuard* self, s32 time) {
    if (time == 0) {
        LoneClearFlags(self, kLoneFlag80000000);
        self->mTouch.mFlags &= ~0x80;
        TargetAddFlags(&self->mTarget, 0x2000013);
        TargetAddFlags(&self->mTouch, 0x2000080);
        LoneTurnBones(self);
        LoneSetMotion(self, 0, kMotionFrames);
        LoneSetAlarm(self, 1);
    }
    if (time == 64) {
        LoneSetAct(self, fn_7F438AC4);
    }
    LoneTurnToSnake(self);
}

/* He hits Snake, who is near. */
void fn_7F438DA0(LoneGuard* self, s32 time) {
    Target* blow = &self->mBlow;
    TargetDamage* damage = &self->mBlowDamage;
    Vec4 push;

    if (self->mSnakeBits & kSnakeInZone2) {
        LoneSetAct(self, fn_7F439740);
        return;
    }
    if (time == 0) {
        LoneClearFlags(self, kLoneFlag80000000);
        TargetAddFlags(&self->mTarget, 0x2000013);
        TargetAddFlags(&self->mTouch, 0x2000080);
        LoneSetMotion(self, 41, kMotionFrames);
        LoneSetAlarm(self, 1);
    }
    if (time > 0 && time < 30) {
        TargetInit(blow, kTargetAttacks, 0, 1, &sBlowSize, &lbl_7F493220);
        TargetSetKind(blow, 0x1000000100000000LL);
        TargetSetMatrixPlace(blow, &self->mBody.mObject->mParts[2].mMatrix, gCurrentMap);
        TransformMake(&self->mControl.mPosition, &self->mControl.mRotation);
        TransformDirections(&sBlowWay, &push, 1);
        TargetSetDamage(blow, damage, 0, 255, 0, 5, &push);
        TargetAdd(blow);
    }
    if (LoneMotionEnded(self)) {
        TargetSetDamage(blow, damage, 0, 255, 0, 5, &lbl_7F493220);
        LoneClearTurns(self);
        LoneSetAct(self, self->mNextAct);
    }
}

/* He has seen Snake: he calls out. */
void fn_7F438F30(LoneGuard* self, s32 time) {
    if (time == 0) {
        LoneClearFlags(self, kLoneFlag80000000);
        TargetAddFlags(&self->mTarget, 0x2000013);
        TargetAddFlags(&self->mTouch, 0x2000080);
        SpeechClear();
        SpeechAddLater(self->mVoices[13], 40);
        SpeechSetLaterText(self->mTexts[13]);
        SoundPlayAt(0x53, &self->mControl.mPosition, 1);
        NewPadVibration(sShake1, 1);
        NewPadVibration(sShake2, 2);
        fn_7F22DA88(self->mHeadMark, 0x20008000);
        LoneSetMotion(self, 3, kMotionFrames);
        LoneClearFlags(self, 0x40000000);
    }
    LoneTurnToSnake(self);
    if (LoneMotionEnded(self)) {
        if (LoneIsInBox(self, kBox1)) {
            if (self->mScene != kSceneOut) {
                self->mNextAct = fn_7F438918;
            } else {
                self->mNextAct = fn_7F4385AC;
            }
            if (self->mSnakeBits & kSnakeInZone1) {
                LoneSetAct(self, fn_7F438CF8);
            } else if (self->mScene != kSceneOut) {
                LoneSetAct(self, fn_7F438918);
            } else {
                LoneSetAct(self, fn_7F4385AC);
            }
        } else {
            LoneSetAct(self, fn_7F43845C);
        }
    }
}

/* He looks for Snake in three places, one after the other. */
static void fn_7F4390B8(LoneGuard* self, s32 time) {
    Vec4 first = {-4250.0f, 0.0f, 3000.0f, 0.0f};

    if (time == 0) {
        LoneSetFlags(self, kLoneFlag80000000);
        self->mTouch.mFlags &= ~0x80;
        SpeechClear();
        LoneSetMotion(self, 2, kMotionFrames);
        switch (self->mPlace) {
        case 0:
            CaveWaySetGoal(&self->mWay, self->mControl.mMap, first);
            break;
        case 1:
            CaveWaySetGoal(&self->mWay, self->mControl.mMap, self->mPost);
            break;
        case 2:
            if (gSnakeStatus & 2) {
                Vec4 to;

                to.x = -7750.0f;
                to.z = 8000.0f;
                to.y = 0.0f;
                CaveWaySetGoal(&self->mWay, self->mControl.mMap, to);
            } else {
                self->mWay.mGoalBefore = -1;
                CaveWaySetGoalSnake(&self->mWay);
            }
            break;
        }
    }
    if (!SnakeStatus(0, 0x8000000000200000LL)) {
        LoneSetFlags(self, kLoneSeesSnake2);
        LoneClearFlags(self, 0x100);
        self->mPlace = 0;
        NewPadVibration(sShake1, 1);
        NewPadVibration(sShake2, 2);
        LoneSetFlags(self, 0x80002);
        LoneClearFlags(self, 0x100);
        if (LoneIsInBox(self, kBox1)) {
            if (self->mScene != kSceneOut) {
                self->mNextAct = fn_7F438918;
            } else {
                self->mNextAct = fn_7F4385AC;
            }
            if (self->mSnakeBits & kSnakeInZone1) {
                LoneSetAct(self, fn_7F438CF8);
            } else if (self->mScene != kSceneOut) {
                LoneSetAct(self, fn_7F438918);
            } else {
                LoneSetAct(self, fn_7F4385AC);
            }
        } else {
            fn_7F22DA88(self->mHeadMark, 0x20008000);
            SoundPlayAt(0x53, &self->mControl.mPosition, 1);
            NewPadVibration(sShake1, 1);
            NewPadVibration(sShake2, 2);
            SpeechClear();
            SpeechAddLater(self->mVoices[8], 40);
            SpeechSetLaterText(self->mTexts[8]);
            ScriptCall(self->mScripts[4], NULL);
            LoneSetAct(self, fn_7F43845C);
        }
    } else {
        CaveWayTurn(&self->mWay, &self->mControl);
        if (CaveWayIsNear(&self->mWay, &self->mControl.mPosition, 500)) {
            self->mPlace++;
            if (self->mPlace == 2) {
                self->mControl.mTurn.y = -1024;
                LoneGoToDoor(self, kDoor, 1, fn_7F4390B8);
                LoneSetAct(self, fn_7F438188);
            } else if (self->mPlace == 3) {
                LoneSetAct(self, fn_7F43949C);
            } else {
                LoneSetAct(self, fn_7F439608);
            }
        }
    }
}

/* He stands still and watches whether Snake (in his box, a guess) moves. */
static void fn_7F43949C(LoneGuard* self, s32 time) {
    Vec4 way;
    f32 turned;

    if (time == 0) {
        LoneClearFlags(self, kLoneFlag80000000);
        TargetAddFlags(&self->mTarget, 0x2000013);
        LoneSetMotion(self, 0, kMotionFrames);
        fn_7F22DA88(self->mHeadMark, 0x20008001);
        self->mSeen.x = gSnakePosition.x;
        self->mSeen.y = gSnakePosition.y;
        self->mSeen.z = gSnakePosition.z;
        self->mSeen.w = gSnakeControl->mTurn.y;
    }
    VecSubtract(&gSnakePosition, &self->mSeen, &way);
    if (VecLength(&way) > 4.0f
        || ((turned = self->mSeen.w - gSnakeControl->mTurn.y) < 0.0f ? -turned : turned) > 4.0f) {
        LoneSetAct(self, fn_7F439608);
    }
    if (time == 128) {
        LoneSetAct(self, fn_7F439608);
    }
}

void fn_7F439608(LoneGuard* self, s32 time) {
    if (time == 0) {
        LoneClearFlags(self, kLoneFlag80000000);
        TargetAddFlags(&self->mTarget, 0x2000013);
        LoneSetMotion(self, 3, kMotionFrames);
    }
    LoneTurnToSnake(self);
    if (LoneMotionEnded(self)) {
        if (self->mPlace == 3) {
            self->mPlace = 0;
            if (self->mScene != kSceneOut) {
                self->mNextAct = fn_7F438918;
            } else {
                self->mNextAct = fn_7F4385AC;
            }
            fn_7F22DA88(self->mHeadMark, 0x20008000);
            SoundPlayAt(0x53, &self->mControl.mPosition, 1);
            NewPadVibration(sShake1, 1);
            NewPadVibration(sShake2, 2);
            ScriptCall(self->mScripts[4], NULL);
            LoneSetFlags(self, 0x80002);
            LoneClearFlags(self, 0x100);
            LoneSetAct(self, fn_7F438CF8);
        } else {
            LoneSetAct(self, fn_7F4390B8);
        }
    }
}

/* Snake is where he shouldn't be: the guard walks up to him while the player can't do anything. */
void fn_7F439740(LoneGuard* self, s32 time) {
    s32 i;
    s32 distance;
    Vec4 way;

    if (time == 0) {
        LoneSetFlags(self, kLoneFlag80000000);
        SpeechClear();
        fn_7F02D178(0);
        for (i = 0; i < 4; i++) {
            gPads[i].mFlags |= kPadsHeld;
        }
        GameStatusSet(kInTheScene);
        HudFlagsSet(15);
        LoneSetMotion(self, 2, kMotionFrames);
        self->mWay.mGoalBefore = -1;
    }
    switch (self->mStep) {
    case 0:
        CaveWaySetGoalSnake(&self->mWay);
        CaveWayTurn(&self->mWay, &self->mControl);
        distance = LoneSnakeDistance(self);
        if (distance < 5000) {
            VecSubtract(&self->mControl.mPosition, &gSnakePosition, &way);
            gSnakeControl->mTurn.y = VecYaw(&way);
        }
        if (distance < 1500 && LoneWallBefore(self) < 0 && !(self->mTarget.mFlags & 0x20)) {
            LoneSetMotion(self, 0, kMotionFrames);
            self->mStep = 1;
        }
        break;
    case 1:
        LoneTurnToSnake(self);
        if (++self->mCount == 64) {
            LoneSetAct(self, fn_7F4398B8);
        }
        break;
    }
}

/* And he sends him away (a guess): the camera looks at Snake while the guard goes. */
static void fn_7F4398B8(LoneGuard* self, s32 time) {
    Vec4 way;
    s32 i;

    if (time == 0) {
        LoneSetFlags(self, kLoneFlag80000000);
        SpeechClear();
        LoneSetMotion(self, 32, kMotionFrames);
        SoundPlay(0, 63, 0x71B);
    }
    if (time == 32) {
        SpeechAddVoice(self->mVoices[2]);
        SpeechAddText(self->mTexts[2]);
    }
    switch (self->mStep) {
    case 0:
        if (LoneMotionEnded(self)) {
            LoneSetMotion(self, 31, kMotionFrames);
            self->mStep = 1;
        }
        break;
    case 1:
        if (!SpeechPlays()) {
            Vec4 to;

            LoneSetMotion(self, 33, kMotionFrames);
            to.x = 225.0f;
            to.y = 0.0f;
            to.z = -1500.0f;
            CaveWaySetGoal(&self->mWay, self->mControl.mMap, to);
            self->mStep = 2;
        }
        break;
    case 2:
    case 3: {
        Vec4 from;

        SnakeActorPtr->mObject->mFlags |= 0x3000;
        self->mCamera->mIsOn = 1;
        self->mCamera->mTarget = gSnakePosition;
        self->mCamera->mTarget.y += 500.0f;
        self->mCamera->mAngles.z = 0;
        self->mCamera->mAngles.x = 0;
        from.x = 0.0f;
        from.z = 750.0f;
        from.y = 0.0f;
        VecSubtract(&from, &gSnakePosition, &way);
        self->mCamera->mAngles.y = VecYaw(&way);
        CameraPlaceEye(self->mCamera, &self->mCamera->mTarget, &self->mCamera->mAngles, &self->mCamera->mDistance);
        if (self->mStep == 2) {
            CaveWayTurn(&self->mWay, &self->mControl);
            if (CaveWayLeft(&self->mWay, &self->mControl.mPosition) < 500) {
                LoneHideOnRadar(self);
                LoneSetMotion(self, 0, kMotionFrames);
                self->mStep = 3;
            }
        } else {
            if (++self->mCount == 64) {
                self->mCamera->mIsOn = 0;
                for (i = 0; i < 4; i++) {
                    gPads[i].mFlags &= ~kPadsHeld;
                }
                self->mStep = 4;
                self->mCount = 0;
                SnakeActorPtr->mObject->mFlags &= ~0x3000;
            }
        }
        break;
    }
    case 4:
        if (++self->mCount == 12) {
            fn_7F02D178(1);
            for (i = 0; i < 4; i++) {
                gPads[i].mFlags &= ~kPadsHeld;
            }
            GameStatusClear(kInTheScene);
            HudFlagsClear(15);
            LoneTellEnd(self);
            LoneSetAlarm(self, 0);
            ScriptCall(self->mScripts[5], NULL);
            ScriptCall(self->mScripts[3], NULL);
            self->mStep = 5;
        }
        break;
    case 5:
        if (!SpeechPlays() && LoneSnakeIsInBox(kBox2) && lbl_80556E14 > 5) {
            SpeechAddLater(self->mVoices[17], 40);
            SpeechSetLaterText(self->mTexts[17]);
        }
        break;
    }
}

/* The camera of a scene goes off, Snake's view comes back, and the act before it goes on. */
#define LONE_SCENE_OFF(self) \
    (self)->mCamera->mIsOn = 0; \
    if (SnakeStatus(1, 0)) { \
        SnakeActorPtr->mObject->mFlags |= 0x3000; \
        ObjectHideInView(SnakeActorPtr->mObject, 0); \
    }

#define LONE_ACT_BEFORE(self) \
    if ((self)->mActBefore == fn_7F437E7C || (self)->mActBefore == fn_7F4378A8) { \
        (self)->mPoint--; \
    } \
    LoneSetAct(self, (self)->mActBefore)

/* He notices Snake: the camera looks over his shoulder. */
void fn_7F439C8C(LoneGuard* self, s32 time) {
    Matrix before;
    Matrix at;
    Vec4 from;
    Vec4 way;

    if (time == 0) {
        LoneSetFlags(self, kLoneFlag80000000);
        LoneSetMotion(self, 0, kMotionFrames);
        LoneClearTurns(self);
        fn_7F22DA88(self->mHeadMark, 0x20008000);
        SoundPlayAt(0x53, &self->mControl.mPosition, 1);
        NewPadVibration(sShake1, 1);
        NewPadVibration(sShake2, 2);
        GameStatusSet(kInTheScene);
    }
    LoneTurnToSnake(self);
    if (self->mControl.mPosition.x < -4500.0f && gState->mPlace[2] < 5400) {
        from.x = 450.0f;
        from.y = 1500.0f;
        from.z = -200.0f;
    } else if (self->mControl.mPosition.x < -4500.0f) {
        from.x = 450.0f;
        from.y = 1000.0f;
        from.z = -200.0f;
    } else {
        from.x = -350.0f;
        from.y = 1000.0f;
        from.z = -750.0f;
    }
    TransformGet(&before);
    TransformMove(&from);
    TransformGet(&at);
    TransformSet(&before);
    self->mCamera->mIsOn = 1;
    self->mCamera->mTarget.x = at.mRow[3].x;
    self->mCamera->mTarget.y = at.mRow[3].y;
    self->mCamera->mTarget.z = at.mRow[3].z;
    VecSubtract(&gSnakePosition, &self->mCamera->mTarget, &way);
    self->mCamera->mAngles.x = 320;
    self->mCamera->mAngles.z = 0;
    self->mCamera->mAngles.y = VecYaw(&way);
    CameraPlaceEye(self->mCamera, &self->mCamera->mTarget, &self->mCamera->mAngles, &self->mCamera->mDistance);
    SnakeActorPtr->mObject->mFlags &= ~0x3000;
    ObjectShowInView(SnakeActorPtr->mObject, 0);
    if (LoneHasFlags(self, 0x4000000)) {
        if (time > 128) {
            LoneClearFlags(self, 0x4000000);
            GameStatusClear(kInTheScene);
            LONE_SCENE_OFF(self);
            LONE_ACT_BEFORE(self);
        }
    } else if (LoneHasFlags(self, 0x40000000)) {
        if (self->mActBefore == fn_7F43845C && time == 0) {
            SpeechClear();
            SpeechAddLater(self->mVoices[13], 40);
            SpeechSetLaterText(self->mTexts[13]);
        }
        if (time == 130 || SpeechHasEnded()) {
            SpeechClear();
            GameStatusClear(kInTheScene);
            LONE_SCENE_OFF(self);
            LONE_ACT_BEFORE(self);
            LoneClearFlags(self, 0x40000000);
        }
    } else if (LoneHasFlags(self, 0x8000000)) {
        if (time == 0) {
            SpeechClear();
            SpeechAddLater(self->mVoices[8], 40);
            SpeechSetLaterText(self->mTexts[8]);
            ScriptCall(self->mScripts[4], NULL);
        }
        GameStatusSet(kInTheScene);
        if (time == 200) {
            GameStatusClear(kInTheScene);
            LONE_SCENE_OFF(self);
            LONE_ACT_BEFORE(self);
        }
    } else {
        if (time == 0) {
            SpeechClear();
            SpeechAddLater(self->mVoices[7], 40);
            SpeechSetLaterText(self->mTexts[7]);
        }
        if (time == 64) {
            GameStatusClear(kInTheScene);
            LONE_SCENE_OFF(self);
            self->mMode = 7;
            self->mModeTime = 0;
        }
    }
}

/* A shot has hit him. */
void fn_7F43A228(LoneGuard* self, s32 time) {
    if (time == 0) {
        self->mEyes = 5;
        if (LoneHasFlags(self, 0x400)) {
            LoneSetFlags(self, kLoneCantBeHit);
            LoneClearFlags(self, 0x400);
        }
        LoneSetMotion(self, (gFrames & 1) ? kMotionHitA : kMotionHitB, kMotionFrames);
    }
    if (LoneMotionEnded(self)) {
        LoneClearFlags(self, kLoneCantBeHit);
        if (self->mTarget.mDamage->mLife <= 0 || self->mTarget.mDamage->x16_ >= kLoneHitsMost) {
            LoneSetAct(self, fn_7F43B6E0);
            return;
        }
        self->mEyes = 1;
        if (self->mScene == kSceneOut) {
            LoneSetAct(self, fn_7F4385AC);
        } else if (self->mSnakeBits & kSnakeInZone1) {
            LoneSetAct(self, fn_7F438918);
        } else {
            LoneSetAct(self, fn_7F4385AC);
        }
        if (!LoneHasFlags(self, 0x10000000)) {
            SoundPlayAt(0x53, &self->mControl.mPosition, 1);
            NewPadVibration(sShake1, 1);
            NewPadVibration(sShake2, 2);
            fn_7F22DA88(self->mHeadMark, 0x20008000);
        }
    }
}

/* Snake has run into him or hit him: he staggers away. */
void fn_7F43A3A8(LoneGuard* self, s32 time) {
    s32 yaw;

    if (time == 0) {
        self->mEyes = 5;
        if (LoneHasFlags(self, 0x400)) {
            LoneSetFlags(self, kLoneCantBeHit);
            LoneClearFlags(self, 0x400);
        }
        yaw = fn_7F17427C(&self->mControl.mPosition, &self->mTouch.x80_);
        LoneSetMotion(self, AngleBetween(self->mControl.mTurn.y, yaw) > 1024 ? kMotionPushedAhead : kMotionPushedBack, kMotionFrames);
    }
    if (time < 4) {
        yaw = fn_7F17427C(&self->mControl.mPosition, &self->mTouch.x80_) + 256;
        self->mControl.mStep.x = 64.0f * fn_7F174330(yaw);
        self->mControl.mStep.z = 64.0f * fn_7F17438C(yaw);
    }
    if (LoneMotionEnded(self)) {
        LoneClearFlags(self, kLoneCantBeHit);
        self->mEyes = 1;
        if (self->mScene == kSceneOut) {
            LoneSetAct(self, fn_7F4385AC);
        } else if (self->mSnakeBits & kSnakeInZone1) {
            LoneSetAct(self, fn_7F438918);
        } else {
            LoneSetAct(self, fn_7F4385AC);
        }
        if (!LoneHasFlags(self, 0x10000000)) {
            SoundPlayAt(0x53, &self->mControl.mPosition, 1);
            NewPadVibration(sShake1, 1);
            NewPadVibration(sShake2, 2);
            fn_7F22DA88(self->mHeadMark, 0x20008000);
        }
    }
}

/* He is knocked down. */
void fn_7F43A550(LoneGuard* self, s32 time) {
    if (time == 0) {
        self->mEyes = 5;
        LoneSetFlags(self, kLoneCantBeHit);
        LoneSetMotion(self, 25, kMotionFrames);
        self->mTarget.mDamage->mLife--;
        self->mShakeStrength = 4;
    }
    if (time > 2 && time < 10) {
        LoneTurnFromWall(self);
    }
    if (LoneMotionEnded(self)) {
        self->mShakeStrength = 1;
        LoneSetAct(self, fn_7F43A754);
    } else {
        if (time > 32) {
            EaseAllBy8(&self->mSpeed, &lbl_7F493220, 3);
        }
        self->mControl.mStep.x = self->mSpeed.x;
        self->mControl.mStep.z = self->mSpeed.z;
    }
}

/* Snake has thrown him. */
void fn_7F43A628(LoneGuard* self, s32 time) {
    if (time == 0) {
        LoneSetMotion(self, 24, kMotionFrames);
        self->mControl.mTurn.y = HOLDER(self)->mRotation.y;
        self->mTarget.mDamage->mLife--;
        self->mTarget.mDamage->x16_++;
        self->mShakeStrength = 4;
    }
    if (time > 2 && time < 10) {
        LoneTurnFromWall(self);
    }
    if (time == 40) {
        SoundPlayFull(&self->mControl.mPosition, 0x100);
        SoundPlayFull(&self->mControl.mPosition, 0x33);
    }
    if (LoneMotionEnded(self)) {
        self->mShakeStrength = 2;
        LoneSetAct(self, fn_7F43A754);
        self->mTarget.mHit &= ~2LL;
        if (self->mTouched.mOther != NULL) {
            self->mTouched.mOther->xc_ |= kHoldStarts;
            self->mTouched.mOther->xc_ &= ~kHoldThrown;
            self->mTouched.mOther = NULL;
        }
        self->mTouched.xc_ = 0;
    }
}

/* He lies there. */
static void fn_7F43A754(LoneGuard* self, s32 time) {
    s32 motion;

    if (time == 0) {
        self->mEyes = 5;
        LoneHideOnRadar(self);
        LoneSetFlags(self, kLoneCantBeHit);
        if (self->mMotion == 25 || self->mMotion == 24) {
            self->mControl.mTurn.y += 2048;
            self->mControl.mRotation.y = self->mControl.mTurn.y;
        }
        self->mTarget.mFlags |= 0x20;
        self->mTouch.mFlags |= 0x20;
        switch (self->mShakeStrength) {
        case 1:
            motion = 15;
            break;
        case 2:
            motion = 28;
            break;
        case 3:
            motion = 40;
            break;
        }
        LoneSetMotion(self, motion, kMotionFrames);
    }
    self->mGunFlags = kLoneGunShown;
    if (self->mSnakeBits & kSnakeInZone2) {
        self->mTarget.mDamage->x16_ = kLoneHitsMost;
    }
    if (self->mTarget.mDamage->x16_ >= kLoneHitsMost) {
        ScriptCall(self->mScripts[3], NULL);
    }
    if (time == 96) {
        LoneSetAct(self, fn_7F43A87C);
    }
}

/* He gets up again. */
static void fn_7F43A87C(LoneGuard* self, s32 time) {
    s32 motion;
    s32 i;

    if (time == 0) {
        self->mEyes = 1;
        motion = 26;
        if (self->mShakeStrength == 1) {
            motion = 27;
        }
        self->mShakeStrength = 0;
        LoneSetMotion(self, motion, kMotionFrames);
    }
    if ((self->mSnakeBits & kSnakeInZone2) && self->mTarget.mDamage->mLife > 0 && self->mTarget.mDamage->x16_ < kLoneHitsMost) {
        fn_7F02D178(0);
        for (i = 0; i < 4; i++) {
            gPads[i].mFlags |= kPadsHeld;
        }
        GameStatusSet(kInTheScene);
        HudFlagsSet(15);
    }
    if (LoneMotionEnded(self)) {
        self->mTarget.mFlags &= ~0x20;
        self->mTouch.mFlags &= ~0x20;
        LoneClearFlags(self, kLoneCantBeHit);
        if (self->mTarget.mDamage->mLife <= 0 || self->mTarget.mDamage->x16_ >= kLoneHitsMost) {
            LoneSetAct(self, fn_7F43B6E0);
        } else if (self->mSnakeBits & kSnakeInZone2) {
            LoneSetAct(self, fn_7F439740);
        } else if (self->mScene == kSceneOut) {
            LoneSetAct(self, fn_7F4385AC);
        } else if (self->mSnakeBits & kSnakeInZone1) {
            LoneSetAct(self, fn_7F438918);
        } else {
            LoneSetAct(self, fn_7F4385AC);
        }
        if (!LoneHasFlags(self, 0x10000000)) {
            SoundPlayAt(0x53, &self->mControl.mPosition, 1);
            NewPadVibration(sShake1, 1);
            NewPadVibration(sShake2, 2);
            fn_7F22DA88(self->mHeadMark, 0x20008000);
        }
        LoneShowOnRadar(self);
    }
}

/* What Snake does with him now, if that is something else than before: the act for it. 1: another one began. */
static s32 HeldGoOn(LoneGuard* self, s32 before) {
    if (gState->x11a_ == before) {
        return 0;
    }
    switch (gState->x11a_) {
    case 0x13:
        LoneSetAct(self, fn_7F43ADA8);
        return 1;
    case 0x14:
        LoneSetAct(self, fn_7F43B314);
        return 1;
    case 0x15:
    case 0x86:
        LoneSetAct(self, fn_7F43B3B8);
        return 1;
    case 0x16:
        LoneSetAct(self, fn_7F43B4D0);
        return 1;
    case 0x85:
        LoneSetAct(self, fn_7F43AFF0);
        return 1;
    default:
        LoneSetAct(self, fn_7F43B138);
        return 1;
    }
}

static void HeldCheck(LoneGuard* self) {
    if (self->mTouched.xc_ & kHoldKills) {
        if (self->mTouched.mOther != NULL) {
            self->mTouched.mOther->xc_ |= kHoldStarts;
        }
        self->mControl.mStep.y = 0.0f;
        LoneSetAct(self, fn_7F43B3B8);
    }
    if (self->mTarget.mDamage->x16_ >= kLoneHitsMost) {
        LoneSetAct(self, fn_7F43B138);
    }
    if (self->mTouched.xc_ & kHoldTightens) {
        self->mTouched.xc_ &= ~kHoldTightens;
        LoneSetAct(self, fn_7F43B314);
    }
}

/* He is moved to where Snake holds him, but not into a wall. */
static void HeldFollow(LoneGuard* self) {
    Control* holder;
    Vec4 way;
    Vec4 to;
    Vec4 from;
    f32 length;

    self->mBody.mFlags |= 1;
    self->mTouch.mFlags &= ~0x80;
    holder = HOLDER(self);
    from = holder->mPosition;
    TransformMake(&from, &holder->mRotation);
    TransformPoints(&sHeldPlace, &to, 1);
    from.y = holder->x38_[1] + holder->x38_[0];
    if (fn_7F10B744(self->mControl.mMap, &from, &to, 15, 32, 32)) {
        fn_7F10B7A4(&way);
        length = VecLength(&way) - 8.0f;
        if (length <= 0.0f) {
            length = 0.0f;
        }
        VecSetLength(&way, &way, 1.0f, length);
        PSVEC4Add(&from, &way, &to);
    }
    self->mControl.mTurn.y = HOLDER(self)->mRotation.y;
    self->mControl.mStep.x += to.x - self->mControl.mPosition.x;
    self->mControl.mPosition.y = EaseFIn(self->mControl.mPosition.y, to.y, 0);
    self->mControl.mStep.z += to.z - self->mControl.mPosition.z;
    TargetSetPlace(&self->mTarget, &self->mControl.mPosition, gCurrentMap);
    TargetSetPlace(&self->mTouch, &self->mControl.mPosition, gCurrentMap);
}

/* Snake holds him. */
static void fn_7F43ADA8(LoneGuard* self, s32 time) {
    if (time == 0) {
        self->mEyes = 1;
        LoneSetMotion(self, 18, kMotionFrames);
        LoneSetFlags(self, kLoneHeld);
        self->mControl.mTurn.y = gSnakeControl->mTurn.y;
        self->mHeldTime = 0;
    }
    HeldCheck(self);
    HeldFollow(self);
    if (++self->mHeldTime == 180) {
        LoneSetAct(self, fn_7F43AE90);
    }
    if (!HeldGoOn(self, 0x13) && (self->mSnakeBits & kSnakeInZone2)) {
        self->mTarget.mDamage->x16_ = kLoneHitsMost;
        SoundPlayFull(&self->mControl.mPosition, 0x101);
        LoneSetAct(self, fn_7F43B138);
    }
}

/* He struggles, */
static void fn_7F43AE90(LoneGuard* self, s32 time) {
    if (time == 0) {
        LoneSetMotion(self, 21, kMotionFrames);
    }
    if (self->mHeldTime % 8 == 0) {
        NewPadVibration(sHeldLongShake, 2);
    }
    HeldCheck(self);
    HeldFollow(self);
    if (time == 120) {
        LoneSetAct(self, fn_7F43AFF0);
        return;
    }
    switch (gState->x11a_) {
    case 0x13:
    case 0x16:
        break;
    case 0x14:
        LoneSetAct(self, fn_7F43B314);
        break;
    case 0x15:
    case 0x86:
        LoneSetAct(self, fn_7F43B3B8);
        break;
    case 0x85:
        LoneSetAct(self, fn_7F43AFF0);
        break;
    default:
        LoneSetAct(self, fn_7F43B138);
        break;
    }
    if (self->mSnakeBits & kSnakeInZone2) {
        self->mTarget.mDamage->x16_ = kLoneHitsMost;
        SoundPlayFull(&self->mControl.mPosition, 0x101);
        LoneSetAct(self, fn_7F43B138);
    }
}

/* Snake doesn't hold him any more. */
#define LONE_FREE(self) \
    if ((self)->mTouched.mOther != NULL) { \
        (self)->mTouched.mOther->xc_ |= kHoldLetGo | kHoldStarts; \
        (self)->mTouched.mOther = NULL; \
    } \
    (self)->mTouched.xc_ = 0

/* He strikes back: with his fist if Snake is near enough, else with the gun. */
#define LONE_STRIKE_BACK(self) \
    if (LoneSnakeDistance(self) < 1000) { \
        LoneSetAct(self, fn_7F438DA0); \
    } else { \
        LoneSetAct(self, fn_7F438AC4); \
    }

/* and frees himself. */
static void fn_7F43AFF0(LoneGuard* self, s32 time) {
    if (time == 0) {
        self->mBody.mFlags &= ~1;
        LoneSetMotion(self, 16, kMotionFrames);
    }
    if (LoneMotionEnded(self)) {
        LONE_FREE(self);
        self->mTouch.mFlags |= 0x80;
        LoneClearFlags(self, kLoneHeld);
        if (self->mSnakeBits & kSnakeInZone1) {
            if (self->mScene != kSceneOut) {
                self->mNextAct = fn_7F438918;
            } else {
                self->mNextAct = fn_7F4385AC;
            }
            LONE_STRIKE_BACK(self);
        } else {
            self->mNextAct = fn_7F4385AC;
            LONE_STRIKE_BACK(self);
        }
    }
}

/* Snake lets him go. */
void fn_7F43B138(LoneGuard* self, s32 time) {
    if (self->mSnakeBits & kSnakeInZone2) {
        self->mTarget.mDamage->x16_ = kLoneHitsMost;
    }
    if (self->mTarget.mDamage->x16_ >= kLoneHitsMost) {
        if (time == 0) {
            self->mEyes = 5;
            self->mBody.mFlags &= ~1;
            LONE_FREE(self);
        }
        LoneClearFlags(self, kLoneHeld);
        LoneSetAct(self, fn_7F43B6E0);
        return;
    }
    if (time == 0) {
        self->mBody.mFlags &= ~1;
        LoneSetMotion(self, 19, kMotionFrames);
        LONE_FREE(self);
    }
    if (LoneMotionEnded(self)) {
        self->mTouch.mFlags |= 0x80;
        LoneClearFlags(self, kLoneHeld);
        if (self->mSnakeBits & kSnakeInZone1) {
            if (self->mScene != kSceneOut) {
                self->mNextAct = fn_7F438918;
            } else {
                self->mNextAct = fn_7F4385AC;
            }
            LONE_STRIKE_BACK(self);
        } else {
            self->mNextAct = fn_7F4385AC;
            LONE_STRIKE_BACK(self);
        }
    }
}

/* Snake chokes him: ten times are too many. */
void fn_7F43B314(LoneGuard* self, s32 time) {
    if (time == 0) {
        self->mEyes = 5;
        SoundPlayFull(&self->mControl.mPosition, 0x114);
        LoneSetMotion(self, 22, kMotionFrames);
        self->mTarget.mDamage->x16_++;
    }
    HeldCheck(self);
    HeldFollow(self);
    if (LoneMotionEnded(self)) {
        LoneSetAct(self, fn_7F43ADA8);
    }
    if (HeldGoOn(self, 0x14)) {
        return;
    }
}

/* Snake breaks his neck. */
void fn_7F43B3B8(LoneGuard* self, s32 time) {
    if (time == 0) {
        self->mEyes = 5;
        LoneHideOnRadar(self);
        SoundPlayFull(&self->mControl.mPosition, 0x101);
        SoundPlayFull(&self->mControl.mPosition, 0x118);
        LoneSetMotion(self, 17, kMotionFrames);
        self->mTarget.mDamage->mLife -= 255;
        gState->x16c_++;
    }
    if (time < 75) {
        Vec4 step;

        step.x = 2.0f;
        step.y = -0.5f;
        step.z = 1.75f;
        TransformDirections(&step, &self->mControl.mStep, 1);
    }
    if (time == 160) {
        SoundPlayFull(&self->mControl.mPosition, 0x33);
    }
    if (LoneMotionEnded(self)) {
        LoneClearFlags(self, kLoneHeld);
        self->mShakeStrength = 2;
        LoneSetAct(self, fn_7F43B590);
    }
}

/* Snake drags him along. */
static void fn_7F43B4D0(LoneGuard* self, s32 time) {
    if (time == 0) {
        self->mEyes = 1;
        LoneSetMotion(self, 23, kMotionFrames);
    }
    HeldCheck(self);
    HeldFollow(self);
    if (++self->mHeldTime == 180) {
        LoneSetAct(self, fn_7F43AE90);
    }
    if (!HeldGoOn(self, 0x16) && (self->mSnakeBits & kSnakeInZone2)) {
        self->mTarget.mDamage->x16_ = kLoneHitsMost;
        SoundPlayFull(&self->mControl.mPosition, 0x101);
        LoneSetAct(self, fn_7F43B138);
    }
}

/* He is dead: he blinks and is gone. */
static void fn_7F43B590(LoneGuard* self, s32 time) {
    s32 motion;
    s32 i;

    if (time == 0) {
        self->mAim.mFlags |= 0x10;
        LoneHideOnRadar(self);
        motion = 28;
        if (self->mShakeStrength == 1) {
            motion = 37;
        }
        self->mPlace = 0;
        LoneSetMotion(self, motion, kMotionFrames);
        fn_7F024060(&self->mControl, 0);
        self->mTarget.mFlags |= 0x20;
        self->mTouch.mFlags |= 0x20;
        LoneSetAlarm(self, 0);
        ScriptCall(self->mScripts[5], NULL);
        LoneSetFlags(self, kLoneOut);
        self->mAim.mFlags |= 0x10;
    }
    if (time & 2) {
        self->mBody.mObject->mFlags |= 0x3000;
    } else {
        self->mBody.mObject->mFlags &= ~0x3000;
    }
    self->mGunFlags = kLoneGunShown;
    if (time == 72) {
        LoneSetFlags(self, kLoneOut);
        ScriptCall(self->mScripts[3], NULL);
        LoneTellEnd(self);
        for (i = 0; i < 4; i++) {
            gPads[i].mFlags &= ~kPadsHeld;
        }
        ActorEnd(self);
    }
}

/* He dies. */
void fn_7F43B6E0(LoneGuard* self, s32 time) {
    if (time == 0) {
        self->mEyes = 5;
        self->mShakeStrength = 1;
        self->mAim.mFlags |= 0x10;
        LoneHideOnRadar(self);
        LoneSetMotion(self, 36, kMotionFrames);
        self->mTarget.mFlags &= ~0x17;
        self->mTouch.mFlags &= ~0x80;
        self->mTarget.mFlags |= 0x20;
        self->mTouch.mFlags |= 0x20;
        ScriptCall(self->mScripts[3], NULL);
    }
    self->mGunFlags = kLoneGunShown;
    LoneNoteSnakeNear(self);
    if (time == 72) {
        LoneTellEnd(self);
    }
    switch (self->mStep) {
    case 0:
        if (time == 44) {
            SoundPlayAt(0x51, &self->mControl.mPosition, 1);
        }
        if (time == 88) {
            SoundPlayAt(0x33, &self->mControl.mPosition, 1);
        }
        if (LoneMotionEnded(self)) {
            LoneSetAlarm(self, 0);
            ScriptCall(self->mScripts[5], NULL);
            LoneSetMotion(self, 37, kMotionFrames);
            self->mStep++;
            fn_7F22DA88(self->mHeadMark, 0x20000001);
        }
        break;
    case 1:
        self->mCount++;
        if (self->mCount == 64) {
            LoneSetFlags(self, kLoneOut);
        }
        break;
    }
}

/* He hears something and goes back to his post in a scene. */
void fn_7F43B868(LoneGuard* self, s32 time) {
    s32 i;

    if (time == 0) {
        fn_7F02D178(0);
        HudFlagsSet(15);
        LoneSetMotion(self, 0, kMotionFrames);
        for (i = 0; i < 4; i++) {
            gPads[i].mFlags |= kPadsHeld;
        }
        GameStatusSet(kInTheScene);
        CaveWaySetGoal(&self->mWay, self->mControl.mMap, self->mPost);
    }
    if (time == 16) {
        SoundPlayFull(&self->mControl.mPosition, 0x727);
    }
    if (time >= 96) {
        if (time == 96) {
            LoneSetMotion(self, 1, kMotionFrames);
            SpeechAddVoice(self->mVoices[9]);
            SpeechAddText(self->mTexts[9]);
            LoneTurnBones(self);
        }
        switch (self->mStep) {
        case 0:
            CaveWayTurn(&self->mWay, &self->mControl);
            if (CaveWayLeft(&self->mWay, &self->mControl.mPosition) < 500) {
                self->mStep++;
            }
            break;
        case 1:
            LoneSetMotion(self, 0, kMotionFrames);
            self->mStep++;
            break;
        case 2:
            self->mControl.mTurn.y = -1024;
            LoneSetAct(self, fn_7F43B9F4);
            break;
        }
    }
}

/* There the picture goes dark, and he leaves. */
static void fn_7F43B9F4(LoneGuard* self, s32 time) {
    Vec4 way;
    s32 i;

    if (time == 0) {
        if (SnakeStatus(0, 0x8000000000200000LL)) {
            LoneSetFlags(self, kLoneSeesSnake2);
        }
        LoneSetMotion(self, 35, kMotionFrames);
        VecSubtract(&self->mControl.mPosition, &gSnakePosition, &way);
        gSnakeControl->mTurn.y = VecYaw(&way);
    }
    if (time == 48) {
        ScriptCall(self->mScripts[1], NULL);
    }
    switch (self->mStep) {
    case 0:
        if (!SpeechPlays()) {
            LoneClearTurns(self);
            fn_7F1F3158(0, 0, 0, 0, 1, 0, 150, -1, &self->mControl.mPosition);
            self->mStep++;
        }
        break;
    case 1:
        if (++self->mCount == 160) {
            for (i = 0; i < 4; i++) {
                gPads[i].mFlags &= ~kPadsHeld;
            }
            GameStatusClear(kInTheScene);
            LoneLeave(self);
        }
        break;
    }
}

/* Messages to him: 0 or 1. */
static void LoneReadMessages(LoneGuard* self) {
    s32 count = self->mControl.mMessageCount;
    Message* message;
    s32 left;

    if (count != 0) {
        message = self->mControl.mMessages + count - 1;
        for (left = count; left > 0; left--, message--) {
            if (message->mWordCount >= 1) {
                if (message->mWords[0] == 0) {
                    LoneClearFlags(self, 0x100000);
                } else if (message->mWords[0] == 1) {
                    LoneSetFlags(self, 0x100000);
                }
            }
        }
    }
}

/* What he does by himself; time counts from 0 in each mode. */
static void LoneMode0(LoneGuard* self, s32 time) {
    if (time == 0) {
        LoneSetFlags(self, kLoneFlag80000000);
        if (LoneHasFlags(self, 0x400000) && self->xd5c_ == 1) {
            self->xd5c_ = 0;
            LoneSetAct(self, fn_7F43B868);
        } else {
            LoneSetAct(self, fn_7F43753C);
        }
    }
    if (self->mAct == fn_7F43B868 || self->mAct == fn_7F43B9F4 || self->mAct == fn_7F439C8C || self->mAct == fn_7F438188) {
        return;
    }
    fn_7F435FAC(self);
    if (self->mAct == fn_7F439C8C) {
        return;
    }
    if (LoneHasFlags(self, 0x40000000)) {
        LoneClearFlags(self, 0x40000000);
    }
    fn_7F435B68(self, fn_7F43753C);
    if (self->mAct != fn_7F4370D0 && self->mAct != fn_7F437388 && time >= 960 && !SpeechPlays()) {
        self->mModeTime = 0;
        if (LoneHasFlags(self, 0x400000)) {
            LoneSetMode(self, 2);
            self->xd5c_++;
        } else if (LoneHasFlags(self, 4)) {
            LoneSetMode(self, 1);
            LoneClearFlags(self, 4);
        } else {
            LoneSetMode(self, 3);
            LoneSetFlags(self, 4);
        }
    }
}

static void LoneMode1(LoneGuard* self, s32 time) {
    if (time == 0) {
        LoneSetFlags(self, kLoneFlag80000000);
        LoneSetAct(self, fn_7F4372E0);
    }
}

static void LoneMode2(LoneGuard* self, s32 time) {
    if (time == 0) {
        LoneSetFlags(self, kLoneFlag80000000);
        LoneSetAct(self, fn_7F4378A8);
        LoneSetWay(self, 0);
    }
    if (self->mAct != fn_7F439C8C) {
        fn_7F435FAC(self);
    }
    if (self->mAct != fn_7F439C8C && LoneHasFlags(self, 0x40000000)) {
        LoneClearFlags(self, 0x40000000);
    }
}

static void LoneMode3(LoneGuard* self, s32 time) {
    if (time == 0) {
        LoneSetFlags(self, kLoneFlag80000000);
        LoneSetAct(self, fn_7F437A88);
        LoneSetWay(self, 1);
    }
}

static void LoneMode4(LoneGuard* self, s32 time) {
    if (time == 0) {
        LoneSetFlags(self, kLoneFlag80000000);
        LoneShowOnRadar(self);
        LoneSetFlags(self, kLoneFlag20);
        LoneSetFlags(self, 4);
        LoneSetAct(self, fn_7F437C34);
        if (gOtaconLeft == 1) {
            gOtaconLeft = 0;
            LoneSetAct(self, fn_7F437E14);
        }
        LoneSetWay(self, 2);
    }
    if (self->mScene == kSceneOut && !(self->mSnakeBits & kSnakeInZone1)) {
        LoneSetMode(self, 8);
    } else if (!LoneHasFlags(self, kLoneFlag20)) {
        if (self->mScene == kSceneOut) {
            LoneClearFlags(self, kLoneFlag80000000);
            TargetAddFlags(&self->mTarget, 0x2000013);
            TargetAddFlags(&self->mTouch, 0x2000080);
            LoneSetMode(self, 8);
        } else {
            if (self->mAct != fn_7F439C8C) {
                fn_7F435FAC(self);
            }
            if (self->mAct != fn_7F439C8C && LoneHasFlags(self, 0x40000000)) {
                LoneClearFlags(self, 0x40000000);
            }
        }
    }
}

static void LoneMode5(LoneGuard* self, s32 time) {
    if (time == 0) {
        LoneSetFlags(self, kLoneFlag80000000);
        LoneSetFlags(self, 4);
        LoneSetWay(self, 2);
        self->mPoint += 2;
        self->mMode = 4;
        LoneSetAct(self, fn_7F437E7C);
        LoneSetFlags(self, kLoneFlag20);
    }
}

static void LoneMode6(LoneGuard* self, s32 time) {
    if (time == 0) {
        lbl_805B1A98 = 1;
        LoneSetFlags(self, kLoneFlag80000000);
        LoneSetAct(self, fn_7F43823C);
        self->mMarkColor |= 2;
    }
    self->mGunFlags = 0;
    fn_7F437040(&self->mTarget);
    LoneClearFlags(self, kLoneHeld);
    self->mTarget.mFlags &= ~0x20;
    self->mTouch.mFlags &= ~0x20;
}

static void LoneMode7(LoneGuard* self, s32 time) {
    if (time == 0) {
        self->mMarkColor |= 2;
        lbl_805B1A98 = 2;
        LoneSetFlags(self, kLoneFlag80000000);
        LoneSetAct(self, fn_7F439608);
        self->mPlace = 0;
    }
    self->mGunFlags = 0;
    fn_7F437040(&self->mTarget);
    LoneClearFlags(self, kLoneHeld);
    self->mTarget.mFlags &= ~0x20;
}

static void LoneMode8(LoneGuard* self, s32 time) {
    if (time == 0) {
        self->mMarkColor |= 2;
        lbl_805B1A98 = 3;
        LoneClearFlags(self, kLoneFlag80000000);
        TargetAddFlags(&self->mTarget, 0x2000013);
        TargetAddFlags(&self->mTouch, 0x2000080);
        SpeechClear();
        SpeechAddLater(self->mVoices[13], 40);
        SpeechSetLaterText(self->mTexts[13]);
        NewPadVibration(sShake1, 1);
        NewPadVibration(sShake2, 2);
        SoundPlayAt(0x53, &self->mControl.mPosition, 1);
        fn_7F22DA88(self->mHeadMark, 0x20008000);
        LoneSetAct(self, fn_7F4385AC);
    }
    self->mGunFlags = 0;
    fn_7F437040(&self->mTarget);
    LoneClearFlags(self, kLoneHeld);
    self->mTarget.mFlags &= ~0x20;
    self->mTouch.mFlags &= ~0x20;
}

void fn_7F43C348(LoneGuard* self) {
    s32 time;
    LoneGuardAct act;

    LoneReadMessages(self);
    LoneUpdateSnakeBits(self);
    fn_7F435EA8(self);
    LoneBeginMode(self);
    fn_7F436AD4(self);
    fn_7F436F90(self);
    SpeechUpdate();
    if (LoneHasFlags(self, 0x10000000)) {
        gState->x4ec_ = 255;
    }
    time = self->mModeTime;
    if (time < 32000) {
        self->mModeTime = time + 1;
    }
    switch (self->mMode) {
    case 0:
        LoneMode0(self, time);
        break;
    case 1:
        LoneMode1(self, time);
        break;
    case 2:
        LoneMode2(self, time);
        break;
    case 3:
        LoneMode3(self, time);
        break;
    case 4:
        LoneMode4(self, time);
        break;
    case 5:
        LoneMode5(self, time);
        break;
    case 6:
        LoneMode6(self, time);
        break;
    case 7:
        LoneMode7(self, time);
        break;
    case 8:
        LoneMode8(self, time);
        break;
    }
    time = self->mTime;
    act = self->mAct;
    self->mTime = time + 1;
    if (self->mTime == 0) {
        self->mTime = 1;
    }
    act(self, time);
    fn_7F436CD4(self);
    MotionSetSounds(self->mBody.mMotion, gCurrentMap, 1, (u32)self->mControl.mGroundKinds[0] >> 28, 0);
    LoneStepSounds(self);
}
