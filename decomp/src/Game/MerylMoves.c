#include "Engine/Ease.h"
#include "Engine/GameState.h"
#include "Engine/Math.h"
#include "Engine/Pad.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Cartridges.h"
#include "Game/Control.h"
#include "Game/Effects.h"
#include "Game/FigureTargets.h"
#include "Game/GameTask.h"
#include "Game/Ground.h"
#include "Game/GuardTools.h"
#include "Game/HitEffects.h"
#include "Game/ItemPanels.h"
#include "Game/Items.h"
#include "Game/Meryl.h"
#include "Game/MerylAlly.h"
#include "Game/Motion.h"
#include "Game/PadVibration.h"
#include "Game/Radar.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"
#include "Game/StreamPlayer.h"
#include "Game/Target.h"
#include "Game/Walls.h"
#include "Game/Watcher.h"
#include "Sdk/MTX.h"
#include "Sound/Voice.h"

/* Meryl who fights Snake: how she carries out what MerylThink.c wants, what hits her, how she falls, is held, thrown and dragged, and what
 * she sees. The jail's guard (JailGuardActs.c) was made after the same pattern. The motions are only known by their numbers. */

typedef void (*MerylFunc)(Meryl* self, s32 time);

enum {
    kViewLength = 4000,
    kMerylShoots = 0x40000,         /* mCommand, together with kMerylWaits */
    kAllBones = 0xFFFFFF
};

enum {                              /* mReaction: what she does because she was hit. Partly guesses */
    kReactHeld = 1,
    kReactThrown = 2,
    kReactStaggers = 3,
    kReactShot = 4,
    kReactShotHead = 5,
    kReactDead = 6,
    kReactKnockedDown = 7,
    kReactFalls = 8,
    kReactStunned = 9,
    kReactLetGo = 11,
    kReactSinks = 12,
    kReactSinksDead = 13,
    kReactDropped = 14,
    kReactDroppedFront = 15,
    kReactBlast = 16,
    kReactKilledLying = 17
};

enum {                              /* Meryl.mShakeFlags */
    kShakes1 = 1,
    kShakes2 = 2,
    kShakes3 = 4,
    kShakesPart = 8
};

enum {                              /* Meryl.mFlags */
    kFlagBleeds = 1,
    kFlagHelpless = 2,
    kFlagPadIsOff = 4,
    kFlagLiesAlready = 0x10,
    kFlagCanBeHurt = 0x20,
    kFlagIsMoved = 0x40,
    kFlagStaggered = 0x80
};

/* The kinds of attacks (Target.mKind). */
#define HIT_BLOW 0x30310000000LL
#define HIT_LAST_BLOW 0x2210000000LL            /* the last of several */
#define HIT_HOLDS_STILL 0x40000000000000LL      /* a guess */
#define HIT_STOPS 0x80000000000000LL            /* a guess */
#define HIT_SLEEP 0x80002
#define HIT_STUN 0x800
#define HIT_WOUNDS 0x80000000683FCLL            /* a bullet or an explosion */
#define HIT_BLAST 0x203E0
#define HIT_BULLET 0x800000004801CLL

#define MOTION_ENDED(self) ((self)->mBody.mMotion->mLayers->mFlags & 4)

/* she is less than half a meter above the ground */
#define SHAKE_NEAR_GROUND(self, control)                        \
    if ((control)->mPosition.y - (control)->mGround < 500.0f) { \
        MerylShakes(self, kShakes1);                            \
    }

/* one of two voices, by the scene */
#define CRY(self, later, first) SoundPlayFull(&(self)->mControl.mPosition, (self)->mScene == 0 ? (first) : (later))

/* The one who holds her is told that she is gone. */
#define FREE_FROM(holder, flags)     \
    (holder)->mFlags |= (flags);     \
    if ((holder)->x8_ != NULL) {     \
        (holder)->x8_ = NULL;        \
    }

static void MerylTellEnd(Meryl* self, s32 end);
static void MerylTurnWaist(Meryl* self);
static s32 MerylInitBlow(Meryl* self, s32 which);
static s32 MerylSnakeIsWeak(void);
static s32 MerylDoCommand(Meryl* self);
static void MerylDo(Meryl* self, MerylFunc func);
static void MerylWalks(Meryl* self, s32 time);
static void MerylSetMotion(Meryl* self, s32 motion, s32 frames);
static void MerylClearSecond(Meryl* self);
static void MerylStrikes1(Meryl* self, s32 time);
static void MerylStrikesHeld(Meryl* self, s32 time);
static void MerylStrikes3(Meryl* self, s32 time);
static void MerylStrikes2(Meryl* self, s32 time);
static void MerylGetsUp(Meryl* self, s32 time);
static void MerylStaysSafe(Meryl* self);
static void MerylMove(Meryl* self);
static void MerylStands(Meryl* self, s32 time);
static void MerylListens(Meryl* self, s32 time);
static void MerylAims(Meryl* self, s32 time);
static void MerylStandsAngry(Meryl* self, s32 time);
static void MerylIdles(Meryl* self, s32 time);
static void MerylPlaysScene(Meryl* self, s32 time);
static void MerylWaits(Meryl* self, s32 time);
static s32 MerylYawToSnake(Meryl* self);
static void MerylShoots(Meryl* self, s32 time);
static void MerylFire(Meryl* self);
static void MerylFlinches(Meryl* self, s32 time);
static void MerylMotionNow(Meryl* self, s32 motion, s32 frames, s32 bones);
static void MerylIsKnockedDown(Meryl* self, s32 time);
static void MerylShakes(Meryl* self, s32 flags);
static void MerylFalls(Meryl* self, s32 time);
static void MerylIsDead(Meryl* self, s32 time);
static void MerylStaggers(Meryl* self, s32 time);
static void MerylLies(Meryl* self, s32 time);
static void MerylIsTaken(Meryl* self, s32 time);
static void MerylIsDragged(Meryl* self, s32 time);
static void MerylIsDropped(Meryl* self, s32 time);
static s32 MerylIsTakenNow(Meryl* self);
static s32 MerylTakeHitsLying(Meryl* self);
static s32 MerylIsLetGoNow(Meryl* self);
static void MerylSlipsAway(Meryl* self);
static s32 MerylMoveToHands(Meryl* self, s32 frames);
static void MerylTakenPlace(Meryl* self, Vec4* to);
static s32 MerylStayInHands(Meryl* self, s32 frames);
static void MerylDraggedPlace(Meryl* self, Vec4* to);
static void MerylIsChoked(Meryl* self, s32 time);
static void MerylIsPulled(Meryl* self, s32 time);
static void MerylIsHeld(Meryl* self, s32 time);
static void MerylStruggles(Meryl* self, s32 time);
static void MerylGotFree(Meryl* self, s32 time);
static void MerylIsLetGo(Meryl* self, s32 time);
static void MerylSinksDown(Meryl* self, s32 time);
static void MerylStayInArms(Meryl* self);
static s32 MerylFollowHold(Meryl* self);
static s32 MerylPulledNow(Meryl* self);
static void MerylIsThrown(Meryl* self, s32 time);
static void MerylStepSounds(Meryl* self);
static void MerylRunAct(Meryl* self);
static void MerylRelease(MerylHeld* held);
static s32 MerylTakeHits(Meryl* self);
static void MerylForgetHits(Meryl* self);
static void MerylFeels(Meryl* self);
static void MerylSense(Meryl* self);
static void MerylCountStare(Meryl* self);
static void MerylCountOtherStare(Meryl* self);
static void MerylLookForSnake(Meryl* self);

/* For the stage's scripts: how the fight ends. 2: Snake may die from her blow, 1: she is dead (guesses) */
static void MerylTellEnd(Meryl* self, s32 end) {
    if (end == 2) {
        gState->x15dc_ = 3;
        return;
    }
    if (end == 1 && gState->x15da_ < 126) {
        gState->x15dc_ = 2;
        return;
    }
    if (end == 1 && gState->x15da_ >= 126) {
        gState->x15dc_ = 4;
        return;
    }
    gState->x15dc_ = 0;
}

/* She aims at Snake's height, and to his side as far as her waist turns. */
static void MerylTurnWaist(Meryl* self) {
    s32 pitch, way;

    pitch = (YawOf(self->mSnakeDistance,
                   SnakeActorPtr->mObject->mParts[12].mMatrix.mRow[3].y - self->mBody.mObject->mParts[12].mMatrix.mRow[3].y) &
             0xFFF) -
            0x400;
    if (pitch > 0x100) {
        pitch = 0x100;
    } else if (pitch < -0x100) {
        pitch = -0x100;
    }
    self->mWaist.x = pitch;
    way = AngleWay(self->mControl.mRotation.y, self->mSnakeYaw);
    if (way < 0x200 && way > -0x200) {
        self->mWaist.y = way;
    }
}

static Vec4 sBlowWay = {5.0f, 0.0f, 100.0f, 0.0f};
static Vec4 sBlowSize = {700.0f, 300.0f, 700.0f, 0.0f};

/* Her hand or foot hits Snake in this frame. */
static s32 MerylInitBlow(Meryl* self, s32 which) {
    Vec4 way;
    Vec4* size = &sBlowSize;
    Vec4* from = &sBlowWay;
    Target* blow = &self->xd20_[1];
    TargetDamage* damage = &self->mBlowDamage;
    s32 part;

    switch (which) {
    case 0:
        part = 10;
        break;
    case 1:
        part = 15;
        break;
    }
    TargetInit(blow, 0x1000000, 0, 1, size, &lbl_7F493220);
    TargetSetKind(blow, 0x1000000100000000LL);
    TargetSetMatrixPlace(blow, &self->mBody.mObject->mParts[part].mMatrix, gCurrentMap);
    TransformMake(&self->mControl.mPosition, &self->mControl.mRotation);
    TransformDirections(from, &way, 1);
    TargetSetDamage(blow, damage, 0, 0xFF, 0, 0x10, &way);
    TargetAdd(blow);
    return 1;
}

/* Whether the blow would kill Snake, who may have a ration or something else in his hand (guesses) */
static s32 MerylSnakeIsWeak(void) {
    if (gState->mItem != 1 || (fn_7F19A93C() & kPanelRationFrozen)) {
        if (gState->mItem != 7) {
            if (gState->mLife <= 16) {
                return 1;
            }
        } else {
            if (gState->mLife <= 8) {
                return 1;
            }
        }
    }
    return 0;
}

/* 1: she does what MerylThink.c wants. */
static s32 MerylDoCommand(Meryl* self) {
    if (self->mCommand & kMerylStrike1) {
        MerylDo(self, MerylStrikes1);
        return 1;
    }
    if (self->mCommand & kMerylStrikes) {
        MerylDo(self, MerylStrikesHeld);
        return 1;
    }
    if (self->mCommand & kMerylStrike2) {
        MerylDo(self, MerylStrikes2);
        return 1;
    }
    if (self->mCommand & kMerylStrike3) {
        MerylDo(self, MerylStrikes3);
        return 1;
    }
    if (self->mCommand & kMerylListens) {
        MerylDo(self, MerylListens);
        return 1;
    }
    if (self->mCommand & kMerylAims) {
        MerylDo(self, MerylAims);
        return 1;
    }
    if (self->mCommand & kMerylStands) {
        MerylDo(self, MerylStandsAngry);
        return 1;
    }
    if (self->mCommand & kMerylIdles) {
        MerylDo(self, MerylIdles);
        return 1;
    }
    if (self->mCommand & kMerylScene) {
        MerylDo(self, MerylPlaysScene);
        return 1;
    }
    if (self->mCommand & kMerylWaits) {
        MerylDo(self, MerylWaits);
        return 1;
    }
    return 0;
}

static void MerylDo(Meryl* self, MerylFunc func) {
    self->mMotion.mFunc = func;
    self->mMotion.mTime = 0;
    self->mControl.mTurn.z = 0;
    self->mControl.mTurn.x = 0;
}

/* She goes to mWantedYaw, along the walls that she touches. */
static void MerylWalks(Meryl* self, s32 time) {
    s32 goal;
    s32 wall;
    s32 other;
    s32 away;
    s32 motion;
    s32 count;
    Vec4* walls;

    MerylTargetsOn(self);
    if (gSnakeStatus & 0x20) {
        MerylTouchOff(self);
    }
    self->mMotionState = 1;
    self->mViewLength = kViewLength;
    if (MerylTakeHits(self)) {
        MerylClearSecond(self);
        return;
    }
    if (MerylDoCommand(self)) {
        MerylClearSecond(self);
        return;
    }
    walls = self->mControl.mToWalls;
    motion = self->mMotion.mNumber;
    wall = -1;
    goal = self->mWantedYaw;
    if ((self->mSpeed & 2) && motion != 0x20) {
        MerylSetMotion(self, 0x20, 40);
    } else if ((self->mSpeed & 1) && motion != 0x28) {
        MerylSetMotion(self, 0x28, 40);
    }
    if (goal >= 0) {
        count = self->mControl.mWallCount;
        if (count > 0) {
            wall = VecYaw(walls);
            if (count > 1) {
                other = VecYaw(&self->mControl.mToWalls[1]);
                away = AngleBetween(goal, wall);
                if (AngleBetween(goal, other) < away) {
                    wall = other;
                }
            }
        }
    }
    if (goal < 0) {
        MerylDo(self, MerylStands);
        MerylClearSecond(self);
        return;
    }
    switch (AngleSide(goal, wall)) {
    case 1:
        goal = (wall - 0x400) & 0xFFF;
        break;
    case 2:
        goal = (wall + 0x400) & 0xFFF;
        break;
    }
    self->mControl.mTurn.y = goal;
    self->mFacing = EaseAngleBy4(self->mFacing, self->mControl.mRotation.y);
}

static void MerylSetMotion(Meryl* self, s32 motion, s32 frames) {
    if (self->mMotion.mNumber != motion) {
        self->mMotion.mNumber = motion;
        fn_7F042C94(&self->mBody, 0, motion, 0, 0xFFFFF, frames);
    }
}

static void MerylClearSecond(Meryl* self) {
    self->mMotion.mFunc2 = NULL;
    self->mMotion.mTime2 = 0;
    self->mControl.mTurn.z = 0;
    self->mControl.mTurn.x = 0;
}

/* She strikes him who stands before her: with the hand. Snake can't move meanwhile. */
static void MerylStrikes1(Meryl* self, s32 time) {
    self->mMotionState |= 1;
    self->mMotionState |= 8;
    self->mViewLength = kViewLength;
    MerylTargetsOff(self);
    if (time == 0) {
        self->mFlags |= kFlagPadIsOff;
        PadOff(0);
        MerylSetMotion(self, 0x2A, 40);
    }
    if (time == 2) {
        gSnakeControl->mTurn.y = (self->mSnakeYaw + 0x800) & 0xFFF;
    }
    if (time == 164) {
        CRY(self, 0x7C7, 0x74C);
    }
    if (time == 169 && MerylInitBlow(self, 0)) {
        CRY(self, 0x6C2, 0x744);
        if (MerylSnakeIsWeak()) {
            MerylTellEnd(self, 2);
        }
    }
    if (MOTION_ENDED(self)) {
        self->mEvent = kMerylStruck;
        self->mFlags &= ~kFlagPadIsOff;
        PadOn(0);
        MerylDo(self, MerylStands);
    } else {
        self->mControl.mTurn.y = self->mSnakeYaw;
    }
}

/* together with the hold: Snake's moves do the rest */
static void MerylStrikesHeld(Meryl* self, s32 time) {
    self->mMotionState |= 1;
    self->mMotionState |= 8;
    self->mViewLength = kViewLength;
    MerylTargetsOff(self);
    if (time == 0) {
        MerylSetMotion(self, 0x26, 40);
    }
    if (time == 60) {
        SoundPlayAt(0x7C1, &self->mControl.mPosition, 1);
    }
    if (MOTION_ENDED(self)) {
        self->mEvent = kMerylStruck;
        MerylDo(self, MerylStands);
    } else {
        self->mControl.mTurn.y = self->mSnakeYaw;
    }
}

/* first takes away what he wears */
static void MerylStrikes3(Meryl* self, s32 time) {
    self->mMotionState |= 1;
    self->mMotionState |= 8;
    self->mBody.mFlags &= ~1;
    self->mViewLength = kViewLength;
    MerylTargetsOff(self);
    if (time == 0) {
        self->mFlags |= kFlagPadIsOff;
        PadOff(0);
        MerylSetMotion(self, 0x30, 40);
    }
    if (time == 180) {
        gState->mItem = 0;
        SoundPlayFull(&self->mControl.mPosition, 0x14);
    }
    if (time == 190) {
        gSnakeControl->mTurn.y = (self->mSnakeYaw + 0x800) & 0xFFF;
    }
    if (time == 190) {
        MerylSetMotion(self, 0x2A, 40);
    }
    if (time == 359 && MerylInitBlow(self, 0)) {
        CRY(self, 0x6C2, 0x744);
        if (MerylSnakeIsWeak()) {
            MerylTellEnd(self, 2);
        }
    }
    if (time > 190 && MOTION_ENDED(self)) {
        self->mEvent = kMerylStruck;
        self->mFlags &= ~kFlagPadIsOff;
        PadOn(0);
        MerylDo(self, MerylStands);
    } else {
        self->mControl.mTurn.y = self->mSnakeYaw;
    }
}

/* and with the foot. */
static void MerylStrikes2(Meryl* self, s32 time) {
    self->mMotionState |= 1;
    self->mMotionState |= 8;
    self->mBody.mFlags &= ~1;
    self->mViewLength = kViewLength;
    MerylTargetsOff(self);
    switch (time) {
    case 0:
        self->mFlags |= kFlagPadIsOff;
        PadOff(0);
        MerylSetMotion(self, 0x2A, 40);
        break;
    case 100:
        MerylSetMotion(self, 0x31, 40);
        break;
    case 126:
        CRY(self, 0x7C7, 0x74C);
        break;
    case 134:
        if (MerylInitBlow(self, 1)) {
            SoundPlayFull(&self->mControl.mPosition, 0x35);
            if (MerylSnakeIsWeak()) {
                MerylTellEnd(self, 2);
            }
        }
        break;
    }
    if (time > 100 && MOTION_ENDED(self)) {
        self->mEvent = kMerylStruck;
        self->mFlags &= ~kFlagPadIsOff;
        PadOn(0);
        MerylDo(self, MerylStands);
    } else {
        self->mControl.mTurn.y = self->mSnakeYaw;
    }
}

static void MerylGetsUp(Meryl* self, s32 time) {
    s32 motion;
#ifndef __MWERKS__
    motion = (s32)self;             /* as in MerylLies: a deadly hit's reactions set none, the register holds MerylUpdate's self */
#endif

    self->mMotion.x1c_ = 1;
    self->mBody.mFlags &= ~1;
    MerylTargetsOff(self);
    TargetClearFlagsCopy(self->mTargets, 0x100);
    if (time == 0) {
        fn_7F2F6FA4(4, &self->mBody, 0, 180, 16);
        self->mEvent = kMerylWasHit;
        switch (self->mReaction) {
        case kReactFalls:
            motion = 0x16;
            break;
        case kReactKnockedDown:
        case kReactStunned:
        case kReactBlast:
            motion = 0x14;
            break;
        case kReactDropped:
            self->mControl.mRotation.y += 0x800;
            self->mControl.mRotation.y &= 0xFFF;
            self->mControl.mTurn.y = self->mControl.mRotation.y;
        case kReactThrown:
        case 10:
        case kReactSinks:
        case kReactDroppedFront:
            motion = 0x15;
            break;
        }
        MerylSetMotion(self, motion, 40);
        if (self->mStrength <= 0) {
            self->mStrength = 100;
        }
        if (self->mStamina <= 0) {
            self->mStamina = 100;
        }
        self->mHits = 0x60000000;
        fn_7F22DA88(self->mMarks, self->mHits);
    }
    if (MOTION_ENDED(self)) {
        MerylDo(self, MerylStands);
        self->mEvent = kMerylRecovered;
    }
}

static void MerylStaysSafe(Meryl* self) {
    if (self->mSafeTime > 0) {
        self->mSafeTime--;
        TargetHide(self->mTargets);
        TargetHide(&self->mTouch);
        MerylForgetHits(self);
    } else {
        self->mSafeTime = 0;
    }
}

static void MerylMove(Meryl* self) {
    s32 time;
    MerylFunc func;

    self->x1300_ = self->x1304_ = 0;
    self->mViewLength = 0;
    self->mEvent = 0;
    self->mMotionState = 0;
    self->x13d8_ = 0;
    self->mMotion.x1c_ = 0;
    func = self->mMotion.mFunc;
    time = self->mMotion.mTime++;
    if (func == NULL) {
        func = self->mMotion.mFunc = MerylStands;
    }
    func(self, time);
    func = self->mMotion.mFunc2;
    if (func != NULL) {
        func(self, self->mMotion.mTime2++);
    }
    self->mControl.mHeight = self->mBody.mHeight;
    MerylStaysSafe(self);
    if (self->mMotion.mFall < 0 && self->mControl.mOnGround) {
        self->mMotion.mFall = 0;
    }
    self->mMotion.mFall -= 16;
    self->mControl.mStep.y = self->mMotion.mFall;
}

static void MerylStands(Meryl* self, s32 time) {
    Vec4 way;
    s32 goes;

    self->mMotionState = 1;
    MerylTargetsOn(self);
    TargetClearFlagsCopy(self->mTargets, 0x100);
    if (gSnakeStatus & 0x200) {
        MerylTouchOff(self);
    }
    self->mViewLength = kViewLength;
    if (time == 0) {
        MerylSetMotion(self, 0x25, 120);
    }
    if (MerylTakeHits(self)) {
        MerylClearSecond(self);
        return;
    }
    if (MerylDoCommand(self)) {
        MerylClearSecond(self);
        return;
    }
    if (self->mWantedYaw >= 0) {
        goes = 0;
        if (self->mFlags & kFlagStaggered) {        /* he ran into her: she waits until he is away */
            PSVECSubtract(&self->mStaggerAt, &self->mSnakeAt, &way);
            if (SqrtAbs(PSVECSquareMag(&way)) > 300.0f) {
                goes = 1;
            }
        } else {
            goes = 1;
        }
        if (goes && AngleBetween(self->mControl.mRotation.y, self->mWantedYaw) < 0x100) {
            self->mFlags &= ~kFlagStaggered;
            if (self->mSpeed & 1) {
                MerylSetMotion(self, 0x28, 40);
            } else {
                MerylSetMotion(self, 0x20, 40);
            }
            MerylDo(self, MerylWalks);
        } else {
            self->mControl.mTurn.y = self->mWantedYaw;
        }
    }
    self->mFacing = self->mControl.mRotation.y;
}

static void MerylListens(Meryl* self, s32 time) {
    s32 command;

    MerylTargetsOn(self);
    if (gSnakeStatus & 0x200) {
        MerylTouchOff(self);
    }
    self->mBody.mFlags &= ~1;
    self->mMotionState = 1;
    self->mViewLength = kViewLength;
    command = self->mCommand;
    if (time == 0) {
        MerylSetMotion(self, 0x22, 120);
    }
    if (MerylTakeHits(self)) {
        return;
    }
    if (!(command & kMerylListens)) {
        if (!MerylDoCommand(self)) {
            MerylDo(self, MerylStands);
        }
        return;
    }
    self->mControl.mTurn.y = self->mSnakeYaw;
    self->mFacing = self->mControl.mRotation.y;
}

static void MerylAims(Meryl* self, s32 time) {
    s32 command;

    MerylTargetsOn(self);
    if (gSnakeStatus & 0x200) {
        MerylTouchOff(self);
    }
    self->mBody.mFlags &= ~1;
    self->mMotionState = 1;
    self->mViewLength = kViewLength;
    command = self->mCommand;
    if (time == 0) {
        MerylSetMotion(self, 0x23, 40);
    }
    if (MerylTakeHits(self)) {
        return;
    }
    if (!(command & kMerylAims)) {
        if (!MerylDoCommand(self)) {
            MerylDo(self, MerylStands);
        }
        return;
    }
    self->mControl.mTurn.y = self->mSnakeYaw;
    self->mFacing = self->mControl.mRotation.y;
}

static void MerylStandsAngry(Meryl* self, s32 time) {
    s32 command;

    MerylTargetsOn(self);
    if (gSnakeStatus & 0x200) {
        MerylTouchOff(self);
    }
    self->mBody.mFlags &= ~1;
    self->mMotionState = 1;
    self->mViewLength = kViewLength;
    command = self->mCommand;
    if (time == 0) {
        MerylSetMotion(self, 0x24, 40);
    }
    if (MerylTakeHits(self)) {
        return;
    }
    if (!(command & kMerylStands)) {
        if (!MerylDoCommand(self)) {
            MerylDo(self, MerylStands);
        }
        return;
    }
    self->mControl.mTurn.y = self->mSnakeYaw;
    self->mFacing = self->mControl.mRotation.y;
}

static void MerylIdles(Meryl* self, s32 time) {
    s32 command;

    MerylTargetsOn(self);
    if (gSnakeStatus & 0x200) {
        MerylTouchOff(self);
    }
    self->mBody.mFlags &= ~1;
    self->mMotionState = 1;
    self->mViewLength = kViewLength;
    command = self->mCommand;
    if (time == 0) {
        MerylSetMotion(self, 0x27, 40);
    }
    if (MerylTakeHits(self)) {
        return;
    }
    if (!(command & kMerylIdles)) {
        if (!MerylDoCommand(self)) {
            MerylDo(self, MerylStands);
        }
        return;
    }
    self->mControl.mTurn.y = self->mSnakeYaw;
    self->mFacing = self->mControl.mRotation.y;
}

static void MerylPlaysScene(Meryl* self, s32 time) {
    MerylTargetsOn(self);
    if (gSnakeStatus & 0x200) {
        MerylTouchOff(self);
    }
    self->mBody.mFlags &= ~1;
    self->mMotionState = 1;
    self->mViewLength = kViewLength;
    if (time == 0) {
        MerylSetMotion(self, 0x27, 40);
    }
    if (MerylTakeHits(self) || MerylDoCommand(self)) {
        return;
    }
    if (MOTION_ENDED(self)) {
        MerylDo(self, MerylStands);
        return;
    }
    self->mControl.mTurn.y = self->mSnakeYaw;
    self->mFacing = self->mControl.mRotation.y;
}

/* She points her gun at him, */
static void MerylWaits(Meryl* self, s32 time) {
    s32 command;

    self->mMotionState = 1;
    MerylTargetsOn(self);
    if (gSnakeStatus & 0x200) {
        MerylTouchOff(self);
    }
    self->mBody.mFlags &= ~1;
    self->mViewLength = kViewLength;
    command = self->mCommand;
    if (time == 0 && (command & kMerylWaits)) {
        MerylSetMotion(self, 0x25, 120);
    }
    MerylTurnWaist(self);
    if (MerylTakeHits(self)) {
        return;
    }
    if (!(command & kMerylWaits)) {
        MerylDo(self, MerylStands);
        return;
    }
    if (command & kMerylShoots) {
        MerylDo(self, MerylShoots);
        return;
    }
    self->mControl.mTurn.y = MerylYawToSnake(self);
    self->mFacing = self->mControl.mRotation.y + self->mWaist.y;
}

/* the waist is enough as long as he isn't too far to the side */
static s32 MerylYawToSnake(Meryl* self) {
    s32 way = AngleWay(self->mControl.mRotation.y, self->mSnakeYaw);

    if (way < 0x300 && way > -0x300) {
        return self->mControl.mTurn.y;
    }
    return self->mSnakeYaw;
}

/* and shoots. */
static void MerylShoots(Meryl* self, s32 time) {
    self->mMotionState = 1;
    self->mBody.mFlags &= ~1;
    MerylTargetsOn(self);
    self->mViewLength = kViewLength;
    if (time == 0) {
        MerylSetMotion(self, 0x1F, 0);
        MerylFire(self);
    }
    self->mControl.mTurn.y = self->mSnakeYaw;
    if (MerylTakeHits(self)) {
        return;
    }
    MerylDo(self, MerylWaits);
}

static Vec4 sMuzzle = {5.0f, -500.0f, 80.0f, 0.0f};

static void MerylFire(Meryl* self) {
    Matrix muzzle;
    Matrix* hand = &self->mBody.mObject->mParts[6].mMatrix;

    TransformSet(hand);
    TransformMove(&sMuzzle);
    TransformGet(&muzzle);
    fn_7F27727C(&muzzle, 0x523, 2, 25, 5, 20000, 1000, 3);
    fn_7F26E52C(hand, &self->mBody, &self->mControl.mPosition);
}

static void MerylFlinches(Meryl* self, s32 time) {
    self->mMotion.x1c_ = 1;
    self->mViewLength = kViewLength;
    if (self->mFlags & kFlagHelpless) {
        MerylTargetsOff(self);
    } else {
        MerylTargetsOn(self);
    }
    self->mBody.mFlags |= 1;
    self->mControl.mStep.z = self->mControl.mStep.x = 0.0f;
    if (!(self->mFlags & kFlagHelpless) && MerylTakeHits(self)) {
        self->mBody.mFlags &= ~1;
        return;
    }
    if (time == 0) {
        self->mEvent = kMerylWasHit;
        SoundPlayAt(0x34, &self->mControl.mPosition, 1);
        CRY(self, 0x7C2, 0x752);
        switch ((s64)self->x1010_) {
        case HIT_STOPS:
            self->mFlags |= 8;
            MerylSetMotion(self, 0x2C, 40);
            break;
        case HIT_BLOW:
            MerylMotionNow(self, 4, 40, kAllBones);
            break;
        default:
            switch (self->mHitTarget) {
            case 1:
            case 4:
            case 9:
            case 10:
            case 11:
            case 12:
                MerylMotionNow(self, 0, 40, kAllBones);
                break;
            default:
                MerylMotionNow(self, 4, 40, kAllBones);
                break;
            }
            break;
        }
    }
    if (MOTION_ENDED(self)) {
        self->mBody.mFlags &= ~1;
        self->mEvent = kMerylRecovered;
        self->mFlags &= ~kFlagHelpless;
        MerylDo(self, MerylStands);
    }
}

/* One motion alone; its layer gets the flag 0x80000000. */
static void MerylMotionNow(Meryl* self, s32 motion, s32 frames, s32 bones) {
    s32 i;

    for (i = 0; i <= 2; i++) {
        fn_7F110AA0(self->mBody.mMotion, i);
    }
    self->mMotion.mNumber = motion;
    fn_7F042C94(&self->mBody, 0, motion, 0, bones, frames);
    self->mBody.mMotion->mLayers->mFlags |= 0x80000000;
}

static void MerylIsKnockedDown(Meryl* self, s32 time) {
    MerylTargetsOff(self);
    SHAKE_NEAR_GROUND(self, &self->mControl);
    if (time == 0) {
        self->mEvent = kMerylWasHit;
        CRY(self, 0x7C2, 0x752);
        self->mReaction = kReactKnockedDown;
        MerylMotionNow(self, 1, 40, kAllBones);
    }
    if (time == 88) {
        SoundPlayAt(0x33, &self->mControl.mPosition, 1);
    }
    if (MOTION_ENDED(self)) {
        if (self->mStrength <= 0 || self->mStamina <= 0) {
            MerylDo(self, MerylLies);
        } else if (self->mDamage.mLife <= 0) {
            MerylDo(self, MerylIsDead);
        } else {
            MerylDo(self, MerylGetsUp);
        }
    }
}

static void MerylShakes(Meryl* self, s32 flags) {
    self->mShakeFlags |= flags;
}

static void MerylFalls(Meryl* self, s32 time) {
    s32 word = 15;
    Control* control = &self->mControl;

    self->mMotion.x1c_ = 1;
    MerylTargetsOff(self);
    self->mFlags &= ~kFlagHelpless;
    SHAKE_NEAR_GROUND(self, control);
    if (time == 0) {
        self->mEvent = kMerylWasHit;
        switch (self->mReaction) {
        case kReactFalls:
            SoundPlayFull(&control->mPosition, 0x6BF);
            MerylSetMotion(self, 0xD, 40);
            word = 15;
            break;
        case kReactStunned:
            SoundPlayFull(&control->mPosition, self->mScene == 0 ? 0x752 : 0x7C2);
            MerylSetMotion(self, 0x17, 40);
            word = 15;
            break;
        case kReactShot:
            MerylSetMotion(self, 0xD, 40);
            word = 15;
            break;
        case kReactBlast:
            SoundPlayFull(&control->mPosition, self->mScene == 0 ? 0x752 : 0x7C2);
            MerylSetMotion(self, 1, 40);
            word = 15;
            break;
        case kReactShotHead:
            MerylSetMotion(self, 0x10, 40);
            word = 15;
            break;
        }
        if (fn_80051BB0(self->mVoice, 0, 0)) {
            fn_80050B54(self->mVoice, 0);
            self->mVoice = 0;
        }
    }
    switch (self->mReaction) {              /* her knees and her body meet the ground */
    case kReactStunned:
        if (time == 102) {
            SoundPlayAt(0x51, &self->mControl.mPosition, 1);
        }
        if (time == 157) {
            SoundPlayAt(0x33, &self->mControl.mPosition, 1);
        }
        break;
    case kReactShotHead:
        if (time == 53) {
            SoundPlayAt(0x51, &self->mControl.mPosition, 1);
        }
        if (time == 100) {
            SoundPlayAt(0x33, &self->mControl.mPosition, 1);
        }
        break;
    case kReactBlast:
        if (time == 78) {
            SoundPlayAt(0x33, &self->mControl.mPosition, 1);
        }
        break;
    case kReactShot:
    case kReactFalls:
        if (time == 88) {
            SoundPlayAt(0x33, &self->mControl.mPosition, 1);
        }
        break;
    }
    if (time == 4 && self->mDamage.mLife <= 0) {
        self->mFlags |= kFlagPadIsOff;
        PadOff(0);
        if (!fn_80051BB0(self->mVoice, 0, 0)) {         /* her last words */
            StreamPlayVoice(self->mTexts[word], 0, 16);
            self->mVoice = fn_800501FC(self->mVoices[word] & 0xFFFF, 100, &self->mControl.mPosition, 0, 0, 0, 34, 0, 0, 32);
        }
    }
    self->mControl.mStep = lbl_7F493220;
    if (MOTION_ENDED(self)) {
        self->mMotion.x1c_ = 0;
        self->mDamage.x00_ = lbl_7F493220;
        if (self->mDamage.mLife <= 0) {
            MerylDo(self, MerylIsDead);
        } else {
            MerylDo(self, MerylLies);
        }
    }
}

/* The mission is over as soon as she has said her last words, or after 20 seconds. */
static void MerylIsDead(Meryl* self, s32 time) {
    MerylTargetsOff(self);
    MerylShakes(self, kShakes1);
    if (time == 0) {
        self->mHits = 0x60000000;
        fn_7F22DA88(self->mMarks, self->mHits);
        switch (self->mReaction) {
        case kReactShot:
            MerylSetMotion(self, 0xE, 40);
            break;
        case kReactKnockedDown:
            MerylSetMotion(self, 3, 40);
            break;
        case kReactSinksDead:
            MerylSetMotion(self, 0x1C, 40);
            break;
        case kReactShotHead:
            MerylSetMotion(self, 0x11, 40);
            break;
        case kReactThrown:
        case kReactKilledLying:
            break;
        }
        if (self->mFlags & kFlagBleeds) {
            fn_7F0DCF70(&self->mBody, 3000, 0, self->mControl.mMapBit, 500.0f);
            self->mFlags &= ~kFlagBleeds;
        }
        self->mBody.mMotion->mLayers->mFlags |= 2;
        fn_7F024060(&self->mControl, 0);
    }
    if (time > 20 && !fn_80051BB0(self->mVoice, 0, 0) && self->mReaction != kReactDead) {
        self->mReaction = kReactDead;
        MerylTellEnd(self, 1);
        gPlayStopWait = 30;
    }
    if (time == 1200) {
        MerylTellEnd(self, 1);
        gPlayStopWait = 30;
    }
}

/* Snake ran into her. */
static void MerylStaggers(Meryl* self, s32 time) {
    s32 yaw, away, motion;
    Control* control = &self->mControl;

    self->mReaction = kReactStaggers;
    if (self->x1004_ != 0) {
        self->mEvent = kMerylWasHit;
    }
    MerylTargetsOn(self);
    MerylTouchOff(self);
    self->mBody.mFlags &= ~1;
    if (time == 0) {
        yaw = fn_7F17427C(&self->mControl.mPosition, &self->mTouch.x80_);
        away = AngleBetween(control->mTurn.y, yaw);
        motion = 0x3E;
        if (away > 0x400) {
            motion = 0x3F;
        }
        self->mStaggerAt = self->mSnakeAt;
        self->mFlags |= kFlagStaggered;
        SoundPlayAt(0x74C, &control->mPosition, 1);
        MerylMotionNow(self, motion, 40, kAllBones);
    }
    if (MerylTakeHits(self)) {
        self->mFlags &= ~kFlagStaggered;
        return;
    }
    if (MOTION_ENDED(self)) {
        if (self->x1004_ != 0) {
            self->mEvent = kMerylRecovered;
            self->mFlags &= ~kFlagStaggered;
        }
        MerylDo(self, MerylStands);
    }
}

/* How she lies, for the one who takes hold of her; -1: she isn't there. */
s32 MerylHowSheLies(void) {
    Meryl* self = MerylGet();

    if (self != NULL) {
        return self->mLies;
    }
    return -1;
}

static void MerylLies(Meryl* self, s32 time) {
    s32 motion;

#ifndef __MWERKS__
    motion = (s32)self;             /* a deadly hit's reactions set none, but MerylHitFunc may have given her a point of life since: the
                                     * game's register then still holds MerylMove's self */
#endif
    self->mControl.mStep = lbl_7F493220;
    MerylShakes(self, kShakes1);
    if (self->mStrength <= 0 || self->mStamina <= 0) {
        MerylTargetsOn(self);
        MerylTouchOff(self);
        fn_7F0B1F08(self->mTargets, 0x102);
        TargetClearFlagsCopy(self->mTargets, kTargetOff);
    } else {
        MerylTargetsOff(self);
        TargetClearFlagsCopy(self->mTargets, 0x100);
    }
    fn_7F129620(&self->mControl.mPosition);
    if (time == 0) {
        self->mEvent = kMerylWasHit;
        if (!(self->mFlags & kFlagLiesAlready)) {
            switch (self->mReaction) {
            case kReactFalls:
                motion = 0xE;
                self->mHeld.mFlags = 2;
                self->mLies = 1;
                break;
            case kReactKnockedDown:
            case kReactStunned:
            case kReactBlast:
                self->mHeld.mFlags = 2;
                motion = 2;
                self->mLies = 0;
                break;
            case kReactThrown:
            case 10:
            case kReactSinks:
                motion = 0x1C;
                self->mHeld.mFlags = 2;
                self->mLies = 2;
                break;
            }
            MerylSetMotion(self, motion, 240);
        } else {
            self->mFlags &= ~kFlagLiesAlready;
        }
        if (self->mDamage.mLife > 0 && (self->mHits != 0x20000006 || self->mStamina > 0)) {
            if (self->mStamina <= 0) {
                self->mHits = 0x20000006;
                fn_7F22DA88(self->mMarks, self->mHits);
            } else if (self->mStrength <= 0) {
                self->mHits = 0x20000005;
                fn_7F22DA88(self->mMarks, self->mHits);
            }
        }
    }
    if (MerylIsTakenNow(self)) {
        return;
    }
    if (MerylTakeHitsLying(self)) {
        return;
    }
    if (self->mDamage.mLife <= 0) {
        MerylDo(self, MerylIsDead);
    } else if (self->mStrength > 0 && self->mStamina > 0 && time >= 30) {
        MerylDo(self, MerylGetsUp);
    } else if (time >= 300) {
        MerylDo(self, MerylGetsUp);
    }
}

/* Snake takes her by the arms or legs, to drag her: */
static void MerylIsTaken(Meryl* self, s32 time) {
    Control* control = &self->mControl;
    Vec4 way;
    s32 motion;
    s32 turns;

    MerylTargetsOff(self);
    fn_7F0B1F08(self->mTargets, 0x102);
    TargetClearFlagsCopy(self->mTargets, kTargetOff);
    if (self->mHeld.mFlags & kHeldFront) {
        MerylShakes(self, kShakes2);
    } else {
        MerylShakes(self, kShakes3);
    }
    if (time == 0) {
        turns = 0;
        PSVEC4Subtract(&self->mHeld.mHolder->mControl->mPosition, &control->mPosition, &way);
        fn_7F174188(&way);
        switch (self->mLies) {
        case 0:
            if (self->mHeld.mFlags & kHeldFront) {
                motion = 0x34;
                turns = 1;
            } else {
                motion = 0x3A;
            }
            break;
        case 1:
            if (self->mHeld.mFlags & kHeldFront) {
                motion = 0x35;
            } else {
                motion = 0x3B;
                turns = 1;
            }
            break;
        case 2:
            if (self->mHeld.mFlags & kHeldFront) {
                motion = 0x36;
            } else {
                motion = 0x3C;
                turns = 1;
            }
            break;
        }
        if (turns) {
            control->mRotation.y += 0x800;
            control->mRotation.y &= 0xFFF;
        }
        MerylMotionNow(self, motion, 0, kAllBones);
        control->mTurn.x = 0;
    }
    if (MerylIsLetGoNow(self)) {
        return;
    }
    if (time < 16) {
        if (MerylMoveToHands(self, 16 - time)) {
            return;
        }
    } else {
        s32 frames = fn_7F1738EC(self->mBody.mMotion->mLayers);

        if (MerylStayInHands(self, frames)) {
            return;
        }
    }
    if (time < 16) {
        self->mFlags |= kFlagIsMoved;
    }
    if (MOTION_ENDED(self)) {
        MerylDo(self, MerylIsDragged);
    }
}

/* walks backwards with her, */
static void MerylIsDragged(Meryl* self, s32 time) {
    MerylTargetsOff(self);
    fn_7F0B1F08(self->mTargets, 0x102);
    TargetClearFlagsCopy(self->mTargets, kTargetOff);
    if (self->mHeld.mFlags & kHeldFront) {
        MerylShakes(self, kShakes2);
    } else {
        MerylShakes(self, kShakes3);
    }
    if (time == 0) {
        MerylMotionNow(self, (self->mHeld.mFlags & kHeldFront) ? 0x33 : 0x39, 40, kAllBones);
    }
    if (MerylStayInHands(self, 0)) {
        return;
    }
    self->mFlags |= kFlagIsMoved;
    if (time > 300 || (self->mHeld.mFlags & kHeldPulled) || (self->mHeld.mFlags & kHeldEnds)) {
        self->mBody.mFlags &= ~1;
        MerylDo(self, MerylIsDropped);
    }
}

/* and drops her. */
static void MerylIsDropped(Meryl* self, s32 time) {
    Control* control = &self->mControl;
    s32 motion;

    MerylTargetsOff(self);
    TargetClearFlagsCopy(self->mTargets, 0x100);
    SHAKE_NEAR_GROUND(self, control);
    if (time == 0) {
        if (self->mHeld.mHolder != NULL) {
            self->mHeld.mHolder->mFlags |= 1;
            self->mHeld.mHolder = NULL;
        }
        self->mHeld.mFlags &= ~kHeldEnds;
        if (self->mHeld.mFlags & kHeldFront) {
            motion = 0x32;
            self->mReaction = kReactDroppedFront;
        } else {
            motion = 0x38;
            self->mReaction = kReactDropped;
        }
        if (self->mTag.mNumber >= 0 && self->mTag.mPocket.mCount == 0) {
            fn_7F14B02C(&self->mTag.mPocket, &self->mControl.mPosition, 0, self->mTag.mNumber, 1.0f);
            self->mTag.mIsShown = -1;
        }
        MerylMotionNow(self, motion, 40, kAllBones);
    }
    if (control->mPosition.y - control->mGround < 500.0f) {
        ControlLieOnSlope(control);
    }
    if (MOTION_ENDED(self)) {
        if (self->mStrength <= 0) {
            self->mStrength = 100;
        }
        if (self->mStamina <= 0) {
            self->mStamina = 100;
        }
        MerylDo(self, MerylGetsUp);
    }
}

static s32 MerylIsTakenNow(Meryl* self) {
    if (self->mHeld.mHolder != NULL) {
        self->mTargets[0].mHit = 0;
        self->mTargets[0].mKind = 0;
        MerylDo(self, MerylIsTaken);
        return 1;
    }
    return 0;
}

/* The same as MerylTakeHits while she lies. */
static s32 MerylTakeHitsLying(Meryl* self) {
    Target* target;
    s32 i, part;
    s32 isHurt = 0;

    if (gGameStatus & 0x78000040) {
        MerylForgetHits(self);
    } else {
        for (i = kFigureTargets - 1; i >= 0; i--) {
            target = &self->mTargets[i];
            if (!(target->mHit & 1)) {
                continue;
            }
            target->mDamage->x00_ = lbl_7F493220;
            self->mHitTarget = i;
            if (target->mDamage->mLife <= 0) {
                if (target->mKind & HIT_WOUNDS) {
                    ActorLink(self, fn_7F1E50F0(&target->mMatrix, &target->x80_, &target->mDamage->x00_, 0, 0));
                    fn_7F20AD2C(&self->mBody.mObject->mParts[11].mMatrix, &self->mBody.mObject->mParts[11].mMatrix.mRow[3],
                                &target->mDamage->x00_, 0);
                    self->mFlags |= kFlagBleeds;
                }
                gPlayStopWait = 600;
                self->mReaction = kReactKilledLying;
                MerylDo(self, MerylIsDead);
                continue;
            }
            if (target->mKind & HIT_SLEEP) {
                part = fn_7F0B2170(i);
                fn_7F12BFFC(&self->mBody, part, &target->x80_);
                MerylShakes(self, kShakesPart);
                self->mStamina = 0;
                self->mFlags |= kFlagLiesAlready;
                MerylDo(self, MerylLies);
                self->x1010_ = 2;
            } else if (target->mKind & HIT_WOUNDS) {
                fn_7F3A1F28(self->x10bc_, i, target->mKind, target, &self->mHitAt);
                ActorLink(self, fn_7F1E50F0(&target->mMatrix, &target->x80_, &target->mDamage->x00_, 0, 0));
                if (i == 3 || i == 2) {
                    target->mDamage->mLife = 0;
                } else {
                    self->x1010_ = (target->mKind & HIT_BLAST) ? HIT_BLAST : HIT_BULLET;
                    MerylShakes(self, kShakesPart);
                }
                if (target->mDamage->mLife <= 0) {
                    gPlayStopWait = 600;
                    target->mDamage->mLife = 0;
                    self->mReaction = kReactKilledLying;
                    self->mFlags |= kFlagBleeds;
                    MerylDo(self, MerylIsDead);
                }
            }
            MerylTargetsOff(self);
            self->mSpeed = 2;
            isHurt = 1;
            target->mHit = 0;
            target->mKind = 0;
            self->x1004_++;
            break;
        }
    }
    if (isHurt) {
        MerylForgetHits(self);
    }
    return isHurt;
}

static s32 MerylIsLetGoNow(Meryl* self) {
    if (self->mHeld.mFlags & kHeldEnds) {
        self->mHeld.mHolder = NULL;
        self->mHeld.mFlags &= ~kHeldEnds;
        MerylDo(self, MerylIsDropped);
        return 1;
    }
    return 0;
}

static void MerylSlipsAway(Meryl* self) {
    self->mControl.mStep = lbl_7F493220;
    if (self->mHeld.mHolder != NULL) {
        self->mHeld.mHolder->mFlags |= 1;
        self->mHeld.mHolder = NULL;
        self->mHeld.mFlags &= ~kHeldEnds;
    }
    MerylDo(self, MerylIsDropped);
}

/* She turns with the one who drags her. */
#define TURN_WITH_HOLDER(self, control, frames)                             \
    if ((frames) >= 0) {                                                    \
        switch ((self)->mMotion.mNumber) {                                  \
        case 0x39:                                                          \
        case 0x3A:                                                          \
        case 0x3B:                                                          \
        case 0x3C:                                                          \
            (control)->mTurn.y = (self)->mHeld.mHolder->mControl->mTurn.y;  \
            break;                                                          \
        case 0x33:                                                          \
        case 0x34:                                                          \
        case 0x35:                                                          \
        case 0x36:                                                          \
            (control)->mTurn.y = (self)->mHeld.mHolder->mControl->mTurn.y;  \
            break;                                                          \
        }                                                                   \
    }

/* She is moved to where the hands of the one who drags her are, in so many frames. 1: she can't get there */
static s32 MerylMoveToHands(Meryl* self, s32 frames) {
    Control* control = &self->mControl;
    Vec4 to;
    Vec4 at;

    self->mBody.mFlags |= 1;
    MerylTakenPlace(self, &to);
    TURN_WITH_HOLDER(self, control, frames);
    at.x = EaseFIn(control->mPosition.x, to.x, frames);
    at.z = EaseFIn(control->mPosition.z, to.z, frames);
    control->mStep.x += at.x - control->mPosition.x;
    control->mStep.z += at.z - control->mPosition.z;
    control->mTurn.x = fn_7F173600(&control->mPosition, &control->mRotation, control->mMap, 0xF, control->xb4_, 1000.0f);
    if (control->mFlags & 2) {
        at.y = EaseFIn(control->mPosition.y, to.y, frames);
        if (fn_7F10B744(control->mMap, &at, &control->mPosition, 0xF, 0x20, 0x20)) {
            MerylSlipsAway(self);
            return 1;
        }
        control->mPosition.y = at.y;
    }
    return 0;
}

/* Puts the point before the wall that is between it and the one who holds her. */
#define KEEP_OFF_WALLS(self, at, to)                                                    \
    if (fn_7F10B744((self)->mControl.mMap, at, to, 0xF, 0x20, 0x20)) {                  \
        f32 length;                                                                     \
                                                                                        \
        fn_7F10B7A4(&way);                                                              \
        length = VecLength(&way) - 8.0f;                                                \
        if (length <= 0.0f) {                                                           \
            length = 0.0f;                                                              \
        }                                                                               \
        VecSetLength(&way, &way, 1.0f, length);                                         \
        PSVEC4Add(at, &way, to);                                                        \
    }

/* The second: by the legs (a guess). */
static Vec4 sTakenPlaces[2] = {{0.0f, -397.377f, 1005.781f, 0.0f}, {0.0f, -397.376f, 1007.687f, 0.0f}};

static void MerylTakenPlace(Meryl* self, Vec4* to) {
    Vec4 at;
    Vec4 way;
    Vec4* offset;
    Control* control = self->mHeld.mHolder->mControl;

    at = control->mPosition;
    TransformMake(&at, &control->mRotation);
    offset = &sTakenPlaces[0];
    if (self->mHeld.mFlags & kHeldFront) {
        offset = &sTakenPlaces[1];
    }
    TransformPoints(offset, to, 1);
    KEEP_OFF_WALLS(self, &at, to);
}

/* She goes along with them. */
static s32 MerylStayInHands(Meryl* self, s32 frames) {
    Control* control = &self->mControl;
    Control* holder;
    s32 found;
    f32 up;
    Vec4 to;
    Vec4 at;

    self->mBody.mFlags |= 1;
    MerylDraggedPlace(self, &to);
    TURN_WITH_HOLDER(self, control, frames);
    if (frames < 0) {
        frames = 0;
    }
    at.x = EaseFIn(control->mPosition.x, to.x, frames);
    at.z = EaseFIn(control->mPosition.z, to.z, frames);
    control->mStep.x += at.x - control->mPosition.x;
    control->mStep.z += at.z - control->mPosition.z;
    if (control->mFlags & 2) {
        holder = self->mHeld.mHolder->mControl;
        up = fn_7F1736F0(&control->mPosition, control->mMap, control->xc0_, control->xb4_) - holder->mGround;
        if (!(up > 0.0f)) {
            control->mRotation.x = EaseFIn(control->mRotation.x, 0.0f, frames);
        }
        at.y = EaseFIn(control->mPosition.y, to.y, frames);
        if (fn_7F10B744(control->mMap, &at, &control->mPosition, 0xF, 0x20, 0x20)) {
            MerylSlipsAway(self);
            return 1;
        }
        control->mPosition.y = at.y;
        found = fn_7F106A30(control->mMap, &control->mPosition, control->xc0_, control->xb4_);
        if (found) {
            fn_7F106FC0(&control->mGround);
        }
        if (!(found & 1)) {
            control->mGround = -1000000.0f;
        }
        if (!(found & 2)) {
            control->mAbove = 1000000.0f;
        }
    }
    return 0;
}

static Vec4 sDraggedPlaces[2] = {{0.0f, -496.919f, 422.438f, 0.0f}, {0.0f, -97.929f, 291.057f, 0.0f}};

static void MerylDraggedPlace(Meryl* self, Vec4* to) {
    Vec4 at;
    Vec4 way;
    Vec4* offset;
    Control* control = self->mHeld.mHolder->mControl;

    at = control->mPosition;
    TransformMake(&at, &control->mRotation);
    offset = &sDraggedPlaces[0];
    if (self->mHeld.mFlags & kHeldFront) {
        offset = &sDraggedPlaces[1];
    }
    TransformPoints(offset, to, 1);
    KEEP_OFF_WALLS(self, &at, to);
}

/* Snake has her by the neck and chokes her, */
static void MerylIsChoked(Meryl* self, s32 time) {
    s32 sound;

    self->mReaction = kReactHeld;
    MerylTargetsTouchOnly(self);
    MerylTouchOff(self);
    if (time == 0) {
        self->mEvent = kMerylWasHit;
        self->x1008_ = 0;
        MerylMotionNow(self, 0xB, 40, kAllBones);
        sound = self->mScene == 0 ? 0x74D : 0x7C4;
        if (fn_800516D4(sound, sound, 12, 0, 0, 3)) {
            fn_800516D4(sound, sound, 2, 20, 0, 3);
        }
        SoundPlayFull(&self->mControl.mPosition, sound);
    }
    MerylStayInArms(self);
    if (MerylFollowHold(self)) {
        return;
    }
    if (MerylPulledNow(self)) {
        return;
    }
    if (MOTION_ENDED(self)) {
        MerylDo(self, MerylIsHeld);
        return;
    }
    if (self->mDamage.mLife <= 0) {
        if (gPlayStopWait == 0 && gState->mLife > 0) {
            MerylTellEnd(self, 1);
            gPlayStopWait = 30;
        }
        MerylTargetsOff(self);
        MerylDo(self, MerylFalls);
    }
    self->x1008_++;
}

/* walks with her, */
static void MerylIsPulled(Meryl* self, s32 time) {
    self->mReaction = kReactHeld;
    MerylTargetsTouchOnly(self);
    MerylTouchOff(self);
    if (time == 0) {
        MerylMotionNow(self, 0xC, 40, kAllBones);
    }
    if (self->x1008_ == 300 && self->mHeld.mHolder != NULL) {
        self->mHeld.mHolder->mFlags |= 1;
    }
    MerylStayInArms(self);
    if (!(self->mHeld.mFlags & kHeldPulled)) {
        MerylDo(self, MerylIsHeld);
        return;
    }
    if (MerylFollowHold(self)) {
        return;
    }
    if (self->x1008_ > 180 && self->mStrength > 0 && self->mStamina > 0) {
        MerylDo(self, MerylStruggles);
        return;
    }
    self->x1008_++;
}

/* only holds her, */
static void MerylIsHeld(Meryl* self, s32 time) {
    self->mReaction = kReactHeld;
    MerylTargetsTouchOnly(self);
    MerylTouchOff(self);
    if (time == 0) {
        MerylMotionNow(self, 9, 40, kAllBones);
    }
    MerylStayInArms(self);
    if (MerylFollowHold(self)) {
        return;
    }
    if (MerylPulledNow(self)) {
        return;
    }
    if (self->x1008_ > 180 && self->mStrength > 0 && self->mStamina > 0) {
        MerylDo(self, MerylStruggles);
        return;
    }
    self->x1008_++;
}

/* until she struggles free. */
static void MerylStruggles(Meryl* self, s32 time) {
    self->mReaction = kReactHeld;
    MerylTargetsTouchOnly(self);
    MerylTouchOff(self);
    if (time == 0) {
        MerylMotionNow(self, 7, 40, kAllBones);
    }
    MerylStayInArms(self);
    if (MerylFollowHold(self)) {
        return;
    }
    if (time >= 120) {
        if (self->mHeld.mHolder != NULL) {
            FREE_FROM(self->mHeld.mHolder, 0x20001);
            self->mHeld.mHolder = NULL;
        }
        self->mHeld.mFlags = 0;
        MerylDo(self, MerylGotFree);
    }
}

static void MerylGotFree(Meryl* self, s32 time) {
    self->mReaction = kReactHeld;
    MerylTargetsOff(self);
    if (time == 0) {
        self->mEvent = kMerylWasHit;
        MerylMotionNow(self, 8, 40, kAllBones);
        if (self->mHeld.mFlags & kHeldEnds) {
            if (self->mHeld.mHolder != NULL) {
                FREE_FROM(self->mHeld.mHolder, 1);
                self->mHeld.mHolder = NULL;
            }
            self->mHeld.mFlags = 0;
        }
    }
    if (MOTION_ENDED(self)) {
        self->mEvent = kMerylRecovered;
        self->x1008_ = 0;
        MerylDo(self, MerylStands);
    }
}

static void MerylIsLetGo(Meryl* self, s32 time) {
    self->mReaction = kReactLetGo;
    MerylTargetsTouchOnly(self);
    MerylTouchOff(self);
    if (time == 0) {
        self->mEvent = kMerylWasHit;
        MerylMotionNow(self, 6, 40, kAllBones);
    }
    if (MerylFollowHold(self)) {
        return;
    }
    if (MOTION_ENDED(self)) {
        self->mEvent = kMerylRecovered;
        self->x1008_ = 0;
        MerylDo(self, MerylStands);
    }
}

/* She was choked until she is out, or dead. */
static void MerylSinksDown(Meryl* self, s32 time) {
    s32 motion;

    SHAKE_NEAR_GROUND(self, &self->mControl);
    MerylTargetsOff(self);
    if (time == 0) {
        if (self->mDamage.mLife <= 0) {
            motion = 0xA;
            SoundPlayAt(0x118, &self->mControl.mPosition, 1);
            self->mReaction = kReactSinksDead;
        } else {
            self->mReaction = kReactSinks;
            motion = 5;
        }
        self->x1008_ = 0;
        if (self->mHeld.mHolder != NULL) {
            self->mHeld.mHolder->mFlags |= 0x20001;
            self->mHeld.mHolder = NULL;
        }
        self->mHeld.mFlags = 0;
        MerylSetMotion(self, motion, 40);
    }
    if (MOTION_ENDED(self)) {
        if (self->mDamage.mLife <= 0) {
            MerylDo(self, MerylIsDead);
        } else {
            MerylDo(self, MerylLies);
        }
    }
}

static Vec4 sHeldAt = {15.248f, -13.834f, 262.5f, 0.0f};

/* She goes along with the one who holds her, but not through walls. */
static void MerylStayInArms(Meryl* self) {
    Vec4 way;
    Vec4 to;
    Vec4 at;
    Control* control = self->mHeld.mHolder->mControl;

    at = control->mPosition;
    TransformMake(&at, &control->mRotation);
    TransformPoints(&sHeldAt, &to, 1);
    at.y = control->x38_[1] + control->x38_[0];
    KEEP_OFF_WALLS(self, &at, &to);
    self->mControl.mTurn.y = self->mHeld.mHolder->mControl->mRotation.y;
    self->mControl.mStep.x += to.x - self->mControl.mPosition.x;
    self->mControl.mStep.z += to.z - self->mControl.mPosition.z;
    self->mControl.mPosition.y = EaseFIn(self->mControl.mPosition.y, to.y, 0);
    self->mFlags |= kFlagIsMoved;
}

/* Snake does something else with her than before: 1. */
static s32 MerylFollowHold(Meryl* self) {
    if (self->mHeld.mFlags & 0x1000) {              /* chokes her again */
        self->mStrength -= 11;
        self->mHeld.mFlags &= ~0x1000;
        MerylDo(self, MerylIsChoked);
        return 1;
    }
    if (self->mHeld.mFlags & kHeldEnds) {
        if (self->mHeld.mHolder != NULL) {
            self->mHeld.mHolder->mFlags |= 1;
            self->mHeld.mHolder = NULL;
        }
        self->mHeld.mFlags = 0;
        MerylTargetsOff(self);
        if (self->mStrength > 0) {
            MerylDo(self, MerylIsLetGo);
        } else {
            MerylDo(self, MerylSinksDown);
        }
        return 1;
    }
    if (self->mHeld.mFlags & kHeldThrown) {         /* breaks her neck */
        if (self->mHeld.mHolder != NULL) {
            self->mHeld.mHolder->mFlags |= 1;
            self->mHeld.mHolder = NULL;
        }
        self->mHeld.mFlags = 0;
        MerylTargetsOff(self);
        self->mDamage.mLife = 0;
        gPlayStopWait = 0xFFFF;
        MerylDo(self, MerylSinksDown);
        return 1;
    }
    if (self->mHeld.mFlags & 0x8000) {              /* throws her */
        self->mStrength -= 34;
        self->mDamage.mLife -= 17;
        if (self->mHeld.mHolder != NULL) {
            self->mHeld.mHolder->mFlags |= 0x20001;
            self->mHeld.mHolder = NULL;
        }
        self->mHeld.mFlags = 0;
        MerylDo(self, MerylIsThrown);
        return 1;
    }
    return 0;
}

static s32 MerylPulledNow(Meryl* self) {
    s32 isPulled = 0;

    if (self->mHeld.mFlags & kHeldPulled) {
        MerylDo(self, MerylIsPulled);
        isPulled = 1;
    }
    return isPulled;
}

static void MerylIsThrown(Meryl* self, s32 time) {
    Control* control = &self->mControl;
    MerylHeld* held = &self->mHeld;

    self->mReaction = kReactThrown;
    MerylTargetsOff(self);
    SHAKE_NEAR_GROUND(self, control);
    if (time == 0) {
        self->mEvent = kMerylWasHit;
        MerylMotionNow(self, 0x1B, 40, kAllBones);
        if (held->mHolder != NULL && held->mHolder->mControl != NULL) {
            control->mTurn.y = held->mHolder->mControl->mRotation.y;
        }
    }
    if (time > 40 && time < 50) {
        fn_7F12AD6C(&self->xd20_[1], &self->mBlowDamage, &self->mBody, &self->mControl, 1);
    }
    if (time == 50) {
        SoundPlayAt(0x74C, &control->mPosition, 1);
    }
    if (time > 50) {
        if (held->mHolder != NULL) {
            FREE_FROM(held->mHolder, 1);
            held->mHolder = NULL;
        }
        held->mFlags = 0;
    }
    if (control->mPosition.y - control->mGround < 500.0f) {
        control->mTurn.x = fn_7F12A86C(control, 1000.0f);
    }
    if (MOTION_ENDED(self)) {
        if (held != NULL && held->mHolder != NULL && held->mHolder->x8_ != NULL) {
            held->mHolder->x8_ = NULL;
        }
        held->mHolder = NULL;
        held->mFlags = 0;
        if (self->mStrength <= 0) {
            SoundPlayAt(0x74E, &control->mPosition, 1);
        }
        MerylDo(self, MerylLies);
    }
}

static void MerylStepSounds(Meryl* self) {
    Motion* motion = self->mBody.mMotion;
    s32 number = self->mMotion.mNumber;
    s32 frame = motion->mLayers->mFrame;
    s32 kind = 0;
    MaterialSound sound;

    if (number == 0x28) {
        if (frame == 4) {
            kind = 19;
        } else if (frame == 40) {
            kind = 18;
        }
    } else if (number == 0x20) {
        if (frame == 23) {
            kind = 3;
        } else if (frame == 0) {
            kind = 2;
        }
    }
    if (kind != 0) {
        fn_7F114248(&sound, kind, 0, motion->mStepSounds[0], motion->mStepSounds[1]);
        if (sound.mSound != 0) {
            kind = sound.mSound;
        }
        if (kind != 0xFFFF) {
            SoundPlayAt(kind, &self->mControl.mPosition, 1);
        }
    }
}

static void (*sActs[1])(Meryl* self) = {MerylStepSounds};

s32 MerylSetAct(Meryl* self, s32 which) {
    if (self->mAct[0] == NULL) {
        self->mAct[0] = sActs[which];
        return 1;
    }
    return 0;
}

static void MerylRunAct(Meryl* self) {
    if (self->mAct[0] != NULL) {
        self->mAct[0](self);
    }
}

static void MerylRelease(MerylHeld* held) {
    if (held == NULL) {
        return;
    }
    if (held->mHolder != NULL) {
        FREE_FROM(held->mHolder, 1);
        held->mHolder = NULL;
    }
    held->mFlags = 0;
}

/* 1: something hit her, and she does what comes of it. */
static s32 MerylTakeHits(Meryl* self) {
    Target* target;
    s32 i, part, lost;
    s32 isHurt = 0;
    s32 isPushed = 0;
    MerylHeld* held = &self->mHeld;

    if (self->mSafeTime != 0 || (self->mFlags & kFlagPadIsOff) || (gGameStatus & 0x78000040)) {
        MerylForgetHits(self);
        MerylRelease(held);
        self->mTouch.mHit &= ~2LL;
    } else if ((self->mTouch.mHit & 0x80) && held->mHolder == NULL) {
        MerylTargetsOff(self);
        if (self->mTouch.mKind & 0x4000000000LL) {
            MerylDo(self, MerylStaggers);
        }
        self->mTouch.mHit = 0;
        self->mTouch.mKind = 0;
        isHurt = 1;
        isPushed = 1;
    } else {
        for (i = kFigureTargets - 1; i >= 0; i--) {
            target = &self->mTargets[i];
            if (target->mHit & 2) {                                     /* Snake has got hold of her */
                MerylTargetsOff(self);
                if (target->mTouch->xc_ & 0x1000) {
                    self->mStrength -= 12;
                    target->mTouch->xc_ &= ~0x1000;
                    MerylDo(self, MerylIsChoked);
                } else if (target->mTouch->xc_ & 0x8000) {
                    self->mStrength -= 34;
                    self->mDamage.mLife -= 17;
                    MerylDo(self, MerylIsThrown);
                } else {
                    MerylRelease(held);
                    target->mHit &= ~2LL;
                    continue;
                }
                self->mSpeed = 2;
                isHurt = 1;
                target->mHit = 0;
                target->mKind = 0;
                self->x1004_++;
                break;
            }
            if (!(target->mHit & 1)) {
                continue;
            }
            target->mDamage->x00_ = lbl_7F493220;
            self->mHitTarget = i;
            if (target->mKind & HIT_BLOW) {
                if (target->mKind & HIT_LAST_BLOW) {
                    if ((gWeaponFlags[SnakeStance()] & 0x80000) && !(gSnakeStatus & 0x10000000000000LL)) {
                        SoundPlayAt(0xC1, &self->mControl.mPosition, 1);
                        NewPadVibrationTimed(0xE85AE6, 0);
                        self->mStrength = 0;
                        self->mDamage.mLife -= 50;
                    } else {
                        self->mStrength -= 33;
                        self->mDamage.mLife -= 12;
                        SoundPlayAt(0x35, &self->mControl.mPosition, 1);
                        NewPadVibrationTimed(0xF3179E, 0);
                    }
                    MerylDo(self, MerylIsKnockedDown);
                } else {
                    if (gWeaponFlags[SnakeStance()] & 0x70000) {
                        SoundPlayAt(0x34, &self->mControl.mPosition, 1);
                        NewPadVibrationTimed(0xE85AE4, 0);
                        lost = 20;
                    } else {
                        SoundPlayAt(0x34, &self->mControl.mPosition, 1);
                        lost = 10;
                    }
                    self->mStrength -= lost;
                    self->mDamage.mLife -= lost >> 1;
                    self->x1010_ = 1;
                    if (target->mKind & HIT_HOLDS_STILL) {
                        self->mFlags |= kFlagHelpless;
                        MerylTargetsOff(self);
                    }
                    if (self->mStrength <= 0 || self->mDamage.mLife <= 0) {
                        self->mReaction = kReactFalls;
                        MerylDo(self, MerylFalls);
                    } else {
                        MerylDo(self, MerylFlinches);
                    }
                }
            } else if (target->mKind & HIT_SLEEP) {
                part = fn_7F0B2170(i);
                fn_7F12BFFC(&self->mBody, part, &target->x80_);
                self->mStamina -= 25;
                if (target->mDamage->mLife <= 0 || self->mStamina <= 0 || i == 3 || i == 2) {
                    if (target->mDamage->mLife <= 0 && (i == 3 || i == 2)) {
                        self->mReaction = kReactShotHead;
                        gPlayStopWait = 600;
                    } else if (target->mDamage->mLife <= 0) {
                        self->mReaction = kReactFalls;
                        gPlayStopWait = 600;
                    } else {
                        self->mReaction = kReactFalls;
                    }
                    self->mStamina = 0;
                    self->mMotion.x14_ = 1;
                    MerylDo(self, MerylFalls);
                } else {
                    MerylDo(self, MerylFlinches);
                }
                self->x1010_ = 2;
            } else if (target->mKind & HIT_STOPS) {
                self->x1010_ = HIT_STOPS;
                MerylDo(self, MerylFlinches);
            } else if (target->mKind & HIT_STUN) {
                if (target->mDamage->mLife <= 0) {
                    gPlayStopWait = 600;
                }
                self->mStrength = 0;
                self->mReaction = kReactStunned;
                self->mMotion.x14_ = 1;
                MerylDo(self, MerylFalls);
            } else if (target->mKind & HIT_WOUNDS) {
                if (target->mKind & HIT_BLAST) {
                    target->x80_ = self->mControl.mPosition;
                }
                fn_7F3A1F28(self->x10bc_, i, target->mKind, target, &self->mHitAt);
                ActorLink(self, fn_7F1E50F0(&target->mMatrix, &target->x80_, &target->mDamage->x00_, 0, 0));
                if (i == 3 || i == 2) {
                    fn_7F20AD2C(&self->mBody.mObject->mParts[11].mMatrix, &self->mBody.mObject->mParts[11].mMatrix.mRow[3],
                                &target->mDamage->x00_, 0);
                    self->mFlags |= kFlagBleeds;
                    target->mDamage->mLife = 0;
                }
                if (target->mDamage->mLife <= 0) {
                    gPlayStopWait = 600;
                    self->mReaction = (i == 3 || i == 2) ? kReactShotHead : kReactShot;
                    MerylDo(self, MerylFalls);
                } else if (target->mKind & HIT_BLAST) {
                    self->x1010_ = HIT_BLAST;
                    self->mReaction = kReactBlast;
                    MerylDo(self, MerylFalls);
                } else {
                    self->x1010_ = HIT_BULLET;
                    MerylDo(self, MerylFlinches);
                }
            }
            if (!(target->mKind & 0x400) && !(target->mKind & HIT_HOLDS_STILL)) {
                if (!(target->mKind & 0x80000000000LL)) {
                    MerylTargetsOff(self);
                    self->mSpeed = 2;
                    self->x1004_++;
                }
                isHurt = 1;
                target->mHit = 0;
                target->mKind = 0;
                break;
            }
            TargetForget(target);
            target->mHit = 0;
        }
    }
    if (isHurt) {
        MerylForgetHits(self);
        if (!isPushed) {
            self->mFlags &= ~kFlagStaggered;
        }
    }
    return isHurt;
}

static Vec4 sBeforeBlast = {0.0f, 0.0f, 1000.0f, 0.0f};

void fn_7F3A1F28(void* mark, s32 target, s32 kind, Target* from, const Vec4* at) {
    s32 part;
    Vec4 way;
    Angles angles;

    if (mark != NULL) {
        part = fn_7F0B2170(target);
        if (from != NULL && part >= 0) {
            if (kind & 0x203E0LL) {
                if (at != NULL) {
                    PSVEC4Subtract(&from->mPosition, at, &way);
                    fn_7F174234(&way, &angles);
                    TransformMake(&from->mPosition, &angles);
                    TransformPoints(&sBeforeBlast, &way, 1);
                    fn_7F2D8350(mark, part, &way, 900.0f);
                }
            } else {
                fn_7F2D8350(mark, part, &from->x80_, 90.0f);
            }
        }
    }
}

static void MerylForgetHits(Meryl* self) {
    Target* target;
    s32 i;

    for (i = kFigureTargets - 1; i >= 0; i--) {
        target = &self->mTargets[i];
        TargetForget(target);
        target->mHit = 0;
    }
    target = &self->mTouch;
    TargetForgetPush(target);
    target->mHit &= ~0x80LL;
}

/* A part of her was hit. As soon as the mission is over she can't die any more. */
void MerylHitFunc(Target* attack, Target* target, void* data) {
    Meryl* self = data;

    if ((target->mHit & 1) && (attack->mFlags & 1) && self->mSafeTime == 0 && (self->mFlags & kFlagCanBeHurt) &&
        !(attack->mKind & 0x40000000080402LL)) {
        TargetHurt(attack, target);
        self->mHitAt = attack->mPosition;
        if (gPlayStopWait != 0 && target->mDamage->mLife <= 0) {
            target->mDamage->mLife = 1;
        }
    }
}

/* She notices when something touches her. */
static void MerylFeels(Meryl* self) {
    s32 hit;

    if (self->x1338_[7] & 4) {
        hit = self->mTargets[0].mHit;
        if ((hit & 1) || (hit & 2)) {
            self->x1338_[6] |= 4;
        }
        if ((s32)self->xd20_[0].mHit & 0x80) {
            self->mSees = 2;
        }
    }
}

static void MerylSense(Meryl* self) {
    self->x1338_[6] = 0;
    if (gState->x13e_ != 3) {
        MerylFeels(self);
    }
}

/* How long Snake has looked at her in first person, */
static void MerylCountStare(Meryl* self) {
    switch (self->mSees) {
    case 0:
    case 1:
        self->mStared -= 4;
        break;
    case 2:
        if ((gSnakeStatus & 1) && !(gSnakeStatus & 0x800)) {
            if (AngleBetween(self->mSnakeYaw, gSnakeControl->mRotation.y) > 0x73A) {
                self->mStared++;
            } else {
                self->mStared -= 2;
            }
        } else {
            self->mStared -= 4;
        }
        break;
    }
    if (self->mStared < 0) {
        self->mStared = 0;
    } else if (self->mStared > 1000) {
        self->mStared = 1000;
    }
}

/* and with his status bit 0x800. */
static void MerylCountOtherStare(Meryl* self) {
    switch (self->mSees) {
    case 0:
    case 1:
        self->mStaredOther -= 4;
        break;
    case 2:
        if ((gSnakeStatus & 1) && (gSnakeStatus & 0x800)) {
            if (AngleBetween(self->mSnakeYaw, gSnakeControl->mRotation.y) > 0x73A) {
                self->mStaredOther++;
            } else {
                self->mStaredOther -= 2;
            }
        } else {
            self->mStaredOther -= 4;
        }
        break;
    }
    if (self->mStaredOther < 0) {
        self->mStaredOther = 0;
    } else if (self->mStaredOther > 1000) {
        self->mStaredOther = 1000;
    }
}

static void MerylLookForSnake(Meryl* self) {
    Vec4 way;
    s32 distance, yaw, height;
    f32 up;

    VecSubtract(&gSnakePosition, &self->mControl.mPosition, &way);
    yaw = self->mSnakeYaw = VecYaw(&way);
    up = gSnakePosition.y - self->mControl.mPosition.y;
    if (up < 0.0f) {
        up = -up;
    }
    height = up;
    way.y = 0.0f;
    distance = VecLength(&way);
    self->mSnakeDistance = distance;
    if (!(self->mControl.mMapBit & lbl_80580AA8) || (gSnakeStatus & 2)) {
        self->mSees = 0;
    } else if (distance > 6000 || height > 2000 || AngleBetween(self->mFacing, yaw) > self->mViewAngle) {
        self->mSees = 0;
    } else if (fn_7F10B744(self->mControl.mMap, &gSnakePosition, &self->mControl.mPosition, 0xF, 0x40, 8)) {
        self->mSees = 0;
    } else {
        self->mSees = distance > self->mViewLength ? 1 : 2;
    }
}

/* Her frame: what she sees, thinks and does. */
void MerylFrame(Meryl* self) {
    s32 length;

    if (self->mDamage.mLife <= 0 || self->mStrength <= 0 || self->mStamina <= 0) {
        length = 0;
    } else {
        length = 8128;
    }
    fn_7F041A9C(&self->mMark, self->mFacing, 0x200, length, 0);
    MerylLookForSnake(self);
    MerylSense(self);
    MerylCountStare(self);
    MerylCountOtherStare(self);
    if (self->mScene == 0) {
        MerylThinkFirst(self);
    } else {
        MerylThinkLater(self);
    }
    MerylRunAct(self);
    MerylMove(self);
}
