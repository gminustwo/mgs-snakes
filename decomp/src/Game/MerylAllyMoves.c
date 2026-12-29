#include "Game/MantisBoss.h"
#include "Game/MerylAlly.h"
#include "Engine/Ease.h"
#include "Engine/GameState.h"
#include "Engine/Message.h"
#include "Engine/Script.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/CameraWork.h"
#include "Game/Effects.h"
#include "Game/GameTask.h"
#include "Game/Ground.h"
#include "Game/Items.h"
#include "Game/PadVibration.h"
#include "Game/SoundPlace.h"
#include "Game/SpeechQueue.h"
#include "Game/Status.h"
#include "Game/Walls.h"
#include "Sdk/MTX.h"

/* Meryl beside Snake, the second half: she is knocked down, held, dragged and dies; waits, follows and strikes; and what goes on in each of
   her modes. The first half is in MerylAllyActs.c. */


void fn_7F2D8350(void* r3, s32 r4, Vec4* at, f32 f1);

static s32 AllyFollowHold(MerylAlly* self, s32 action);
static void AllyStayInArms(MerylAlly* self, s32 kind);
static void AllyStruggles(MerylAlly* self, s32 time);
static void AllyGotFree(MerylAlly* self, s32 time);
static void AllyIsLetGo(MerylAlly* self, s32 time);
static void AllyIsChoked(MerylAlly* self, s32 time);
static void AllyNeckBreaks(MerylAlly* self, s32 time);
static void AllyIsHeldStill(MerylAlly* self, s32 time);
static void AllyLeavesCorner(MerylAlly* self, s32 time);
static void AllyIsHeldUp(MerylAlly* self, s32 time);
static void AllyIsDragged(MerylAlly* self, s32 time);
static void AllyIsDropped(MerylAlly* self, s32 time);
static s32 AllyMoveToHands(MerylAlly* self, s32 frames);
static void AllyTakenPlace(MerylAlly* self, Vec4* to);
static s32 AllyStayInHands(MerylAlly* self, s32 frames);
static void AllyDraggedPlace(MerylAlly* self, Vec4* to);
static void AllyGoToPost(MerylAlly* self, s32 time);
static void AllyGoesAfter(MerylAlly* self, s32 time);
static void AllyGoesAhead(MerylAlly* self, s32 time);
static void AllyLiesWounded(MerylAlly* self, s32 time);
static void AllyWatchBegins(MerylAlly* self, s32 time);
static void AllySceneBegins(MerylAlly* self, s32 time);
static void AllyStandsUp(MerylAlly* self, s32 time);
static void AllyWakesUp(MerylAlly* self, s32 time);
static void AllyMessages(MerylAlly* self);
static void AllyModeFollows(MerylAlly* self, s32 time);
static void AllyModeWarns(MerylAlly* self, s32 time);
static void AllyModeWatched(MerylAlly* self, s32 time);
static void AllyModeHidden(MerylAlly* self, s32 time);
static void AllyModePossessed(MerylAlly* self, s32 time);
static void AllyModeDown(MerylAlly* self, s32 time);
static void AllyModeLies(MerylAlly* self, s32 time);
static void AllyModeGetsUp(MerylAlly* self, s32 time);
static void AllyModeShoots(MerylAlly* self, s32 time);

enum { kPadAllOff = kPadOff | kPadOffByScript | kPadOffInPause };

#define MOTION(self) ((self)->mBody.mMotion->mLayers->mNumber)

#define PADS_OFF()                                  \
    for (i = 0; i < kPads; i++) {                   \
        gPads[i].mFlags |= kPadAllOff;              \
    }
#define PADS_ON()                                   \
    for (i = 0; i < kPads; i++) {                   \
        gPads[i].mFlags &= ~kPadAllOff;             \
    }

/* she is less than half a meter above the ground */
#define SHAKE_NEAR_GROUND(control)                                          \
    if ((control)->mPosition.y - (control)->mGround < 500.0f) {             \
        self->mShakeStrength = 1;                                           \
    }

void fn_7F07F98C(MerylAlly* self, s32 time) {
    s32 motion;
    s32 i;
    MerylAct act;

    if (time == 0) {
        fn_7F07E2A8(self, 0);
        fn_7F07D0AC(self, 1);
        TargetClearFlagsCopy(self->mTargets, 0x102);
        fn_7F07D130(self, 0x40000);
        fn_7F03C1BC(&self->mMark, 2);
        fn_7F2F6FA4(4, &self->mBody, 0, 180, 16);
        switch (self->mHurtKind) {
        case 0:
        case 1:
        case 3:
            self->mHurtKind = -1;
            motion = 0x15;
            break;
        case 4:
            self->mControl.mRotation.y += 0x800;
            self->mControl.mRotation.y &= 0xFFF;
            self->mControl.mTurn.y = self->mControl.mRotation.y;
            self->mHurtKind = -1;
        default:
            switch (self->mFall) {
            case 1:
                motion = 0x15;
                break;
            case 2:
                motion = 0x22;
                break;
            case 3:
                motion = 0x14;
                break;
            }
            break;
        }
        fn_7F07CFF4(self, motion);
    }
    if (self->mControl.mHeight > 500.0f) {
        self->mLies = 0;
        self->mShakeStrength = 0;
    }
    if (fn_7F07D16C(self)) {
        self->mFall = 0;
        fn_7F07D108(self, 4);
        fn_7F07D108(self, 0x4000);
        fn_7F07D108(self, 0x1000);
        fn_7F07D108(self, 0x8000);
        fn_7F07E308(self);
        fn_7F07D130(self, 1);
        if (self->mScene == 3) {
            fn_7F07E308(self);
        }
        for (i = kFigureTargets - 1; i >= 0; i--) {
            self->mTargets[i].mFlags &= ~0x20;
        }
        switch (self->mMode) {
        case 0:
        case 1:
            act = fn_7F082E80;
            break;
        case 4:
            act = fn_7F082690;
            break;
        case 6:
            act = fn_7F0829BC;
            break;
        default:
            act = fn_7F082350;
            break;
        }
        fn_7F07CF30(self, act);
        self->x1214_ = 0;
        lbl_80558F10 = 0;
    }
}

/* Snake does something else with her than before: she goes over to that. 1: she did */
static s32 AllyFollowHold(MerylAlly* self, s32 action) {
    if (gState->x11a_ == action) {
        return 0;
    }
    switch (SnakeActorPtr->mMotion->mLayers->mNumber) {
    case 0x13:
        if (action == 0x16) {
            self->mIsLetGo = 1;
        } else {
            self->mIsLetGo = 0;
        }
        if (action == 0x14) {
            self->mIsChoked = 1;
        } else {
            self->mIsChoked = 0;
        }
        fn_7F07CF30(self, fn_7F07FF74);
        break;
    case 0x14:
        fn_7F07CF30(self, AllyIsChoked);
        return 1;
    case 0x15:
    case 0x86:
        fn_7F07CF30(self, AllyNeckBreaks);
        return 1;
    case 0x16:
        fn_7F07CF30(self, AllyIsHeldStill);
        return 1;
    default:
        fn_7F07E3A0(self->mTargets);
        fn_7F07CF30(self, AllyIsLetGo);
        return 1;
    }
    return 0;
}

static Vec4 sHeldAt0 = {15.248f, -13.834f, 262.5f, 0.0f};
static Vec4 sHeldAt1 = {100.248f, -13.834f, 262.5f, 0.0f};
static Vec4 sHeldAt2 = {15.248f, -13.834f, 262.5f, 0.0f};
static Vec4 sHeldAt3 = {15.248f, -13.834f, 262.5f, 0.0f};

/* She goes along with the one who holds her, but not through walls. */
static void AllyStayInArms(MerylAlly* self, s32 kind) {
    Vec4 way;
    Vec4 to;
    Vec4 from;
    Vec4 offset;
    Control* control;

    switch (kind) {
    case 0:
        offset = sHeldAt0;
        break;
    case 1:
        offset = sHeldAt1;
        break;
    case 2:
        offset = sHeldAt2;
        break;
    case 3:
        offset = sHeldAt3;
        break;
    }
    self->mBody.mFlags |= 1;
    self->mTouch.mFlags &= ~0x80;
    control = self->mHolder->mControl;
    from = control->mPosition;
    TransformMake(&from, &control->mRotation);
    TransformPoints(&offset, &to, 1);
    from.y = control->x38_[1] + control->x38_[0];
    if (fn_7F10B744(self->mControl.mMap, &from, &to, 0xF, 0x20, 0x20)) {
        f32 length;

        fn_7F10B7A4(&way);
        length = VecLength(&way) - 8.0f;
        if (length <= 0.0f) {
            length = 0.0f;
        }
        VecSetLength(&way, &way, 1.0f, length);
        PSVEC4Add(&from, &way, &to);
    }
    self->mControl.mTurn.y = self->mHolder->mControl->mRotation.y;
    self->mControl.mStep.x += to.x - self->mControl.mPosition.x;
    self->mControl.mStep.y += to.y - self->mControl.mPosition.y;
    self->mControl.mStep.z += to.z - self->mControl.mPosition.z;
}

void fn_7F07FF74(MerylAlly* self, s32 time) {
    if (time == 0) {
        self->mHeldKind = 0x13;
        fn_7F07CF50(self, 0xF, 40);
        fn_7F07D0AC(self, 4);
        self->mControl.mTurn.y = gSnakeControl->mTurn.y;
        if (!self->mIsLetGo && !self->mIsChoked) {
            SoundPlayAt(0x6C1, &self->mControl.mPosition, 1);
            self->mHeldTime = 0;
            self->mChokes++;
            if (self->mChokes <= 10) {
                self->mTargets[0].mDamage->x16_ -= 12;
            } else {
                self->mTargets[0].mDamage->mLife = 0;
            }
        }
        fn_7F07D108(self, 4);
    }
    AllyStayInArms(self, 0);
    if (self->mTargets[0].mDamage->mLife <= 0) {
        fn_7F07E0AC();
        if (self->mHolder != NULL) {
            self->mHolder->mFlags |= 1;
            fn_7F07D130(self, 4);
        }
        self->mHeldFlags |= kHeldEnds;
        fn_7F07CF30(self, AllyIsLetGo);
    } else {
        if (++self->mHeldTime >= 180 && self->mTargets[0].mDamage->x16_ > 0) {
            fn_7F07CF30(self, AllyStruggles);
        }
        if (AllyFollowHold(self, 0x13)) {
            return;
        }
    }
}

static u8 sVibrate[] = {7, 4, 0, 0};

/* She struggles free. */
static void AllyStruggles(MerylAlly* self, s32 time) {
    if (time == 0) {
        fn_7F07CF50(self, 0x3D, 4);
    }
    if (time % 8 == 0) {
        NewPadVibration(sVibrate, 1);
        NewPadVibration(sVibrate, 2);
    }
    if (time >= 120) {
        if (self->mHolder != NULL) {
            self->mHolder->mFlags |= 0x20001;
            self->mHolder->x8_ = NULL;
            self->mHolder = NULL;
            self->mHeldFlags = 0;
        }
        fn_7F07CF30(self, AllyGotFree);
    } else {
        AllyStayInArms(self, 2);
        if (gState->x11a_ == 0x13 || gState->x11a_ == 0x16) {
            return;
        }
        if (AllyFollowHold(self, 0x13)) {
            return;
        }
    }
}

static void AllyGotFree(MerylAlly* self, s32 time) {
    s32 i;
    MerylAct act;

    if (time == 0) {
        for (i = 0; i <= 2; i++) {
            fn_7F110AA0(self->mBody.mMotion, i);
        }
        fn_7F042C94(&self->mBody, 0, 0x24, 0, 0xFFFFFF, 40);
        self->mBody.mMotion->mLayers->mFlags |= 0x80000000;
        self->mIsLetGo = 0;
        self->mIsChoked = 0;
    }
    if (fn_7F07D16C(self)) {
        self->mBody.mFlags &= ~1;
        fn_7F07D130(self, 4);
        self->mTouch.mFlags |= 0x80;
        switch (self->mMode) {
        case 0:
        case 1:
            act = fn_7F082E80;
            break;
        case 4:
            act = fn_7F082690;
            break;
        case 6:
            act = fn_7F0829BC;
            break;
        default:
            act = fn_7F082350;
            break;
        }
        fn_7F07CF30(self, act);
    }
}

/* Snake lets go of her: she stands again, or falls down. */
static void AllyIsLetGo(MerylAlly* self, s32 time) {
    MerylAct act;

    if (time == 0) {
        if (self->mDamage.x16_ <= 0) {
            fn_7F07CF50(self, 0x12, 4);
            fn_7F07D0AC(self, 4);
            fn_7F07E2A8(self, 0);
            fn_7F07D120(self, 0x8000);
        } else {
            fn_7F07CF50(self, 0x13, 4);
            fn_7F07D130(self, 4);
        }
        self->mIsLetGo = 0;
        self->mIsChoked = 0;
    }
    SHAKE_NEAR_GROUND(&self->mControl);
    if (self->mControl.mHeight < 500.0f) {
        self->mLies = 1;
    }
    {
        Vec4 step;

        step.x = 2.0f;
        step.y = -0.5f;
        step.z = 1.75f;
        TransformDirections(&step, &self->mControl.mStep, 1);
    }
    if (fn_7F07D16C(self)) {
        self->mTouch.mFlags |= 0x80;
        self->mBody.mFlags &= ~1;
        self->mChokes = 0;
        self->mHeldFlags &= ~kHeldEnds;
        fn_7F07E308(self);
        if (self->mTargets[0].mDamage->x16_ <= 0) {
            self->mFall = 2;
            fn_7F07CF30(self, fn_7F07F4F4);
        } else {
            switch (self->mMode) {
            case 0:
            case 1:
                act = fn_7F082E80;
                break;
            case 4:
                act = fn_7F082690;
                break;
            case 6:
                act = fn_7F0829BC;
                break;
            default:
                act = fn_7F082350;
                break;
            }
            fn_7F07CF30(self, act);
        }
        if (self->mTargets[0].mDamage->x16_ <= 0) {
            self->mChokes = 0;
        }
    }
}

/* Snake chokes her. */
static void AllyIsChoked(MerylAlly* self, s32 time) {
    if (time == 0) {
        self->mHeldKind = 0x14;
        fn_7F07CF50(self, 0x10, 40);
        SoundPlayAt(0x6C1, &self->mControl.mPosition, 1);
        self->mChokes++;
        if (self->mChokes <= 10) {
            self->mTargets[0].mDamage->x16_ -= 12;
        } else {
            self->mTargets[0].mDamage->mLife = 0;
        }
    }
    if (self->mHeldFlags & kHeldThrown) {
        if (self->mHolder != NULL) {
            self->mHolder->mFlags |= 1;
        }
        self->mBody.mFlags &= ~1;
        self->mControl.mStep.y = 0.0f;
        fn_7F07CF30(self, AllyNeckBreaks);
    }
    AllyStayInArms(self, 1);
    if (fn_7F07D16C(self) && self->mTargets[0].mDamage->mLife <= 0) {
        if (self->mHolder != NULL) {
            self->mHolder->mFlags |= 1;
            fn_7F07D130(self, 4);
        }
        self->mHeldFlags |= kHeldEnds;
        fn_7F07E0AC();
        fn_7F07CF30(self, AllyIsLetGo);
    } else {
        if (self->mPad->mPressed & kPadSquare) {
            fn_7F07CF30(self, AllyIsChoked);
        }
        if (AllyFollowHold(self, 0x14)) {
            return;
        }
    }
}

static Vec4 sFallStep;

/* He breaks her neck. */
static void AllyNeckBreaks(MerylAlly* self, s32 time) {
    s32 i;

    if (time == 0) {
        self->mHeldKind = 0x15;
        fn_7F07CF50(self, 0x11, 4);
        self->mTargets[0].mDamage->mLife = 0;
        self->mTargets[0].mDamage->mForce = 0;
        self->mBody.mFlags &= ~1;
        fn_7F07E3A0(self->mTargets);
        for (i = kFigureTargets - 1; i >= 0; i--) {
            self->mTargets[i].mFlags |= 0x20;
        }
        PADS_OFF();
        fn_7F07D120(self, 8);
        fn_7F07E0AC();
        SoundPlayAt(0x6CD, &self->mControl.mPosition, 1);
        if (self->mScene == 2 || self->mScene == 3) {
            SpeechAddLater(self->mVoices[13], 8);
            SpeechSetLaterText(self->mTexts[13]);
        }
    }
    SHAKE_NEAR_GROUND(&self->mControl);
    if (time == 140) {
        SoundPlayAt(0x33, &self->mControl.mPosition, 1);
    }
    if (time < 75) {
        sFallStep.x = 1.5248f;
        sFallStep.y = -1.3834f;
        sFallStep.z = 1.75f;
        TransformDirections(&sFallStep, &self->mControl.mStep, 1);
    }
    if (self->mControl.mHeight < 500.0f) {
        self->mLies = 1;
    }
    if (fn_7F07D16C(self)) {
        fn_7F07CF50(self, 0xE, 4);
        self->mLies = 1;
        fn_7F07D130(self, 4);
        fn_7F07CF30(self, fn_7F080D44);
        if (self->mScene < 2 || self->mScene == kAllyScene4) {
            fn_7F07DDC0(self);
        }
    }
}

/* He holds her, but does nothing. */
static void AllyIsHeldStill(MerylAlly* self, s32 time) {
    if (time == 0) {
        self->mHeldKind = 0x13;
        fn_7F07CF50(self, 0x3C, 4);
    }
    AllyStayInArms(self, 2);
    if (++self->mHeldTime >= 180 && self->mTargets[0].mDamage->x16_ > 0) {
        fn_7F07CF30(self, AllyStruggles);
    }
    if (AllyFollowHold(self, 0x16)) {
        return;
    }
}

/* She dies, and the game is over. */
void fn_7F080954(MerylAlly* self, s32 time) {
    s32 i;

    if (time == 0) {
        self->mMarksKind = 0x60000000;
        fn_7F22DA88(self->mMarks, self->mMarksKind);
        if (self->x1234_ != NULL) {
            ActorEnd(self->x1234_);
            self->x1234_ = NULL;
        }
        if (self->x1238_ != NULL) {
            self->x1238_ = NULL;
        }
        SoundPlayAt(0x6BE, &self->mControl.mPosition, 1);
        fn_7F07CFA4(self, 0, 4, 0);
        switch (self->mHurtKind) {
        case 2:
            fn_7F07CF50(self, 0x2B, 4);
            break;
        case 3:
            fn_7F07CF50(self, 0x21, 4);
            break;
        default:
            fn_7F07CF50(self, 7, 4);
            break;
        }
        fn_7F07D120(self, 0xC);
        fn_7F07E2A8(self, 0);
        ObjectShowInView(SnakeActorPtr->mObject, 0);
        PADS_OFF();
        fn_7F07AA5C(1, 0);
        fn_7F07DDC0(self);
        if (gState->mLife) {
            if (SnakeItemInUse() == 14 || SnakeItemInUse() == 15 || SnakeItemInUse() == 12 || SnakeItemInUse() == 13 || SnakeItemInUse() == 21) {
                gState->mItem = 0;
                gState->mWeapon = 0;
            }
            ScriptCall(self->mScripts[8], NULL);
            ScriptCall(self->mScripts[7], NULL);
        }
        fn_7F07D154(self);
        fn_7F07D2CC(self);
        if (!(gSnakeStatus & 0x620)) {
            gSnakeControl->mTurn.y = VecYaw(&self->mToSnake) + 0x800;
        }
    }
    SHAKE_NEAR_GROUND(&self->mControl);
    switch (self->mHurtKind) {
    case 2:
        if (time == 44) {
            SoundPlayAt(0x51, &self->mControl.mPosition, 1);
        }
        if (time == 100) {
            SoundPlayAt(0x33, &self->mControl.mPosition, 1);
        }
        break;
    case 3:
        if (time == 104) {
            SoundPlayAt(0x51, &self->mControl.mPosition, 1);
        }
        if (time == 206) {
            SoundPlayAt(0x33, &self->mControl.mPosition, 1);
        }
        break;
    default:
        if (time == 88) {
            SoundPlayAt(0x33, &self->mControl.mPosition, 1);
        }
        break;
    }
    switch (self->mStep) {
    case 0:
        if (fn_7F07D16C(self)) {
            switch (self->mHurtKind) {
            case 3:
                fn_7F07CF50(self, 0x27, 4);
                break;
            case 2:
                fn_7F07CF50(self, 0x27, 40);
                self->mHurtKind = -1;
                break;
            default:
                fn_7F07CF50(self, 8, 40);
                break;
            }
            self->mLies = 1;
            self->mStep++;
        }
        break;
    case 1:
        if (fn_7F07E0E4() && !SpeechPlays()) {
            gPlayStopWait = 0;
            gState->x15dc_ = 5;
            PlayEnd(self);
            self->mStep++;
        }
        break;
    }
}

/* She lies dead, killed while she was held or on the floor. */
void fn_7F080D44(MerylAlly* self, s32 time) {
    s32 i;

    if (time == 0) {
        MotionLayer* layer = self->mBody.mMotion->mLayers;

        if (layer->mNumber == 0x15 || layer->mNumber == 0x22 || layer->mNumber == 0x14) {
            layer->mNumber = -1;
            fn_7F07CF50(self, 7, 40);
            self->mFallsAgain = 1;
        }
        self->mMarksKind = 0x60000000;
        fn_7F22DA88(self->mMarks, self->mMarksKind);
        if (self->x1234_ != NULL) {
            ActorEnd(self->x1234_);
            self->x1234_ = NULL;
        }
        if (self->x1238_ != NULL) {
            self->x1238_ = NULL;
        }
        fn_7F07D120(self, 0xC);
        fn_7F07E2A8(self, 0);
        ObjectShowInView(SnakeActorPtr->mObject, 0);
        PADS_OFF();
        if (self->mSpeaks == 1) {
            SpeechAddLater(self->mVoices[8], 8);
            SpeechSetLaterText(self->mTexts[8]);
            self->mSpeaks = 0;
        }
        if (gState->mLife) {
            if (SnakeItemInUse() == 14 || SnakeItemInUse() == 15 || SnakeItemInUse() == 12 || SnakeItemInUse() == 13 || SnakeItemInUse() == 21) {
                gState->mItem = 0;
                gState->mWeapon = 0;
            }
            ScriptCall(self->mScripts[7], NULL);
            ScriptCall(self->mScripts[8], NULL);
        }
        fn_7F07D154(self);
        fn_7F07D2CC(self);
        if (!(gSnakeStatus & 0x620)) {
            gSnakeControl->mTurn.y = VecYaw(&self->mToSnake) + 0x800;
        }
    }
    SHAKE_NEAR_GROUND(&self->mControl);
    if (fn_7F07D16C(self) && self->mFallsAgain == 1) {
        fn_7F07CF50(self, 8, 40);
    }
    switch (self->mStep) {
    case 0:
        if (++self->mStepTime > 192) {
            if (fn_7F07E0E4() && !SpeechPlays()) {
                gPlayStopWait = 0;
                gState->x15dc_ = 5;
                PlayEnd(self);
                self->mStep = 1;
            }
        }
        break;
    }
}

enum { kHitInFront = 0x2E, kHitFromBehind = 0x2F };      /* motions */

static s32 sRanIntoWall;

/* She staggers back from a blow. */
void fn_7F081020(MerylAlly* self, s32 time) {
    Control* control = &self->mControl;
    Target* touch = &self->mTouch;
    s32 motion;
    MerylAct act;

    TargetClearFlagsCopy(self->mTargets, 0x13);
    fn_7F0B1F08(self->mTargets, kTargetOff);
    TargetClearFlagsCopy(touch, 0x2000080);
    fn_7F0B1F08(touch, kTargetOff);
    if (time == 0) {
        s32 yaw = fn_7F17427C(&control->mPosition, &touch->x80_);

        motion = AngleBetween(control->mTurn.y, yaw) > 0x400 ? kHitFromBehind : kHitInFront;
        if (self->mScene == kAllyScene4) {
            SoundPlayAt(0x74C, &control->mPosition, 1);
        } else {
            SoundPlayAt(0x6CC, &control->mPosition, 1);
        }
        fn_7F07CF50(self, motion, 40);
    }
    if ((s8)self->mControl.mWallCount > 0) {
        sRanIntoWall = 1;
    }
    if (self->mBody.mMotion->mLayers->mFlags & 4) {
        if (self->mStrikesBack && (self->mMode == kAllyFollows || self->mMode == kAllyWarns)) {
            fn_7F07CF30(self, fn_7F082E80);
        } else {
            Vec4 way;

            self->mStrikesBack = 0;
            VecSubtract(&gSnakePosition, &self->mControl.mPosition, &way);
            way.y = 0.0f;
            if (VecLength(&way) < 950.0f && sRanIntoWall) {
                fn_7F07CF30(self, AllyLeavesCorner);
                sRanIntoWall = 0;
            } else {
                switch (self->mMode) {
                case 4:
                    act = fn_7F082690;
                    break;
                case 6:
                    act = fn_7F0829BC;
                    break;
                case 8:
                    act = AllyLiesWounded;
                    break;
                default:
                    act = fn_7F082350;
                    break;
                }
                fn_7F07CF30(self, act);
            }
        }
    }
}

/* She goes out of the corner that Snake pushed her into. */
static void AllyLeavesCorner(MerylAlly* self, s32 time) {
    Vec4 way;
    Vec4 to = {-700.0f, 0.0f, 700.0f, 0.0f};
    MerylAct act;

    if (time == 0) {
        fn_7F07CF50(self, 0x1A, 4);
        fn_7F056E80(&self->mWay, &self->mControl.mMap, &to);
    }
    fn_7F056F80(&self->mWay, &self->mControl);
    VecSubtract(&gSnakePosition, &self->mControl.mPosition, &way);
    way.y = 0.0f;
    if (VecLength(&way) > 950.0f || time > 28) {
        switch (self->mMode) {
        case 4:
            act = fn_7F082690;
            break;
        case 6:
            act = fn_7F0829BC;
            break;
        case 5:
        default:
            act = fn_7F082350;
            break;
        }
        fn_7F07CF30(self, act);
    }
}

/* Snake takes her by the arms or legs, to drag her: */
void fn_7F081358(MerylAlly* self, s32 time) {
    Control* control = &self->mControl;

    fn_7F0B1F08(self->mTargets, 0x102);
    TargetClearFlagsCopy(self->mTargets, kTargetOff);
    if (time == 0) {
        s32 isTurned = 0;
        s32 motion;
        s32 yaw, turn;
        Vec4 way;

        PSVEC4Subtract(&self->mHolder->mControl->mPosition, &control->mPosition, &way);
        yaw = fn_7F174188(&way);
        switch (self->mFall) {
        case 1:
            if (self->mHeldFlags & kHeldFront) {
                motion = 0x32;
                isTurned = 1;
            } else {
                motion = 0x38;
            }
            break;
        case 2:
            if (self->mHeldFlags & kHeldFront) {
                motion = 0x34;
            } else {
                motion = 0x3A;
                isTurned = 1;
            }
            break;
        default:
            if (self->mHeldFlags & kHeldFront) {
                motion = 0x33;
            } else {
                motion = 0x39;
                isTurned = 1;
            }
            break;
        }
        if (isTurned) {
            turn = yaw + 0x800;
            control->mRotation.y += 0x800;
            control->mRotation.y &= 0xFFF;
        } else {
            turn = yaw;
        }
        fn_7F042C94(&self->mBody, 0, motion, 0, 0xFFFFFF, 0);
        control->mTurn.y = turn;
        control->mTurn.x = 0;
    }
    self->mShakeStrength = 1;
    if (time < 16) {
        if (AllyMoveToHands(self, 16 - time)) {
            return;
        }
    } else {
        s32 frames = fn_7F1738EC(self->mBody.mMotion->mLayers);

        if (AllyStayInHands(self, frames)) {
            return;
        }
    }
    if (fn_7F07D16C(self)) {
        fn_7F07CF30(self, AllyIsHeldUp);
    }
}

/* he holds her, */
static void AllyIsHeldUp(MerylAlly* self, s32 time) {
    s32 motion;

    fn_7F0B1F08(self->mTargets, 0x102);
    TargetClearFlagsCopy(self->mTargets, kTargetOff);
    if (time == 0) {
        motion = 0x37;
        if (self->mHeldFlags & kHeldFront) {
            motion = 0x31;
        }
        fn_7F07CFA4(self, 0, 4, 0);
        fn_7F07CF50(self, motion, 40);
    }
    self->mShakeStrength = 1;
    if (AllyStayInHands(self, 0)) {
        return;
    }
    if (self->mScene == 1 || self->mScene == kAllyScene4) {
        if (time > 300 || (self->mHeldFlags & kHeldPulled) || (self->mHeldFlags & kHeldEnds)) {
            self->mBody.mFlags &= ~1;
            fn_7F07CF30(self, AllyIsDropped);
        }
    } else {
        if (self->mHeldFlags & kHeldEnds) {
            self->mBody.mFlags &= ~1;
            fn_7F07CF30(self, AllyIsDropped);
        } else if (self->mHeldFlags & kHeldPulled) {
            fn_7F07CF30(self, AllyIsDragged);
        }
    }
}

/* walks backwards with her, */
static void AllyIsDragged(MerylAlly* self, s32 time) {
    s32 motion;

    fn_7F0B1F08(self->mTargets, 0x102);
    TargetClearFlagsCopy(self->mTargets, kTargetOff);
    if (time == 0) {
        motion = 0x3B;
        if (self->mHeldFlags & kHeldFront) {
            motion = 0x35;
        }
        fn_7F07CFA4(self, 0, 4, 0);
        fn_7F07CF50(self, motion, 40);
    }
    self->mShakeStrength = 1;
    if (AllyStayInHands(self, 0)) {
        return;
    }
    if (self->mScene != 1 && self->mScene != kAllyScene4) {
        if (self->mHeldFlags & kHeldEnds) {
            self->mBody.mFlags &= ~1;
            fn_7F07CF30(self, AllyIsDropped);
        } else if (!(self->mHeldFlags & kHeldPulled)) {
            fn_7F07CF30(self, AllyIsHeldUp);
        }
    }
}

/* and drops her. */
static void AllyIsDropped(MerylAlly* self, s32 time) {
    Control* control = &self->mControl;
    s32 motion;

    TargetClearFlagsCopy(self->mTargets, 0x102);
    SHAKE_NEAR_GROUND(control);
    if (time == 0) {
        if (self->mHolder != NULL) {
            self->mHolder->mFlags |= 1;
            self->mHolder->x8_ = NULL;
            self->mHolder = NULL;
        }
        self->mHeldFlags &= ~kHeldEnds;
        if (self->mHeldFlags & kHeldFront) {
            motion = 0x30;
        } else {
            motion = 0x36;
            self->mHurtKind = 4;
        }
        if (self->mScene == 1 || self->mScene == kAllyScene4) {
            if (self->mTag.mNumber >= 0 && self->mTag.mPocket.mCount == 0) {
                fn_7F14B02C(&self->mTag.mPocket, &self->mControl.mPosition, 0, self->mTag.mNumber, 1.0f);
                self->mTag.mIsShown = -1;
            }
        }
        fn_7F07CFF4(self, motion);
        self->x1224_ = 0;
    }
    if (control->mPosition.y - control->mGround < 500.0f) {
        ControlLieOnSlope(control);
        self->mShakeStrength = 1;
    }
    if (fn_7F07D16C(self)) {
        self->mHeldFlags &= ~(kHeldFront | 0x20);
        self->mMarksKind = 0x60000000;
        fn_7F22DA88(self->mMarks, self->mMarksKind);
        self->mFall = 2;
        if (self->mScene == 1 || self->mScene == kAllyScene4) {
            fn_7F07CF30(self, fn_7F07F98C);
        } else {
            self->mTargets[0].mDamage->x16_ = 0;
            fn_7F07CF30(self, fn_7F07F4F4);
        }
    }
}

/* She is moved to where the hands of the one who drags her are, in so many frames: when he takes her, */
static s32 AllyMoveToHands(MerylAlly* self, s32 frames) {
    Control* control = &self->mControl;
    Vec4 to;
    f32 x, z;

    self->mBody.mFlags |= 1;
    AllyTakenPlace(self, &to);
    if (frames >= 0) {
        switch (MOTION(self)) {
        case 0x37:
        case 0x38:
        case 0x39:
        case 0x3A:
            control->mTurn.y = self->mHolder->mControl->mRotation.y;
            break;
        case 0x31:
        case 0x32:
        case 0x33:
        case 0x34:
            control->mTurn.y = self->mHolder->mControl->mRotation.y;
            break;
        }
    }
    x = EaseFIn(control->mPosition.x, to.x, frames);
    z = EaseFIn(control->mPosition.z, to.z, frames);
    control->mStep.x += x - control->mPosition.x;
    control->mStep.z += z - control->mPosition.z;
    ControlLieOnSlope(control);
    return 0;
}

static Vec4 sTakenAt[2] = {{0.0f, -397.377f, 1005.781f, 0.0f}, {0.0f, -397.376f, 1007.687f, 0.0f}};

static void AllyTakenPlace(MerylAlly* self, Vec4* to) {
    Control* control = self->mHolder->mControl;
    Vec4 at = control->mPosition;
    Vec4* offset;

    TransformMake(&at, &control->mRotation);
    offset = sTakenAt;
    if (self->mHeldFlags & kHeldFront) {
        offset++;
    }
    TransformPoints(offset, to, 1);
}

/* and later. */
static s32 AllyStayInHands(MerylAlly* self, s32 frames) {
    Vec4 to;
    f32 x, z;

    self->mBody.mFlags |= 1;
    AllyDraggedPlace(self, &to);
    if (frames >= 0) {
        switch (MOTION(self)) {
        case 0x37:
        case 0x38:
        case 0x39:
        case 0x3A:
        case 0x3B:
            self->mControl.mTurn.y = self->mControl.mRotation.y = self->mHolder->mControl->mRotation.y;
            break;
        case 0x31:
        case 0x32:
        case 0x33:
        case 0x34:
        case 0x35:
            self->mControl.mTurn.y = self->mControl.mRotation.y = self->mHolder->mControl->mRotation.y;
            break;
        }
    }
    if (frames < 0) {
        frames = 0;
    }
    x = EaseFIn(self->mControl.mPosition.x, to.x, frames);
    z = EaseFIn(self->mControl.mPosition.z, to.z, frames);
    self->mControl.mStep.x += x - self->mControl.mPosition.x;
    self->mControl.mStep.z += z - self->mControl.mPosition.z;
    return 0;
}

static Vec4 sDraggedAt[2] = {{0.0f, -496.919f, 422.438f, 0.0f}, {0.0f, -97.929f, 291.057f, 0.0f}};

static void AllyDraggedPlace(MerylAlly* self, Vec4* to) {
    Control* control = self->mHolder->mControl;
    Vec4 at = control->mPosition;
    Vec4* offset;

    TransformMake(&at, &control->mRotation);
    offset = sDraggedAt;
    if (self->mHeldFlags & kHeldFront) {
        offset++;
    }
    TransformPoints(offset, to, 1);
}

/* Snake can take hold of her when he is near and sees her. */
void fn_7F081C4C(Vec4* at) {
    f32 away;

    away = at->x - gSnakePosition.x;
    if (away > 750.0f || away < -750.0f) {
        return;
    }
    away = at->z - gSnakePosition.z;
    if (away > 750.0f || away < -750.0f) {
        return;
    }
    away = at->y - gSnakePosition.y;
    if (away < -1250.0f || away > 0.0f) {
        return;
    }
    if (!fn_7F10B744(gSnakeControl->mMap, at, &gSnakePosition, 0xF, 0x10, 0x10)) {
        gSnakeStatus |= 0x400000000000LL;
    }
}

/* She tells Snake that he shouldn't stare. */
void fn_7F081D54(MerylAlly* self, s32 time) {
    s32 i;

    if (time == 0) {
        s32 which = RandomUnsigned(16) % 3;

        fn_7F07CF50(self, 0x1B, 4);
        self->mVoice = self->mVoices[which];
        SpeechClear();
        if (gState->mLife) {
            SpeechAddLater(self->mVoices[which], 8);
            SpeechSetLaterText(self->mTexts[which]);
        }
        fn_7F07D154(self);
    }
    if (SpeechWasSaid(self->mVoice)) {
        switch (self->mMode) {
        case 0:
        case 2:
            fn_7F07CF30(self, fn_7F082350);
            break;
        case 1:
        default:
            fn_7F07CF30(self, AllyGoToPost);
            break;
        }
        fn_7F07D130(self, 0x20000);
        fn_7F07E308(self);
        PADS_ON();
        fn_7F07D0BC(self);
    }
    fn_7F07D2CC(self);
    fn_7F07DC24(self);
}

void fn_7F081EA8(MerylAlly* self, s32 time) {
    s32 i;

    if (time == 0) {
        RandomUnsigned(16);
        fn_7F07CF50(self, 0x1B, 4);
        self->mVoice = self->mVoices[18];
        SpeechClear();
        if (gState->mLife) {
            SpeechAddLater(self->mVoices[18], 8);
            SpeechSetLaterText(self->mTexts[18]);
        }
        fn_7F07D154(self);
    }
    if (SpeechWasSaid(self->mVoice)) {
        fn_7F07CF30(self, fn_7F082350);
        fn_7F07E308(self);
        PADS_ON();
        fn_7F07D0BC(self);
    }
    fn_7F07D2CC(self);
    fn_7F07DC24(self);
}

/* She goes to her post. */
static void AllyGoToPost(MerylAlly* self, s32 time) {
    s32 i;

    if (time == 0) {
        fn_7F07CF50(self, 0x1A, 4);
        fn_7F056E80(&self->mWay, &self->mControl.mMap, &self->mPost);
        if (self->x10be_ == 0) {
            ScriptCall(self->mScripts[1], NULL);
        }
    }
    fn_7F07D2CC(self);
    switch (self->mStep) {
    case 0:
        if (!(gSnakeStatus & 0x400) && self->x10be_ == 0 && gSnakePosition.z > self->mControl.mPosition.z) {
            Vec4 way = self->mToSnake;

            way.x *= -1.0f;
            way.z *= -1.0f;
            gSnakeControl->mTurn.y = VecYaw(&way);
        }
        fn_7F056F80(&self->mWay, &self->mControl);
        if (fn_7F056F20(&self->mWay, &self->mControl.mPosition) < 500.0f) {
            self->mStep = 1;
            PADS_ON();
            gGameStatus &= ~0x40000000;
            fn_7F07E308(self);
            fn_7F07CF50(self, 0x19, 4);
            self->x10be_ = 1;
        }
        break;
    case 1:
        fn_7F07DC24(self);
        break;
    }
}

/* She says what x10ac_ tells. */
void fn_7F082170(MerylAlly* self, s32 time) {
    if (time == 0) {
        s32 which = self->x10ac_;

        fn_7F07CF50(self, 0x19, 4);
        fn_7F07D154(self);
        SpeechClear();
        if (gState->mLife) {
            SpeechAddLater(self->mVoices[which + 14], 8);
            SpeechSetLaterText(self->mTexts[which + 14]);
        }
    }
    fn_7F07D2CC(self);
    fn_7F07DC24(self);
    if (self->mStep == 0 && time > 8 && SpeechIsOn()) {
        self->mStep = 1;
    }
    if (self->mStep != 0 && !SpeechPlays()) {
        fn_7F07CF30(self, fn_7F082350);
    }
}

/* She complains. */
void fn_7F082254(MerylAlly* self, s32 time) {
    if (time == 0) {
        fn_7F07CF50(self, 0x19, 4);
        fn_7F07D154(self);
        SpeechClear();
        if (gState->mLife) {
            s32 which = RandomUnsigned(8) % 2 + 9;

            SpeechAddLater(self->mVoices[which], 8);
            SpeechSetLaterText(self->mTexts[which]);
        }
    }
    fn_7F07D2CC(self);
    fn_7F07DC24(self);
    if (self->mStep == 0 && time > 8 && SpeechIsOn()) {
        self->mStep = 1;
    }
    if (self->mStep != 0 && !SpeechPlays()) {
        fn_7F07CF30(self, fn_7F082350);
    }
}

/* She stands and looks at Snake. */
void fn_7F082350(MerylAlly* self, s32 time) {
    fn_7F0B1F08(self->mTargets, 0x13);
    TargetClearFlagsCopy(self->mTargets, kTargetOff);
    fn_7F0B1F08(&self->mTouch, 0x2000080);
    TargetClearFlagsCopy(&self->mTouch, kTargetOff);
    if (time == 0) {
        fn_7F07CF50(self, 0x19, 4);
        fn_7F07D154(self);
        self->x1224_ = 0;
    }
    fn_7F07D130(self, 4);
    if (self->mMode == kAllyIsWatched) {
        if (fn_7F056F20(&self->mWay, &self->mControl.mPosition) >= 500.0f) {
            self->x1220_ = 0;
        }
        if (self->x1220_ != 1) {
            Vec4 way;
            f32 distance;

            VecSubtract(&gSnakePosition, &self->mControl.mPosition, &way);
            way.y = 0.0f;
            distance = VecLength(&way);
            if (fn_7F07D180(gSnakeControl, self->mAreas[0], 1) && distance > 1500.0f) {
                fn_7F07CF30(self, AllyGoesAhead);
                return;
            }
        }
    }
    fn_7F07D2CC(self);
    if (self->mSnakeDistance > 3000 && self->x1220_ != 1) {
        if (++self->mStep > 4) {
            fn_7F07D0BC(self);
            fn_7F07CF30(self, AllyGoesAfter);
            return;
        }
    } else {
        self->mStep = 0;
    }
    fn_7F07DC24(self);
    fn_7F07DEA4(self);
    fn_7F07DFA8(self);
}

/* She goes after him. */
static void AllyGoesAfter(MerylAlly* self, s32 time) {
    if (time == 0) {
        fn_7F07CF50(self, 0x1A, 4);
        self->mWay.mGoalBefore = -1;
    }
    if (self->mMode == kAllyIsWatched && self->x1220_ != 1) {
        if (self->x1220_ != 1 && fn_7F07D180(gSnakeControl, self->mAreas[0], 1)) {
            fn_7F07CF30(self, AllyGoesAhead);
            return;
        }
    }
    if (self->mSnakeDistance <= 2000 || self->x1220_ == 1) {
        fn_7F07CF30(self, fn_7F082350);
    } else {
        fn_7F07D2CC(self);
        fn_7F056EE8(&self->mWay);
        fn_7F056F80(&self->mWay, &self->mControl);
        fn_7F07D4AC(self);
    }
}

/* She goes to her post while he is in the first area. */
static void AllyGoesAhead(MerylAlly* self, s32 time) {
    if (time == 0) {
        fn_7F07CF50(self, 0x1A, 4);
        fn_7F056E80(&self->mWay, &self->mControl.mMap, &self->mPost);
    }
    fn_7F07D2CC(self);
    fn_7F056F80(&self->mWay, &self->mControl);
    if (fn_7F056F20(&self->mWay, &self->mControl.mPosition) < 500.0f) {
        fn_7F07CF30(self, fn_7F082350);
        self->x1220_ = 1;
    }
}

/* Possessed: she comes nearer to shoot. */
void fn_7F082690(MerylAlly* self, s32 time) {
    fn_7F0B1F08(self->mTargets, 0x13);
    TargetClearFlagsCopy(self->mTargets, kTargetOff);
    fn_7F0B1F08(&self->mTouch, 0x2000080);
    TargetClearFlagsCopy(&self->mTouch, kTargetOff);
    if (time == 0) {
        fn_7F07CF50(self, 1, 4);
        self->mWay.mGoalBefore = -1;
        self->x1224_ = 0;
    }
    fn_7F07D130(self, 4);
    fn_7F07D2CC(self);
    if (self->mSnakeDistance <= 2000) {
        fn_7F07CF50(self, 0, 4);
        fn_7F07CF30(self, fn_7F07E960);
    } else {
        fn_7F056EE8(&self->mWay);
        fn_7F056F80(&self->mWay, &self->mControl);
    }
}

/* She lies wounded. */
static void AllyLiesWounded(MerylAlly* self, s32 time) {
    s32 i;

    for (i = kFigureTargets - 1; i >= 0; i--) {
        if (self->mTargets[i].mDamage->mLife <= 0) {
            fn_7F07CF30(self, fn_7F080954);
            return;
        }
    }
    if (time == 0) {
        s32 motion = MOTION(self);

        if (motion != 10 && motion != 14 && motion != 8) {
            fn_7F07CF50(self, 7, 4);
            self->mFall = 3;
        } else {
            self->mLies = 1;
            if (motion == 10) {
                self->mFall = 1;
            } else if (motion == 14) {
                self->mFall = 2;
            } else {
                self->mFall = 3;
            }
            fn_7F07D120(self, 4);
        }
        fn_7F07E2A8(self, 0);
        for (i = kFigureTargets - 1; i >= 0; i--) {
            self->mTargets[i].mFlags |= 0x100;
        }
        if (self->mMarks != NULL) {
            if (lbl_80558F10 && !lbl_805577BC) {
                if (self->mMarksKind != 0x20000006) {
                    self->mMarksKind = 0x20000006;
                    fn_7F22DA88(self->mMarks, self->mMarksKind);
                }
            } else {
                self->mMarksKind = 0x20000005;
                fn_7F22DA88(self->mMarks, self->mMarksKind);
            }
        }
    }
    SHAKE_NEAR_GROUND(&self->mControl);
    if (MOTION(self) == 7 && time == 88) {
        SoundPlayAt(0x33, &self->mControl.mPosition, 1);
    }
    if (MOTION(self) == 7 && fn_7F07D16C(self)) {
        self->mLies = 1;
        self->mFall = 3;
        fn_7F07D120(self, 4);
        fn_7F07CF50(self, 8, 4);
    }
    fn_7F07E308(self);
    fn_7F07D130(self, 1);
    fn_7F081C4C(&self->mControl.mPosition);
}

/* Mantis lets her shoot herself. mStep: she holds the gun to her head, 1: was shot, 2: falls, 3: lies, 4: gets up */
void fn_7F0829BC(MerylAlly* self, s32 time) {
    s32 i;
    Vec4 at = {-50.0f, 50.0f, 20.0f, 0.0f};

    fn_7F0B1F08(self->mTargets, 0x13);
    TargetClearFlagsCopy(self->mTargets, kTargetOff);
    fn_7F0B1F08(&self->mTouch, 0x2000080);
    TargetClearFlagsCopy(&self->mTouch, kTargetOff);
    if (time == 0) {
        fn_7F07D130(self, 4);
        fn_7F07D130(self, 1);
        fn_7F07CFA4(self, 0, 4, 0);
        fn_7F07CF50(self, 0x16, 4);
        self->mFall = 0;
        self->mShakeStrength = 0;
        fn_7F07DC24(self);
        self->x1224_ = 0;
    }
    switch (self->mStep) {
    case 0:
        if (self->mStepTime == 180 && ++self->mFall == 2) {
            Matrix before;

            SoundPlayFull(&self->mControl.mPosition, 0x83F);
            fn_7F07DC6C(self);
            TransformGet(&before);
            TransformMake(&self->mPost, &self->mControl.mRotation);
            TransformDirections(&at, &at, 1);
            PSVEC4Add(&self->mBody.mObject->mParts[12].mMatrix.mRow[3], &at, &at);
            TransformSet(&before);
            fn_7F2D8350(self->x1f8_, 12, &at, 90.0f);
            switch (gState->mDifficulty) {
            case 10:
                self->mTargets[2].mDamage->mLife -= 34;
                break;
            case 20:
                self->mTargets[2].mDamage->mLife -= 50;
                break;
            default:
                self->mTargets[2].mDamage->mLife -= gState->mMaxLife;
                break;
            }
            if (self->mTargets[2].mDamage->mLife <= 0) {
                Vec4 way;

                VecSubtract(&self->mBody.mObject->mParts[6].mMatrix.mRow[3], &at, &way);
                fn_7F20AD2C(&self->mBody.mObject->mParts[12].mMatrix, &at, &way, 0);
                fn_7F07E2A8(self, 0);
                SpeechClear();
            } else {
                SoundPlayAt(0x6BE, &self->mControl.mPosition, 1);
            }
            self->mStep = 1;
            self->mFall = 0;
            fn_7F07CF50(self, 0x17, 4);
        }
        if (fn_7F07D16C(self)) {
            self->mStepTime = -1;
        }
        break;
    case 1:
        for (i = kFigureTargets - 1; i >= 0; i--) {
            self->mTargets[i].mFlags |= 0x20;
        }
        fn_7F07E2A8(self, 0);
        self->mStep = 2;
        break;
    case 2:
        if (self->mTargets[2].mDamage->mLife <= 0 && self->mStepTime == 250 && gState->mLife) {
            PADS_OFF();
        }
        if (self->mStepTime == 280) {
            SoundPlayAt(0x51, &self->mControl.mPosition, 1);
        }
        if (self->mStepTime == 365) {
            SoundPlayAt(0x33, &self->mControl.mPosition, 1);
        }
        if (fn_7F07D16C(self)) {
            fn_7F07CF50(self, 10, 4);
            if (self->mTargets[2].mDamage->mLife <= 0) {
                if (gState->mLife) {
                    SpeechAddLater(self->mVoices[3], 0);
                    SpeechSetLaterText(self->mTexts[3]);
                    gState->x15dc_ = 5;
                    PlayEnd(self);
                }
                return;
            }
            fn_7F07D120(self, 4);
            self->mStepTime = -1;
            self->mStep = 3;
        }
        break;
    case 3:
        if (self->mStepTime > 128) {
            fn_7F07CF50(self, 0x15, 4);
            self->mStep = 4;
        }
        break;
    case 4:
        if (fn_7F07D16C(self)) {
            fn_7F07DC24(self);
            fn_7F07E308(self);
            fn_7F07D108(self, 4);
            for (i = kFigureTargets - 1; i >= 0; i--) {
                self->mTargets[i].mFlags &= ~0x20;
            }
            fn_7F07D130(self, 4);
            self->mStepTime = -1;
            fn_7F07CF50(self, 0x16, 4);
            self->mStep = 0;
        }
        break;
    }
    self->mStepTime++;
}

static s32 sBlowAt;                 /* the frame of her motion in which she hits */
static s32 sOwnStamina, sOwnLife;
static Vec4 sBlowOffset;

/* Snake went too far: she comes up to him and hits him. mStep: comes, 1: is there, 2: strikes, 3: tells him what she thinks */
void fn_7F082E80(MerylAlly* self, s32 time) {
    s32 i;
    Vec4 way;

    if (time == 0) {
        if (self->x10ac_ >= 2) {
            self->x10ac_ -= 2;
        } else if (self->x10ac_ == 1) {
            self->x10ac_ = 0;
        }
        self->x10ae_ = 0;
        self->x10b0_ = 0;
        self->x10b2_ = 0;
        fn_7F07CF50(self, 0x1A, 4);
        if (gPlayStopWait || !gState->mLife) {
            fn_7F07CF30(self, fn_7F082350);
            return;
        }
        fn_7F07D120(self, 0x10);
        fn_7F07DDBC(0, 2);
        fn_7F07D154(self);
        self->mWay.mGoalBefore = -1;
    }
    fn_7F07D2CC(self);
    PADS_OFF();
    switch (self->mStep) {
    case 0:
        fn_7F056EE8(&self->mWay);
        fn_7F056F80(&self->mWay, &self->mControl);
        if (self->mSnakeDistance < 1100) {
            self->mStep++;
        }
        break;
    case 1:
        fn_7F07DC24(self);
        self->mStep++;
        break;
    case 2:
        fn_7F07DC24(self);
        if (((gSnakeStatus & 0x20) || (gSnakeStatus & 0x10) || (gSnakeStatus & 0x4000)) && self->mBlowKind != 2) {
            self->mBlowKind = 1;
            fn_7F07CF50(self, 0x2D, 40);
            sBlowAt = 40;
        } else if (sBlowAt != 50 && self->mBlowKind != 1) {
            self->mBlowKind = 2;
            fn_7F07CF50(self, 0x1D, 40);
            sBlowAt = 167;
        }
        if (self->mStepTime < sBlowAt) {
            way = self->mToSnake;
            way.x *= -1.0f;
            way.y *= -1.0f;
            way.z *= -1.0f;
            gSnakeControl->mTurn.y = VecYaw(&way);
        }
        self->mStepTime++;
        if (!(gSnakeStatus & 0x10000000600LL) && gState->mLife > 0) {
            if (self->mStepTime == sBlowAt - 10) {
                SoundPlayAt(0x6CC, &self->mControl.mPosition, 1);
            }
            if (self->mStepTime == sBlowAt) {
                sOwnLife = self->mTargets[0].mDamage->mLife;
                sOwnStamina = self->mTargets[0].mDamage->x16_;
                way.x = 2000.0f;
                way.y = 3000.0f;
                way.z = 2000.0f;
                TargetInit(&self->mBlow, kTargetAttacks | 1, self->mControl.mMap, 1, &way, &sBlowOffset);
                TargetSetDamage(&self->mBlow, &self->mBlowDamage, 3, 0, 0, 8, &lbl_7F493220);
                TargetSetKind(&self->mBlow, 0x200000000LL);
                SoundPlayAt(0x6C2, &self->mControl.mPosition, 1);
            }
            if (self->mStepTime >= sBlowAt) {
                TargetSetPlace(&self->mBlow, &self->mControl.mPosition, gCurrentMap);
                TargetAdd(&self->mBlow);
                self->mTargets[0].mDamage->mLife = sOwnLife;
                self->mTargets[0].mDamage->x16_ = sOwnStamina;
                if (gState->mLife <= 8) {
                    gState->x15dc_ = 3;
                    ScriptCall(self->mScripts[9], NULL);
                }
            }
        }
        if (fn_7F07D16C(self)) {
            s32 which = RandomUnsigned(8) % 2 + 9;

            fn_7F07D108(self, 0x10);
            SpeechClear();
            SpeechAddLater(self->mVoices[which], 8);
            SpeechSetLaterText(self->mTexts[which]);
            fn_7F07CF50(self, 0x19, 4);
            self->mStep++;
        }
        break;
    case 3:
        if (SpeechHasEnded()) {
            self->mBlowKind = 0;
            self->mStrikesBack = 0;
            switch (self->mMode) {
            case 0:
            case 2:
                fn_7F07CF30(self, fn_7F082350);
                break;
            case 1:
            default:
                fn_7F07CF30(self, AllyGoToPost);
                break;
            }
            fn_7F07D130(self, 0x20000);
            fn_7F07D0BC(self);
            PADS_ON();
        }
        break;
    }
}

static void AllyWatchBegins(MerylAlly* self, s32 time) {
    fn_7F07CF30(self, fn_7F082350);
    fn_7F07E308(self);
    gGameStatus &= ~0x20000000;
    fn_7F07D0AC(self, 0x400);
}

/* Snake stood near her long enough: she turns away from him and the scene goes on. */
static void AllySceneBegins(MerylAlly* self, s32 time) {
    if (time == 0) {
        fn_7F07CF50(self, 0x1A, 4);
        fn_7F056E80(&self->mWay, &self->mControl.mMap, &self->mPost);
        gGameStatus |= 0x20000000;
    }
    switch (self->mStep) {
    case 0:
        fn_7F07D2CC(self);
        fn_7F056F80(&self->mWay, &self->mControl);
        gSnakeControl->mTurn.y = ((s16)VecYaw(&self->mToSnake) + 0x800) & 0xFFF;
        if (fn_7F056F20(&self->mWay, &self->mControl.mPosition) < 500.0f) {
            fn_7F07CF50(self, 0x19, 4);
            self->mControl.mTurn.y = 0x800;
            FirstPersonFlag[0] = 0;
            self->mStep++;
        }
        break;
    case 1:
        fn_7F07DC24(self);
        if (++self->mStepTime >= 24) {
            if (SnakeItemInUse() == 14 || SnakeItemInUse() == 15 || SnakeItemInUse() == 12 || SnakeItemInUse() == 13 || SnakeItemInUse() == 21) {
                gState->mItem = 0;
            }
            if (gWeaponFlags[gState->mWeapon + 1] & 0x40) {
                gState->mWeapon = 0;
            }
            if (gState->mItem == 13 || gState->mItem == 12) {
                gState->mItem = 0;
            }
            fn_7F07D130(self, 0x400);
            ScriptCall(self->mScripts[3], NULL);
            self->mControl.mTurn.y = 0x800;
            fn_7F07CF50(self, 0x20, 4);
            self->mStep++;
            self->mStepTime = 0;
        }
        break;
    case 2:
        self->mStepTime++;
        if (fn_7F07D16C(self)) {
            if (self->mStealth != NULL) {
                ActorEndIfAlive(self->mStealth);
            }
            self->mStealth = NULL;
            fn_7F07D2CC(self);
            self->mStep++;
            self->mStepTime = 0;
        }
        break;
    case 3:
        if (++self->mStepTime == 1) {
            fn_7F07D074(self, -1);
        }
        break;
    }
}

/* She gets up again, with all her life. */
static void AllyStandsUp(MerylAlly* self, s32 time) {
    s32 motion;
    s32 i;

    if (time == 0) {
        fn_7F2F6FA4(4, &self->mBody, 0, 180, 16);
        self->mTargets[0].mDamage->mLife = gState->mMaxLife;
        self->mTargets[0].mDamage->x16_ = gState->mMaxLife;
        fn_7F07D108(self, 0x1000);
        fn_7F07D108(self, 0x8000);
        self->mMarksKind = 0x60000000;
        fn_7F22DA88(self->mMarks, self->mMarksKind);
        switch (self->mFall) {
        case 1:
            motion = 0x15;
            break;
        case 2:
            motion = 0x22;
            break;
        case 3:
            motion = 0x14;
            break;
        }
        fn_7F07CF50(self, motion, 4);
        for (i = kFigureTargets - 1; i >= 0; i--) {
            self->mTargets[i].mFlags &= ~0x100;
        }
    }
    if (self->mControl.mHeight > 500.0f) {
        self->mShakeStrength = 0;
    } else {
        self->mShakeStrength = 1;
    }
    switch (self->mStep) {
    case 0:
        if (fn_7F07D16C(self)) {
            fn_7F07D108(self, 4);
            fn_7F07D108(self, 0x4000);
            fn_7F07CF50(self, 0, 4);
            self->mStep++;
        }
        break;
    default:
        fn_7F07DC24(self);
        break;
    }
}

/* She lies until Mantis needs her again. */
static void AllyWakesUp(MerylAlly* self, s32 time) {
    s32 motion;
    s32 frames;
    s32 i;

    if (time == 0) {
        fn_7F07E308(self);
        fn_7F07D130(self, 0x405);
        motion = MOTION(self);
        if (motion != 10 && motion != 14) {
            fn_7F07CF50(self, 10, 4);
            self->mFall = 1;
        }
        self->mControl.mStep = lbl_7F493220;
        fn_7F2F6FA4(4, &self->mBody, 0, 180, 16);
    }
    switch (self->mStep) {
    case 0:
        fn_7F07D2CC(self);
        fn_7F07DC24(self);
        self->mControl.mRotation.y = self->mControl.mTurn.y;
        if (fn_7F07D0F4(self, 0x200)) {
            Vec4 way = self->mToSnake;

            way.x *= -1.0f;
            way.y *= -1.0f;
            way.z *= -1.0f;
            gSnakeControl->mTurn.y = VecYaw(&way);
            switch (self->mFall) {
            case 1:
                motion = 0x15;
                break;
            case 2:
                motion = 0x22;
                break;
            case 3:
                motion = 0x14;
                break;
            }
            self->mMarksKind = 0x60000000;
            fn_7F22DA88(self->mMarks, self->mMarksKind);
            fn_7F07CF50(self, motion, 4);
            self->mStep = 1;
            self->mTargets[0].mDamage->mLife = gState->mMaxLife;
            self->mTargets[0].mDamage->x16_ = gState->mMaxLife;
            for (i = kFigureTargets - 1; i >= 0; i--) {
                self->mTargets[i].mFlags &= ~0x100;
            }
        }
        break;
    case 1:
        if (fn_7F07D16C(self)) {
            fn_7F07D2CC(self);
            fn_7F07DC24(self);
            fn_7F07CF50(self, 0x16, 4);
            fn_7F07D120(self, 0x20);
            self->mStep = 2;
            self->mStepTime = 0;
        }
        break;
    case 2:
        switch (self->mFall) {
        case 1:
            frames = 64;
            break;
        case 2:
            frames = 50;
            break;
        case 3:
            frames = 64;
            break;
        }
        if (++self->mStepTime == frames) {
            fn_7F07D108(self, 0x200);
        }
        if (fn_7F07D0F4(self, 0x2000)) {
            self->mBody.mObject->mFlags |= 0x3000;
        }
        if (self->mControl.mHeight > 500.0f) {
            self->mShakeStrength = 0;
        } else {
            self->mShakeStrength = 1;
        }
        if (fn_7F07D0F4(self, 0x400)) {
            self->mBody.mObject->mFlags &= ~0x3000;
            fn_7F07D0AC(self, 0x400);
            fn_7F07D074(self, kAllyShootsHerself);
            fn_7F07D108(self, 0x7424);
            fn_7F07E3A0(self->mTargets);
            for (i = kFigureTargets - 1; i >= 0; i--) {
                Target* target = &self->mTargets[i];

                target->mFlags &= ~0x20;
                target->mFlags |= 2;
            }
            lbl_80558EE8 = 0;
        }
        break;
    }
}

/* What the script tells her. */
static void AllyMessages(MerylAlly* self) {
    Message* message;
    s32 i;
    s32 count = self->mControl.mMessageCount;

    if (count == 0) {
        return;
    }
    message = &self->mControl.mMessages[count] - 1;
    for (i = count; i > 0; i--, message--) {
        switch (message->mWords[0]) {
        case 0x491D: {
            s16 mode = message->mWords[1];

            if (mode >= -1 && mode < 9) {
                fn_7F07D074(self, mode);
            }
            break;
        }
        case 0xA7DE:
            fn_7F07D074(self, -1);
            break;
        case 0x5E8B:
            fn_7F07D0AC(self, 0x10000);
            fn_7F07CF50(self, 0x19, 4);
            break;
        case 0x9A1F:
            fn_7F07D130(self, 0x10000);
            break;
        }
    }
}

/* The modes, from here on. */

static void AllyModeFollows(MerylAlly* self, s32 time) {
    s32 i;

    if (time == 0) {
        fn_7F07D154(self);
        fn_7F07CF30(self, fn_7F082350);
    }
    switch (self->mScene) {
    case 0:
        if (fn_7F07D180(gSnakeControl, self->mAreas[2], self->mAct != fn_7F082170 && self->mAct != fn_7F082254)) {
            PADS_OFF();
            if (self->mAct == fn_7F082350 || self->mAct == AllyGoesAfter) {
                fn_7F07E2A8(self, 0);
                fn_7F07E3A0(self->mTargets);
                fn_7F07D0BC(self);
                fn_7F07CF30(self, AllyGoToPost);
                fn_7F07D074(self, kAllyWarns);
                break;
            }
        }
        if (fn_7F07D1D0(self) && self->mAct != fn_7F082170 && self->mAct != fn_7F082254) {
            PADS_OFF();
            if (self->mAct == fn_7F082350 || self->mAct == AllyGoesAfter) {
                fn_7F07E2A8(self, 0);
                fn_7F07E3A0(self->mTargets);
                fn_7F07CF30(self, fn_7F081D54);
            }
        }
        break;
    case 4:
        if (fn_7F07D268(self) && self->mAct != fn_7F082170 && self->mAct != fn_7F082254 &&
            (self->mAct == fn_7F082350 || self->mAct == AllyGoesAfter)) {
            fn_7F07E2A8(self, 0);
            fn_7F07E3A0(self->mTargets);
            fn_7F07CF30(self, fn_7F081EA8);
        }
        break;
    }
}

static void AllyModeWarns(MerylAlly* self, s32 time) {
    s32 i;

    if (fn_7F07D1D0(self)) {
        PADS_OFF();
        if (MOTION(self) == 0x19) {
            fn_7F07E2A8(self, 0);
            fn_7F07E3A0(self->mTargets);
            fn_7F07CF30(self, fn_7F081D54);
        }
    }
}

static void AllyModeWatched(MerylAlly* self, s32 time) {
    s32 i;

    if (time == 0) {
        fn_7F07D154(self);
        fn_7F07CF30(self, AllyWatchBegins);
        lbl_805577E8 = 1;
    }
    if (fn_7F07D180(gSnakeControl, self->mAreas[0], 1) && fn_7F07D180(&self->mControl, self->mAreas[0], 1)) {
        if (self->mWatchedTime < 10000) {
            self->mWatchedTime++;
        }
        if (self->mWatchedTime >= 300 &&
            (self->mAct == fn_7F082350 || self->mAct == AllyGoesAfter || self->mAct == AllyGoesAhead) && !FirstPersonFlag[0] &&
            !(gSnakeStatus & 0x600) && !lbl_80558EC0 && fn_7F07D180(gSnakeControl, self->mAreas[3], 1) && !gPlayStopWait &&
            gState->mLife) {
            self->mWatchedTime = 0;
            fn_7F07D074(self, kAllyHidden);
            fn_7F07E2A8(self, 0);
            fn_7F07E3A0(self->mTargets);
            PADS_OFF();
            fn_7F07D0BC(self);
            fn_7F07CF30(self, AllySceneBegins);
        }
    }
    fn_7F07D638(self);
}

static void AllyModeHidden(MerylAlly* self, s32 time) {
    if (!gState->mLife || gPlayStopWait) {
        return;
    }
    if (self->mAct != AllySceneBegins) {
        fn_7F07CF30(self, AllySceneBegins);
    }
    fn_7F07D638(self);
}

static void AllyModePossessed(MerylAlly* self, s32 time) {
    if (time == 0) {
        lbl_805577E8 = 0;
        fn_7F07D0BC(self);
        fn_7F07D0AC(self, 0x400);
        fn_7F07CFA4(self, 0, 4, 0);
        fn_7F07CF30(self, fn_7F07E680);
        fn_7F07E308(self);
    }
    if (self->mShotWait > 1) {
        self->mShotWait--;
    }
    if ((gSnakeStatus & 1) && (self->x123c_ & 2)) {
        self->mShotWait = 1;
    }
    if (self->mShotWait == 1 && (self->x123c_ & 2)) {
        fn_7F07A678(self);
    }
}

static void AllyModeDown(MerylAlly* self, s32 time) {
    if (time == 0) {
        fn_7F07D0BC(self);
        fn_7F07CFA4(self, 0, 4, 0);
        fn_7F07CF30(self, AllyLiesWounded);
        fn_7F07E2A8(self, 0);
    }
}

static void AllyModeLies(MerylAlly* self, s32 time) {
    if (!gState->mLife || gPlayStopWait) {
        return;
    }
    if (time == 0) {
        fn_7F07E2A8(self, 0);
        fn_7F07CF30(self, AllyStandsUp);
    }
}

static void AllyModeGetsUp(MerylAlly* self, s32 time) {
    if (!gState->mLife || gPlayStopWait) {
        return;
    }
    if (time == 0) {
        lbl_80558EE8 = 1;
        fn_7F07D0BC(self);
        fn_7F07D108(self, 4);
        fn_7F07CFA4(self, 0, 4, 0);
        fn_7F07CF30(self, AllyWakesUp);
    }
}

static void AllyModeShoots(MerylAlly* self, s32 time) {
    if (time == 0) {
        fn_7F07D0BC(self);
        fn_7F07D108(self, 4);
        fn_7F07CFA4(self, 0, 4, 0);
        fn_7F07CF30(self, fn_7F0829BC);
        fn_7F07E308(self);
        gAllyFalls = 0;
    }
}

void fn_7F08459C(MerylAlly* self) {
    s32 time;

    AllyMessages(self);
    if (fn_7F07D140(self, 0x10000)) {
        return;
    }
    fn_7F07DCA8(self);
    SpeechUpdate();
    time = self->mModeTime;
    if (time < 16000) {
        self->mModeTime = time + 1;
    }
    switch (self->mMode) {
    case kAllyFollows:
        AllyModeFollows(self, time);
        break;
    case kAllyWarns:
        AllyModeWarns(self, time);
        break;
    case kAllyIsWatched:
        AllyModeWatched(self, time);
        break;
    case kAllyHidden:
        AllyModeHidden(self, time);
        break;
    case kAllyPossessed:
        AllyModePossessed(self, time);
        break;
    case kAllyGetsUp:
        AllyModeGetsUp(self, time);
        break;
    case kAllyShootsHerself:
        AllyModeShoots(self, time);
        break;
    case kAllyLies:
        AllyModeLies(self, time);
        break;
    case kAllyDown:
        AllyModeDown(self, time);
        break;
    }
    {
        MerylAct act = self->mAct;

        time = self->mActTime;
        if (time < 16000) {
            self->mActTime = time + 1;
        }
        act(self, time);
    }
    self->mControl.mStep.y = self->xfa8_;
    fn_7F07E1D4(self);
    fn_7F07E10C(self);
}
