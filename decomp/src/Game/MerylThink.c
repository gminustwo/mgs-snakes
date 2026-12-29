#include "Engine/GameState.h"
#include "Engine/Pad.h"
#include "Engine/Script.h"
#include "Engine/System.h"
#include "Engine/Vector.h"
#include "Game/GameTask.h"
#include "Game/Ground.h"
#include "Game/HudFlags.h"
#include "Game/Meryl.h"
#include "Game/Status.h"
#include "Game/StreamPlayer.h"
#include "Game/TankCamera.h"
#include "Sound/Voice.h"

/* What Meryl does next. There are two scenes with a set of phases each; a phase has modes, a mode has steps. A step's function looks at
 * what goes on, says or commands something for this frame (mCommand, mWantedYaw) and chooses the next step. The names of phases and
 * modes are guesses. */

enum { kGuard, kAway, kBack };                              /* mPhase of the later scene */
enum { kBegin, kEarly, kLate, kLast };                      /* and of the first one */
enum { kModeStart = 0, kModeFollow = 1, kModeWait = 2, kModeStrike = 3 };

enum {                                                      /* mStep */
    kStepBegin = 0,
    kStepPatrol = 1,
    kStepWalk = 2,                  /* along the way to mTarget */
    kStepReach = 3,                 /* the rest of it, straight on */
    kStepStand = 4,
    kStepStared = 5,                /* tells Snake off for looking at her */
    kStepStaredOther = 6,
    kLaterRecover = 6, kLaterStrike = 7, kLaterHold = 8,    /* in the later scene's kModeStrike */
    kFirstRecover = 7, kFirstStrike = 8,                    /* in the first one's */
    kStepAngry = 9
};

/* gSnakeStatus: bits by which her blow is chosen (the names are guesses) */
enum { kSnakeLow = 0x30, kSnakeDown = 0x4000 };

#define SPEAK(n) (StreamPlayVoice(self->mTexts[n], 0, 0x10), \
                  self->mVoice = fn_800501FC((u16)self->mVoices[n], 100, &self->mControl.mPosition, 0, 0, 0, 0x22, 0, 0, 0x20))
#define SPEAKS() fn_80051BB0(self->mVoice, 0, 0)



/* The later scene */

static s32 PlaceIsInside(Vec4* at) {
    if (at->z > 1000.0f || at->x < 6000.0f) {
        return 0;
    }
    if (at->z > -1000.0f && at->x < 8000.0f) {
        return 0;
    }
    return 1;
}

static s32 PlaceIsInCorner(Vec4* at) {
    if (at->z > -5000.0f || at->x < 6000.0f) {
        return 0;
    }
    return 1;
}

static void MerylRunScript(Meryl* self, s32 which) {
    s32 name = self->mScripts[which];

    if (name >= 0) {
        ScriptCall(name, NULL);
    }
}

static void GuardBegin(Meryl* self) {
    if (self->mScene == 1) {
        self->mStep = kStepStand;
        self->mPhaseTime = 0;
    } else {
        self->mPhase = kBack;
        self->mMode = kModeWait;
        self->mStep = kStepStand;
        self->mPhaseTime = 10800;
    }
    self->mStepTime = 0;
}

static void MerylGoToPatrol(Meryl* self);
static s32 MerylWalk(Meryl* self);
static s32 MerylReach(Meryl* self, s32 range);
static void MerylGoToSnake(Meryl* self);

static void AwayBegin(Meryl* self) {
    if (self->mAwayTime > 900) {
        self->mStep = kStepStand;
        self->mAwayTime = 0;
        self->mStepTime = 0;
        return;
    }
    if (!fn_7F10377C(self->mControl.mMap, &self->mControl.mPosition, self->mWatch.mZones[0] & 0xFF)) {
        MerylGoToPatrol(self);
        self->mStep = kStepWalk;
        self->mStepTime = 0;
        return;
    }
    if (!SPEAKS() && self->mMotionState & 1) {
        gSnakeControl->mTurn.y = (self->mSnakeYaw + 0x800) & 0xFFF;
        self->mStep = kStepStand;
        self->mAwayTime = 0;
        self->mStepTime = 0;
        return;
    }
    self->mStepTime++;
}

static void BackRecover(Meryl* self) {
    if (self->mStepTime == 0 && SPEAKS()) {
        fn_80050B54(self->mVoice, 0);
        self->mVoice = 0;
    }
    if (self->mEvent == kMerylRecovered) {
        if (PlaceIsInside(&gSnakePosition)) {
            self->mFlags |= 4;
            PadOff(0);
            self->mStep = kStepWalk;
        } else {
            self->mStep = kLaterHold;
        }
        self->mWantedYaw = self->mSnakeYaw;
        self->mStepTime = 0;
        return;
    }
    if (self->mStepTime > 12000 && self->mMotionState & 1) {
        MerylGoToPatrol(self);
        self->mMode = kModeWait;
        self->mStep = kStepStand;
        self->mWantedYaw = self->mSnakeYaw;
        self->mStepTime = 0;
        return;
    }
    self->mStepTime++;
}

static void LaterStrike(Meryl* self) {
    if (self->mEvent == kMerylWasHit) {
        self->mFlags &= ~4;
        PadOn(0);
        self->mStep = kLaterRecover;
        self->mStepTime = 0;
        return;
    }
    if (self->mStepTime == 0) {
        if (gSnakeStatus & kSnakeLow) {
            self->mCommand |= kMerylStrike2;
        } else if (gSnakeStatus & kSnakeDown) {
            self->mCommand |= kMerylStrike3;
            if (!SPEAKS()) {
                SPEAK(kVoiceBehind);
            }
        } else {
            self->mCommand |= kMerylStrike1;
        }
        self->mAnger -= 2;
        if (self->mAnger < 0) {
            self->mAnger = 0;
        }
    }
    if (self->mStepTime > 60 && !(self->mMotionState & 8) || self->mEvent == kMerylStruck) {
        self->mStep = kStepAngry;
        self->mStepTime = 0;
        return;
    }
    self->mStepTime++;
}

static void BackHold(Meryl* self) {
    if (self->mEvent == kMerylWasHit) {
        self->mStep = kLaterRecover;
        self->mStepTime = 0;
        return;
    }
    if (self->mStepTime == 0) {
        gMerylHold = 8;
    }
    if (self->mStepTime == 4) {
        if (gMerylHold & 2) {
            gMerylHold &= ~2;
            self->mStep = kLaterStrike;
            self->mStepTime = 0;
            return;
        }
        if (gMerylHold & 4) {
            gMerylHold &= ~4;
            self->mStep = kStepAngry;
            self->mStepTime = 0;
            return;
        }
    }
    if (self->mStepTime == 8 && gMerylHold & 8) {
        self->mCommand |= kMerylStrikes;
        self->mAnger -= 2;
        if (self->mAnger < 0) {
            self->mAnger = 0;
        }
        gMerylHold |= 1;
    }
    if (self->mStepTime == 64) {
        gMerylHold &= ~8;
    }
    if (self->mStepTime > 64 && (self->mStepTime > 3000 || !(gMerylHold & 1))) {
        self->mStep = kStepAngry;
        self->mStepTime = 0;
        return;
    }
    self->mStepTime++;
}

static void LaterAngry(Meryl* self) {
    self->mCommand |= kMerylStands;
    self->mWantedYaw = self->mSnakeYaw;
    if (self->mEvent == kMerylWasHit) {
        self->mStep = kLaterRecover;
        self->mStepTime = 0;
        if (SPEAKS()) {
            fn_80050B54(self->mVoice, 0);
            self->mVoice = 0;
        }
        return;
    }
    if (self->mStepTime == 0) {
        self->x1004_ = 0;
        if (self->mFlags & 4) {
            self->mFlags &= ~4;
            PadOn(0);
        }
        if (!SPEAKS()) {
            s32 which = gFrames % 2;

            SPEAK(kVoiceAngry + which);
        }
    }
    if (self->mStepTime > 60) {
        if (SPEAKS()) {
            return;
        }
        MerylGoToPatrol(self);
        if (self->mPhase == kGuard) {
            self->mMode = kModeStart;
            self->mStep = kStepStand;
            self->mPhaseTime = 0;
        } else {
            self->mMode = kModeWait;
            self->mStep = kStepStand;
        }
        self->mStepTime = 0;
        return;
    }
    self->mStepTime++;
}

static void GuardStand(Meryl* self) {
    self->mCommand |= kMerylIdles;
    self->mWantedYaw = self->mSnakeYaw;
    if (self->mEvent == kMerylWasHit) {
        self->mMode = kModeStrike;
        self->mStep = kLaterRecover;
        self->mStepTime = 0;
        return;
    }
    if (self->mStepTime % 64 == 0) {
        s32 zone = self->mWatch.mZones[0] & 0xFF;

        if (!fn_7F10377C(self->mControl.mMap, &self->mControl.mPosition, zone)) {
            MerylGoToPatrol(self);
            self->mStep = kStepWalk;
            self->mStepTime = 0;
        }
    }
    self->mStepTime++;
}

static void GuardRecover(Meryl* self) {
    if (self->mStepTime == 0 && SPEAKS()) {
        fn_80050B54(self->mVoice, 0);
        self->mVoice = 0;
    }
    if (self->mEvent == kMerylRecovered) {
        if (PlaceIsInside(&gSnakePosition)) {
            self->mFlags |= 4;
            PadOff(0);
            self->mStep = kStepWalk;
        } else {
            self->mStep = kLaterHold;
        }
        self->mWantedYaw = self->mSnakeYaw;
        self->mStepTime = 0;
        return;
    }
    if (self->mStepTime > 12000 && self->mMotionState & 1) {
        MerylGoToPatrol(self);
        self->mMode = kModeWait;
        self->mStep = kStepStand;
        self->mWantedYaw = self->mSnakeYaw;
        self->mStepTime = 0;
        return;
    }
    self->mStepTime++;
}

static void GuardHold(Meryl* self) {
    if (self->mEvent == kMerylWasHit) {
        self->mStep = kLaterRecover;
        self->mStepTime = 0;
        return;
    }
    if (self->mStepTime == 0) {
        gMerylHold = 8;
    }
    if (self->mStepTime == 4) {
        if (gMerylHold & 2) {
            gMerylHold &= ~2;
            self->mStep = kLaterStrike;
            self->mStepTime = 0;
            return;
        }
        if (gMerylHold & 4) {
            gMerylHold &= ~4;
            self->mStep = kStepAngry;
            self->mStepTime = 0;
            return;
        }
    }
    if (self->mStepTime == 8 && gMerylHold & 8) {
        self->mCommand |= kMerylStrikes;
        self->mAnger -= 2;
        if (self->mAnger < 0) {
            self->mAnger = 0;
        }
        gMerylHold |= 1;
    }
    if (self->mStepTime == 16) {
        gMerylHold &= ~8;
    }
    if (self->mStepTime > 16 && (self->mStepTime > 3000 || !(gMerylHold & 1))) {
        self->mStep = kStepAngry;
        self->mStepTime = 0;
        return;
    }
    self->mStepTime++;
}

static void AwayStand(Meryl* self) {
    if (self->mStepTime == 0) {
        self->mWantedYaw = self->mSnakeYaw;
        self->mVoice = fn_800501FC((u16)self->mVoices[kVoiceHeld], 100, &self->mControl.mPosition, 0, 0, 0, 0x22, 0, 1, 0x20);
    }
    if (self->mStepTime == 20) {
        StreamPlayVoice(self->mTexts[kVoiceHeld], 0, 0x10);
        fn_80051A5C(self->mVoice);
        self->mPlaceTimes[0] = 3600;
        self->mCommand |= kMerylScene;
    }
    if (self->mStepTime > 60 && !SPEAKS()) {
        self->mPhase = kBack;
        self->mMode = kModeWait;
        self->mStep = kStepStand;
        fn_7F02D178(1);
        self->mStepTime = 0;
        self->mPhaseTime = 0;
        MerylRunScript(self, 1);
        return;
    }
    self->mStepTime++;
}

static void BackStared(Meryl* self) {
    self->mStared = 0;
    if (PlaceIsInside(&gSnakePosition) && self->mEvent == kMerylWasHit) {
        self->mMode = kModeStrike;
        self->mStep = kLaterRecover;
        self->mStepTime = 0;
        if (SPEAKS()) {
            fn_80050B54(self->mVoice, 0);
            self->mVoice = 0;
        }
        return;
    }
    if (self->mStepTime == 0) {
        if (!SPEAKS()) {
            if (gPlayStopWait == 0 && gState->mLife > 0) {
                SPEAK(kVoiceStared + self->mStareVoice);
            }
            self->mAnger++;
            if (self->mAnger > 14) {
                self->mAnger = 14;
            }
            self->mStareVoice++;
            if (self->mStareVoice > 4) {
                self->mStareVoice = 0;
            }
        } else {
            self->mStep = kStepStand;
            self->mStepTime = 0;
            return;
        }
    }
    if (self->mStepTime > 120 && !SPEAKS()) {
        self->mStep = kStepStand;
        self->mStepTime = 0;
        return;
    }
    self->mCommand |= kMerylListens;
    self->mWantedYaw = self->mSnakeYaw;
    self->mStepTime++;
}

static void BackStand(Meryl* self) {
    if (!PlaceIsInside(&gSnakePosition)) {
        self->mPhaseTime++;
    }
    self->mCommand |= kMerylIdles;
    self->mWantedYaw = self->mSnakeYaw;
    if (SPEAKS()) {
        self->mStepTime = 0;
    }
    if (self->mEvent == kMerylWasHit) {
        self->mMode = kModeStrike;
        self->mStep = kLaterRecover;
        self->mStepTime = 0;
        return;
    }
    if (self->mPhaseTime > 10800) {
        if (PlaceIsInCorner(&gSnakePosition)) {
            if (!SPEAKS() && gPlayStopWait == 0 && gState->mLife > 0) {
                SPEAK(kVoiceImpatient);
            }
            self->mPhaseTime = 0;
        }
    } else if (self->mStepTime > 120 && self->mStared > 300) {
        self->mStep = kStepStared;
        self->mCommand |= kMerylWaits;
        self->mStepTime = 0;
        return;
    }
    if (self->mStepTime % 64 == 0) {
        s32 zone = self->mWatch.mZones[0] & 0xFF;

        if (!fn_7F10377C(self->mControl.mMap, &self->mControl.mPosition, zone)) {
            MerylGoToPatrol(self);
            self->mStep = kStepWalk;
            self->mStepTime = 0;
        }
    }
    self->mStepTime++;
}

static void GuardWalk(Meryl* self) {
    if (MerylWalk(self)) {
        self->mStep = kStepReach;
        self->mStepTime = 0;
        return;
    }
    self->mStepTime++;
}

static void AwayWalk(Meryl* self) {
    if (self->mAwayTime > 900) {
        self->mStep = kStepStand;
        self->mAwayTime = 0;
        self->mStepTime = 0;
        return;
    }
    if (MerylWalk(self)) {
        self->mStep = kStepReach;
        self->mStepTime = 0;
        return;
    }
    self->mStepTime++;
}

static void BackWalk(Meryl* self) {
    if (PlaceIsInside(&gSnakePosition) && self->mEvent == kMerylWasHit) {
        self->mMode = kModeStrike;
        self->mStep = kLaterRecover;
        self->mStepTime = 0;
        return;
    }
    if (MerylWalk(self)) {
        self->mStep = kStepReach;
        self->mStepTime = 0;
        return;
    }
    self->mStepTime++;
}

static void BackChase(Meryl* self) {
    MerylGoToSnake(self);
    if (MerylWalk(self)) {
        self->mStep = kStepReach;
        self->mStepTime = 0;
        return;
    }
    if (!PlaceIsInside(&gSnakePosition)) {
        self->mStep = kStepAngry;
        self->mStepTime = 0;
        return;
    }
    if (self->mSnakeDistance < 1000 || self->mStepTime > 600) {
        self->mStep = kLaterHold;
        self->mStepTime = 0;
        return;
    }
    self->mStepTime++;
}

static void BackReach(Meryl* self) {
    if (PlaceIsInside(&gSnakePosition) && self->mEvent == kMerylWasHit) {
        self->mMode = kModeStrike;
        self->mStep = kLaterRecover;
        self->mStepTime = 0;
        return;
    }
    if (MerylReach(self, 300) > 0) {
        self->mMode = kModeWait;
        self->mStep = kStepStand;
        self->mSpeed = 1;
        self->mStepTime = 0;
        return;
    }
    self->mStepTime++;
}

static void GuardReach(Meryl* self) {
    if (MerylReach(self, 300) > 0) {
        self->mStep = kStepStand;
        self->mSpeed = 1;
        self->mStepTime = 0;
        return;
    }
    self->mStepTime++;
}

static void GuardReachSnake(Meryl* self) {
    MerylGoToSnake(self);
    if (MerylReach(self, 1000) > 0 || self->mStepTime > 600) {
        self->mStep = kLaterHold;
        self->mSpeed = 1;
        self->mStepTime = 0;
        return;
    }
    self->mStepTime++;
}

static void AwayReach(Meryl* self) {
    if (self->mAwayTime > 900) {
        self->mStep = kStepStand;
        self->mAwayTime = 0;
        self->mStepTime = 0;
        return;
    }
    if (MerylReach(self, 300) > 0) {
        self->mStep = kStepStand;
        self->mAwayTime = 0;
        self->mStepTime = 0;
        return;
    }
    self->mStepTime++;
}

static void BackReachSnake(Meryl* self) {
    MerylGoToSnake(self);
    if (MerylReach(self, 1000) > 0 || self->mStepTime > 600) {
        self->mStep = kLaterHold;
        self->mSpeed = 1;
        self->mStepTime = 0;
        return;
    }
    self->mStepTime++;
}

static void GuardStart(Meryl* self) {
    switch (self->mStep) {
    case kStepBegin:
        GuardBegin(self);
        break;
    case kStepStand:
        GuardStand(self);
        break;
    case kStepWalk:
        GuardWalk(self);
        break;
    case kStepReach:
        GuardReach(self);
        break;
    }
    if (PlaceIsInCorner(&gSnakePosition)) {
        self->mPhase = kAway;
        self->mMode = kModeStart;
        self->mStep = kStepBegin;
        fn_7F02D178(0);
        self->mAwayTime = 0;
        self->mStepTime = 0;
        self->mPhaseTime = 0;
        MerylRunScript(self, 0);
    }
}

static void GuardStrike(Meryl* self) {
    switch (self->mStep) {
    case kLaterRecover:
        GuardRecover(self);
        break;
    case kStepWalk:
        GuardWalk(self);
        break;
    case kStepReach:
        GuardReachSnake(self);
        break;
    case kLaterStrike:
        LaterStrike(self);
        break;
    case kLaterHold:
        GuardHold(self);
        break;
    case kStepAngry:
        LaterAngry(self);
        break;
    }
}

static void AwayStart(Meryl* self) {
    switch (self->mStep) {
    case kStepBegin:
        AwayBegin(self);
        break;
    case kStepWalk:
        AwayWalk(self);
        break;
    case kStepReach:
        AwayReach(self);
        break;
    case kStepStand:
        AwayStand(self);
        break;
    }
}

static void BackStrike(Meryl* self) {
    switch (self->mStep) {
    case kLaterRecover:
        BackRecover(self);
        break;
    case kStepWalk:
        BackChase(self);
        break;
    case kStepReach:
        BackReachSnake(self);
        break;
    case kLaterStrike:
        LaterStrike(self);
        break;
    case kLaterHold:
        BackHold(self);
        break;
    case kStepAngry:
        LaterAngry(self);
        break;
    }
}

static void BackWait(Meryl* self) {
    switch (self->mStep) {
    case kStepWalk:
        BackWalk(self);
        break;
    case kStepReach:
        BackReach(self);
        break;
    case kStepStand:
        BackStand(self);
        break;
    case kStepStared:
        BackStared(self);
        break;
    }
}

static void Guard(Meryl* self) {
    switch (self->mMode) {
    case kModeStart:
        GuardStart(self);
        break;
    case kModeStrike:
        GuardStrike(self);
        break;
    }
}

static void Away(Meryl* self) {
    switch (self->mMode) {
    case kModeStart:
        AwayStart(self);
        break;
    }
}

static void Back(Meryl* self) {
    switch (self->mMode) {
    case kModeWait:
        BackWait(self);
        break;
    case kModeStrike:
        BackStrike(self);
        break;
    }
}

void MerylThinkLater(Meryl* self) {
    s32 i;

    self->mWantedYaw = -1;
    self->mCommand = 0;
    switch (self->mPhase) {
    case kGuard:
        Guard(self);
        break;
    case kAway:
        Away(self);
        break;
    case kBack:
        Back(self);
        break;
    }
    for (i = 0; i < 3; i++) {
        self->mPlaceTimes[i]--;
        if (self->mPlaceTimes[i] < 0) {
            self->mPlaceTimes[i] = 0;
        }
    }
    self->mAwayTime++;
}

/* Where she goes: for both scenes */

static void MerylGoToSnake(Meryl* self) {
    self->mTargetPlace = self->mSnakePlace;
    self->mTarget = self->mSnakeAt;
    self->mTargetMap = self->mSnakeMap;
}

static void MerylGoToNextPatrol(Meryl* self) {
    s32 zone, map;
    s32 next = self->mPatrolAt + 1;

    if (next >= self->mPatrolCount) {
        next = 0;
    }
    self->mPatrolAt = next;
    self->mTarget = self->mPatrol[self->mPatrolAt];
    map = fn_7F103FC0(0, &self->mTarget, &zone);
    self->mTargetPlace = fn_7F0337D4(map, zone, zone);
    self->mTargetMap = map;
}

static void MerylGoToPatrol(Meryl* self) {
    s32 zone, map;

    self->mTarget = self->mPatrol[self->mPatrolAt];
    map = fn_7F103FC0(0, &self->mTarget, &zone);
    self->mTargetPlace = fn_7F0337D4(map, zone, zone);
    self->mTargetMap = map;
}

static void MerylGoAway(Meryl* self) {
    s32 zone, map;

    self->mTarget.x = -5500.0f;
    self->mTarget.y = 0.0f;
    self->mTarget.z = -18000.0f;
    map = fn_7F103FC0(0, &self->mTarget, &zone);
    self->mTargetPlace = fn_7F0337D4(map, zone, zone);
    self->mTargetMap = map;
}

/* The direction to the next place on the way, -1: she is in the last one. */
static s32 MerylFindWay(Meryl* self) {
    s32 here, goal, left;
    Vec4 way;

    fn_7F039A44();
    goal = self->mTargetPlace;
    here = fn_7F1025F8(self->mControl.mMap, &self->mControl.mPosition, self->mHere);
    self->mHere = here;
    left = fn_7F1027E8(here, self->mNext);
    if (goal != self->mGoal || left <= 0) {
        self->mGoal = goal;
        if (fn_7F1027E8(here, goal) <= 1) {
            self->mNextPoint = self->mTarget;
            self->mNext = goal;
            VecSubtract(&self->mNextPoint, &self->mControl.mPosition, &way);
            self->mWantedYaw = VecYaw(&way);
            return -1;
        } else {
            s32 next = fn_7F1029CC(here, goal, &self->mControl.mPosition);
            MapZone* zone = PlaceZoneAt(next);

            self->mNextPoint.x = zone->x;
            self->mNextPoint.y = zone->y;
            self->mNextPoint.z = zone->z;
            self->mNext = next;
        }
    }
    VecSubtract(&self->mNextPoint, &self->mControl.mPosition, &way);
    way.y = 0.0f;
    return VecYaw(&way);
}

/* 1: the way is done but for its last part. */
static s32 MerylWalk(Meryl* self) {
    if (self->mStepTime % 64 == 0) {
        self->mHere = -1;
        self->mGoal = -1;
        MerylFindWay(self);
    }
    self->mWantedYaw = MerylFindWay(self);
    if (self->mWantedYaw < 0) {
        return 1;
    }
    return 0;
}

/* 1: mTarget is within that range. */
static s32 MerylReach(Meryl* self, s32 range) {
    s32 x, z;
    Vec4 way;

    x = self->mTarget.x - self->mControl.mPosition.x;
    way.x = x;
    z = self->mTarget.z - self->mControl.mPosition.z;
    way.z = z;
    if (x > -range && x < range && z > -range && z < range) {
        return 1;
    }
    self->mWantedYaw = VecYaw(&way);
    return 0;
}

/* The first scene */

static void LastBegin(Meryl* self) {
    if (self->mStepTime > 60 && !SPEAKS()) {
        if (gPlayStopWait == 0 && gState->mLife > 0) {
            if (!(self->x1338_[7] & 4)) {
                return;
            }
            self->mSpeed = 2;
            SPEAK(kVoiceReady);
        }
        self->mStep = kStepStand;
        self->mStepTime = 0;
        return;
    }
    self->mStepTime++;
}

static void LastStart(Meryl* self) {
    if (self->mStepTime > 120 && !SPEAKS()) {
        fn_7F02D178(1);
        HudFlagsClear(0x3F);
        self->mFlags &= ~4;
        MerylTargetsOff(self);
        PadOn(0);
        self->mMode = kModeFollow;
        self->mStep = kStepWalk;
        self->mStepTime = 0;
        return;
    }
    self->mStepTime++;
}

static void FirstRecover(Meryl* self) {
    if (self->mEvent == kMerylRecovered) {
        self->mStep = kStepWalk;
        self->mStepTime = 0;
        return;
    }
    if (self->mStepTime > 12000 && self->mMotionState & 1) {
        self->mStep = kStepWalk;
        self->mStepTime = 0;
        return;
    }
    self->mStepTime++;
}

static void FirstStrike(Meryl* self) {
    if (self->mEvent == kMerylWasHit) {
        self->mStep = kFirstRecover;
        self->mStepTime = 0;
        return;
    }
    if (self->mStepTime == 0) {
        if (gSnakeStatus & 0x2082 || SnakeStatus(0, 0x8000000008000000ULL)) {
            self->mCommand |= kMerylStands;
            self->mWantedYaw = self->mSnakeYaw;
            self->mStepTime = 0;
            return;
        }
        if (gSnakeStatus & kSnakeLow) {
            self->mCommand |= kMerylStrike2;
        } else if (gSnakeStatus & kSnakeDown) {
            self->mCommand |= kMerylStrike3;
            if (!SPEAKS()) {
                SPEAK(kVoiceBehind);
            }
        } else {
            self->mCommand |= kMerylStrike1;
        }
        self->mAnger -= 2;
        if (self->mAnger < 0) {
            self->mAnger = 0;
        }
    }
    if (self->mEvent == kMerylStruck || self->mStepTime > 600) {
        self->mSafeTime = 60;
        self->mStep = kStepAngry;
        self->x1004_ = 0;
        self->mStepTime = 0;
        return;
    }
    self->mStepTime++;
}

static void FirstAngry(Meryl* self) {
    self->mCommand |= kMerylStands;
    self->mWantedYaw = self->mSnakeYaw;
    if (self->mEvent == kMerylWasHit) {
        self->mStep = kFirstRecover;
        self->mStepTime = 0;
        if (SPEAKS()) {
            fn_80050B54(self->mVoice, 0);
            self->mVoice = 0;
        }
        return;
    }
    if (self->mStepTime == 0 && !SPEAKS()) {
        s32 which = gFrames % 2;

        SPEAK(kVoiceAngry + which);
    }
    if (self->mStepTime > 60) {
        if (SPEAKS()) {
            return;
        }
        MerylGoToPatrol(self);
        self->mMode = kModeWait;
        self->mStep = kStepStand;
        self->mStepTime = 0;
        return;
    }
    self->mStepTime++;
}

static void EarlyPatrol(Meryl* self) {
    if (self->mStepTime == 0) {
        MerylGoToNextPatrol(self);
    }
    if (self->mStepTime == 60) {
        fn_7F02D178(1);
        MerylTargetsOff(self);
        self->mFlags &= ~4;
        PadOn(0);
    }
    if (MerylReach(self, 350)) {
        self->mStep = kStepStand;
        self->mStepTime = 0;
        return;
    }
    self->mStepTime++;
}

static s32 SnakeIsIn(s32 x1, s32 z1, s32 x2, s32 z2) {
    s32 x, z;

    if (!(gSnakeStatus & 0x40)) {
        return 0;
    }
    x = gSnakePosition.x;
    z = gSnakePosition.z;
    if (x < x1 || x > x2 || z < z1 || z > z2) {
        return 0;
    }
    return 1;
}

static s32 SnakeIsAtDoor(void) {
    if (gSnakePosition.z < -14000.0f && gSnakePosition.x > -6000.0f && gSnakePosition.x < -4000.0f) {
        return 1;
    }
    return 0;
}

static void EarlyStand(Meryl* self) {
    s32 zone;

    if (self->mEvent == kMerylWasHit) {
        self->mMode = kModeStrike;
        self->mStep = kFirstRecover;
        self->mStepTime = 0;
        return;
    }
    if (SPEAKS()) {
        self->mStepTime = 0;
    }
    if (self->mStepTime > 120) {
        if (SnakeIsIn(-1000, -9600, 1500, -8500)) {
            if (self->mPlaceTimes[0] == 0) {
                if (gPlayStopWait == 0 && gState->mLife > 0) {
                    SPEAK(kVoiceAtPlace1);
                }
                self->mPlaceTimes[0] = 1800;
            }
        } else if (SnakeIsIn(5500, -9000, 7000, -8500)) {
            if (self->mPlaceTimes[1] == 0) {
                if (gPlayStopWait == 0 && gState->mLife > 0) {
                    SPEAK(kVoiceAtPlace2);
                }
                self->mPlaceTimes[1] = 1800;
            }
        } else if (SnakeIsIn(-9000, -9000, -7500, -8500)) {
            if (self->mPlaceTimes[2] == 0) {
                if (gPlayStopWait == 0 && gState->mLife > 0) {
                    SPEAK(kVoiceAtPlace2);
                }
                self->mPlaceTimes[2] = 1800;
            }
        }
    }
    if (self->mStepTime > 120) {
        if (self->mStared > 300) {
            self->mStep = kStepStared;
            self->mCommand |= kMerylWaits;
            self->mStepTime = 0;
            return;
        }
        if (self->mStaredOther > 300) {
            self->mStep = kStepStaredOther;
            self->mCommand |= kMerylWaits;
            self->mStepTime = 0;
            return;
        }
    }
    if (self->mPhaseTime > 7200 || SnakeIsAtDoor()) {
        self->mSpeed = 2;
        self->mPhase = kLate;
        self->mMode = kModeWait;
        self->mStep = kStepStand;
        self->mStepTime = 0;
        self->mPhaseTime = 0;
        return;
    }
    if (self->mStepTime % 64 == 0) {
        s32 map = fn_7F103FC0(0, &self->mTarget, &zone);

        if (!fn_7F10377C(map, &self->mControl.mPosition, zone)) {
            self->mStep = kStepWalk;
            self->mStepTime = 0;
        }
    }
    self->mCommand |= kMerylWaits;
    self->mWantedYaw = self->mSnakeYaw;
    self->mStepTime++;
}

static void FirstStared(Meryl* self) {
    self->mStared = 0;
    if (self->mEvent == kMerylWasHit) {
        self->mMode = kModeStrike;
        self->mStep = kFirstRecover;
        self->mStepTime = 0;
        if (SPEAKS()) {
            fn_80050B54(self->mVoice, 0);
            self->mVoice = 0;
        }
        return;
    }
    if (self->mStepTime == 0) {
        if (!SPEAKS()) {
            if (gPlayStopWait == 0 && gState->mLife > 0) {
                SPEAK(kVoiceStared + self->mStareVoice);
            }
            self->mAnger++;
            if (self->mAnger > 14) {
                self->mAnger = 14;
            }
            self->mStareVoice++;
            if (self->mStareVoice > 4) {
                self->mStareVoice = 0;
            }
        } else {
            self->mStep = kStepStand;
            self->mStepTime = 0;
            return;
        }
    }
    if (self->mStepTime > 120 && !SPEAKS()) {
        self->mStep = kStepStand;
        self->mStepTime = 0;
        return;
    }
    self->mCommand |= kMerylListens;
    self->mWantedYaw = self->mSnakeYaw;
    self->mStepTime++;
}

static void FirstStaredOther(Meryl* self) {
    self->mStaredOther = 0;
    if (self->mEvent == kMerylWasHit) {
        self->mMode = kModeStrike;
        self->mStep = kFirstRecover;
        self->mStepTime = 0;
        if (SPEAKS()) {
            fn_80050B54(self->mVoice, 0);
            self->mVoice = 0;
        }
        return;
    }
    if (self->mStepTime == 0) {
        if (!SPEAKS()) {
            if (gPlayStopWait == 0 && gState->mLife > 0) {
                s32 which = gFrames % 2;

                SPEAK(kVoiceAngry + which);
            }
        } else {
            self->mStep = kStepStand;
            self->mStepTime = 0;
            return;
        }
    }
    if (self->mStepTime > 120 && !SPEAKS()) {
        self->mStep = kStepStand;
        self->mStepTime = 0;
        return;
    }
    self->mCommand |= kMerylStands;
    self->mWantedYaw = self->mSnakeYaw;
    self->mStepTime++;
}

static void LateStand(Meryl* self) {
    if (SPEAKS()) {
        self->mStepTime = 0;
    }
    if (self->mEvent == kMerylWasHit) {
        self->mMode = kModeStrike;
        self->mStep = kFirstRecover;
        self->mStepTime = 0;
        return;
    }
    if (self->mStepTime > 30) {
        if (SnakeIsIn(1000, -9600, 1500, -8500)) {
            if (self->mPlaceTimes[0] == 0) {
                if (gPlayStopWait == 0 && gState->mLife > 0) {
                    SPEAK(kVoiceAtPlace1);
                }
                self->mPlaceTimes[0] = 1800;
            }
        } else if (SnakeIsIn(5500, -9000, 7000, -8500)) {
            if (self->mPlaceTimes[1] == 0) {
                if (gPlayStopWait == 0 && gState->mLife > 0) {
                    SPEAK(kVoiceAtPlace2);
                }
                self->mPlaceTimes[1] = 1800;
            }
        } else if (SnakeIsIn(-9000, -9000, -7500, -8500)) {
            if (self->mPlaceTimes[2] == 0) {
                if (gPlayStopWait == 0 && gState->mLife > 0) {
                    SPEAK(kVoiceAtPlace2);
                }
                self->mPlaceTimes[2] = 1800;
            }
        }
    }
    if (self->mStepTime > 120) {
        if (self->mStared > 300) {
            self->mStep = kStepStared;
            self->mCommand |= kMerylWaits;
            self->mStepTime = 0;
            return;
        }
        if (self->mStaredOther > 300) {
            self->mStep = kStepStaredOther;
            self->mCommand |= kMerylWaits;
            self->mStepTime = 0;
            return;
        }
    }
    if (self->mPhaseTime > 7200 && !(self->x1338_[6] & 4) && !(gGameStatus & 0x20) && gPlayStopWait == 0) {
        self->mSpeed = 2;
        self->mPhase = kLast;
        self->mMode = kModeStart;
        self->mStep = kStepBegin;
        HudFlagsSet(0x3F);
        fn_7F02D178(0);
        self->mFlags |= 4;
        PadOff(0);
        self->mStepTime = 0;
        self->mPhaseTime = 0;
        return;
    }
    if (self->mSnakeDistance > 3500 && !(gSnakeStatus & 2)) {
        self->mMode = kModeFollow;
        self->mStep = kStepWalk;
        self->mStepTime = 0;
        return;
    }
    self->mCommand |= kMerylAims;
    self->mWantedYaw = self->mSnakeYaw;
    self->mStepTime++;
}

static void LastStand(Meryl* self) {
    s32 zone;

    if (self->mEvent == kMerylWasHit) {
        self->mMode = kModeStrike;
        self->mStep = kFirstRecover;
        self->mStepTime = 0;
        return;
    }
    if (self->mStepTime == 0) {
        MerylGoAway(self);
    }
    if (self->mStepTime % 64 == 0) {
        s32 map = fn_7F103FC0(0, &self->mTarget, &zone);

        if (!fn_7F10377C(map, &self->mControl.mPosition, zone)) {
            self->mMode = kModeFollow;
            self->mStep = kStepWalk;
            self->mStepTime = 0;
        }
    }
    if (self->mStepTime > 120) {
        if (self->mStared > 300) {
            self->mStep = kStepStared;
            self->mCommand |= kMerylWaits;
            self->mStepTime = 0;
            return;
        }
        if (self->mStaredOther > 300) {
            self->mStep = kStepStaredOther;
            self->mCommand |= kMerylWaits;
            self->mStepTime = 0;
            return;
        }
    }
    self->mCommand |= kMerylStands;
    self->mWantedYaw = self->mSnakeYaw;
    self->mStepTime++;
}

static void LateWalk(Meryl* self) {
    if (self->mEvent == kMerylWasHit) {
        self->mMode = kModeStrike;
        self->mStep = kFirstRecover;
        self->mStepTime = 0;
        return;
    }
    if (self->mSnakeDistance > 4000) {
        self->mSpeed = 2;
    } else if (self->mSnakeDistance < 3000) {
        self->mSpeed = 1;
    }
    MerylGoToSnake(self);
    if (MerylWalk(self)) {
        self->mStep = kStepReach;
        self->mSpeed = 1;
        self->mStepTime = 0;
        return;
    }
    if (self->mSnakeDistance < 2500
        && (self->mSees == 2 || gSnakeStatus & 0x82 || SnakeStatus(0, 0x8000000008000000ULL))) {
        self->mMode = kModeWait;
        self->mStep = kStepStand;
        self->mSpeed = 1;
        self->mStepTime = 0;
        return;
    }
    self->mStepTime++;
}

static void EarlyWalk(Meryl* self) {
    if (self->mEvent == kMerylWasHit) {
        self->mMode = kModeStrike;
        self->mStep = kFirstRecover;
        self->mStepTime = 0;
        return;
    }
    if (MerylWalk(self)) {
        self->mStep = kStepReach;
        self->mStepTime = 0;
        return;
    }
    if (self->mPhaseTime > 7200) {
        self->mSpeed = 2;
        self->mPhase = kLate;
        self->mMode = kModeWait;
        self->mStep = kStepStand;
        self->mStepTime = 0;
        self->mPhaseTime = 0;
        return;
    }
    self->mStepTime++;
}

static void FirstChase(Meryl* self) {
    MerylGoToSnake(self);
    if (MerylWalk(self)) {
        self->mStep = kStepReach;
        self->mStepTime = 0;
        return;
    }
    if (self->mSnakeDistance < 2500) {
        if (self->mSees == 2 && !(gSnakeStatus & 0x2082)) {
            if (SnakeStatus(0, 0x8000000008000000ULL)) {
                if (self->mFlags & 4) {
                    self->mFlags &= ~4;
                    PadOn(0);
                }
                self->mCommand |= kMerylAims;
                self->mWantedYaw = self->mSnakeYaw;
                return;
            }
            self->mFlags |= 4;
            PadOff(0);
            if (self->mSnakeDistance < 1000 && !(gSnakeStatus & 0x10000000000000ULL)) {
                self->mStep = kFirstStrike;
                self->mStepTime = 0;
                return;
            }
        } else {
            if (self->mFlags & 4) {
                self->mFlags &= ~4;
                PadOn(0);
            }
            if (fn_7F10B744(self->mControl.mMap, &gSnakePosition, &self->mControl.mPosition, 0x8F, 0, 8)
                && gSnakeStatus & 0x80 || gSnakeStatus & 0x2002) {
                self->mCommand |= kMerylAims;
                self->mWantedYaw = self->mSnakeYaw;
            }
        }
    }
    self->mStepTime++;
}

static void LastWalk(Meryl* self) {
    if (self->mStepTime == 0) {
        MerylGoAway(self);
    }
    if (self->mEvent == kMerylWasHit) {
        self->mMode = kModeStrike;
        self->mStep = kFirstRecover;
        self->mStepTime = 0;
        return;
    }
    if (MerylWalk(self)) {
        self->mStep = kStepReach;
        self->mStepTime = 0;
        return;
    }
    self->mStepTime++;
}

static void LateReach(Meryl* self) {
    if (self->mEvent == kMerylWasHit) {
        self->mMode = kModeStrike;
        self->mStep = kFirstRecover;
        self->mStepTime = 0;
        return;
    }
    if (self->mSnakeDistance > 4000) {
        self->mSpeed = 2;
    } else if (self->mSnakeDistance < 3000) {
        self->mSpeed = 1;
    }
    MerylGoToSnake(self);
    if (self->mStepTime & 0x40) {
        self->mHere = fn_7F1025F8(self->mControl.mMapBit, &self->mControl.mPosition, -1);
        if (fn_7F1027E8(self->mHere, self->mTargetPlace) > 1) {
            self->mStep = kStepWalk;
            self->mStepTime = 0;
            return;
        }
    }
    if (MerylReach(self, 2500) > 0) {
        self->mMode = kModeWait;
        self->mStep = kStepStand;
        self->mSpeed = 1;
        self->mStepTime = 0;
        return;
    }
    self->mStepTime++;
}

static void EarlyReach(Meryl* self) {
    if (self->mEvent == kMerylWasHit) {
        self->mMode = kModeStrike;
        self->mStep = kFirstRecover;
        self->mStepTime = 0;
        return;
    }
    if (MerylReach(self, 300) > 0) {
        self->mStep = kStepStand;
        self->mSpeed = 1;
        self->mStepTime = 0;
        return;
    }
    if (self->mPhaseTime > 7200) {
        self->mSpeed = 2;
        self->mPhase = kLate;
        self->mMode = kModeWait;
        self->mStep = kStepStand;
        self->mStepTime = 0;
        self->mPhaseTime = 0;
        return;
    }
    self->mStepTime++;
}

static void FirstReachSnake(Meryl* self) {
    s32 reached;

    MerylGoToSnake(self);
    reached = MerylReach(self, 1000);
    if (reached < 0 || self->mSees != 2) {
        self->mStep = kStepWalk;
        self->mStepTime = 0;
        return;
    }
    if (reached > 0 && !(gSnakeStatus & 0x10000000000000ULL)) {
        self->mStep = kFirstStrike;
        self->mSpeed = 1;
        self->mStepTime = 0;
        return;
    }
    self->mStepTime++;
}

static void LastReach(Meryl* self) {
    if (self->mEvent == kMerylWasHit) {
        self->mMode = kModeStrike;
        self->mStep = kFirstRecover;
        self->mStepTime = 0;
        return;
    }
    if (self->mStepTime & 0x40) {
        self->mHere = fn_7F1025F8(self->mControl.mMapBit, &self->mControl.mPosition, -1);
        if (fn_7F1027E8(self->mHere, self->mTargetPlace) > 1) {
            self->mStep = kStepWalk;
            self->mStepTime = 0;
            return;
        }
    }
    if (MerylReach(self, 300) > 0) {
        self->mMode = kModeWait;
        self->mStep = kStepStand;
        self->mSpeed = 1;
        self->mStepTime = 0;
        return;
    }
    self->mStepTime++;
}

static void Begin(Meryl* self) {
    self->mPatrolAt = 2;
    self->mPhase = kEarly;
    self->mMode = kModeWait;
    self->mStep = kStepPatrol;
    self->mStepTime = 0;
    self->mPhaseTime = 0;
    self->mSafeTime = 120;
}

static void LastModeStart(Meryl* self) {
    switch (self->mStep) {
    case kStepBegin:
        LastBegin(self);
        break;
    case kStepStand:
        LastStart(self);
        break;
    }
}

static void LateFollow(Meryl* self) {
    switch (self->mStep) {
    case kStepWalk:
        LateWalk(self);
        break;
    case kStepReach:
        LateReach(self);
        break;
    }
}

static void LastFollow(Meryl* self) {
    switch (self->mStep) {
    case kStepWalk:
        LastWalk(self);
        break;
    case kStepReach:
        LastReach(self);
        break;
    }
}

static void EarlyWait(Meryl* self) {
    switch (self->mStep) {
    case kStepPatrol:
        EarlyPatrol(self);
        break;
    case kStepWalk:
        EarlyWalk(self);
        break;
    case kStepReach:
        EarlyReach(self);
        break;
    case kStepStand:
        EarlyStand(self);
        break;
    case kStepStared:
        FirstStared(self);
        break;
    case kStepStaredOther:
        FirstStaredOther(self);
        break;
    }
}

static void FirstModeStrike(Meryl* self) {
    switch (self->mStep) {
    case kFirstRecover:
        FirstRecover(self);
        break;
    case kStepWalk:
        FirstChase(self);
        break;
    case kStepReach:
        FirstReachSnake(self);
        break;
    case kFirstStrike:
        FirstStrike(self);
        break;
    case kStepAngry:
        FirstAngry(self);
        break;
    }
}

static void LateWait(Meryl* self) {
    switch (self->mStep) {
    case kStepStand:
        LateStand(self);
        break;
    case kStepStared:
        FirstStared(self);
        break;
    case kStepStaredOther:
        FirstStaredOther(self);
        break;
    }
}

static void LastWait(Meryl* self) {
    switch (self->mStep) {
    case kStepStand:
        LastStand(self);
        break;
    case kStepStared:
        FirstStared(self);
        break;
    case kStepStaredOther:
        FirstStaredOther(self);
        break;
    }
}

static void PhaseBegin(Meryl* self) {
    switch (self->mMode) {
    case kModeStart:
        Begin(self);
        break;
    }
}

static void PhaseEarly(Meryl* self) {
    switch (self->mMode) {
    case kModeWait:
        EarlyWait(self);
        break;
    case kModeStrike:
        FirstModeStrike(self);
        break;
    }
}

static void PhaseLate(Meryl* self) {
    switch (self->mMode) {
    case kModeFollow:
        LateFollow(self);
        break;
    case kModeWait:
        LateWait(self);
        break;
    case kModeStrike:
        FirstModeStrike(self);
        break;
    }
}

static void PhaseLast(Meryl* self) {
    switch (self->mMode) {
    case kModeStart:
        LastModeStart(self);
        break;
    case kModeFollow:
        LastFollow(self);
        break;
    case kModeWait:
        LastWait(self);
        break;
    case kModeStrike:
        FirstModeStrike(self);
        break;
    }
}

void MerylThinkFirst(Meryl* self) {
    s32 i;

    self->mWantedYaw = -1;
    self->mCommand = 0;
    switch (self->mPhase) {
    case kBegin:
        PhaseBegin(self);
        break;
    case kEarly:
        PhaseEarly(self);
        break;
    case kLate:
        PhaseLate(self);
        break;
    case kLast:
        PhaseLast(self);
        break;
    }
    for (i = 0; i < 3; i++) {
        self->mPlaceTimes[i]--;
        if (self->mPlaceTimes[i] < 0) {
            self->mPlaceTimes[i] = 0;
        }
    }
}
