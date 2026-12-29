#include "Game/JailGuard.h"
#include "Engine/Ease.h"
#include "Engine/GameState.h"
#include "Engine/System.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/AimTarget.h"
#include "Game/Effects.h"
#include "Game/GameTask.h"
#include "Game/Ground.h"
#include "Game/GuardTools.h"
#include "Game/Items.h"
#include "Game/Meryl.h"
#include "Game/PadVibration.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"
#include "Game/Walls.h"
#include "Game/Watcher.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"
#include "Sound/Driver.h"
#include "Sound/Voice.h"

/* The guard who watches Snake, second file: how he moves, what hits him, how he is held and dragged. */


static void GuardFindSnake(JailGuard* self);
static void GuardFindWay(JailGuard* self);
static void GuardMove(JailGuard* self);
static void GuardTurn(JailGuard* self);
static void GuardMoveMark(JailGuard* self);
static s32 GuardDoCommand(JailGuard* self);
static void GuardStands(JailGuard* self, s32 time);
static void GuardActAims(JailGuard* self, s32 time);
static void GuardActWatches(JailGuard* self, s32 time);
static void GuardActCalls(JailGuard* self, s32 time);
static void GuardActShoots(JailGuard* self, s32 time);
static void GuardGoesBack(JailGuard* self, s32 time);
static void GuardWalks(JailGuard* self, s32 time);
static void GuardFlinches(JailGuard* self, s32 time);
static void GuardFalls(JailGuard* self, s32 time);
static void GuardFallsFromBlow(JailGuard* self, s32 time);
static void GuardIsKnockedDown(JailGuard* self, s32 time);
static void GuardGetsUp(JailGuard* self, s32 time);
static s32 GuardTakeHits(JailGuard* self);
static void GuardFire(JailGuard* self);
static void GuardMotionNow(JailGuard* self, s32 motion, s32 frames);
static void GuardDo(JailGuard* self, GuardAct act);
static void GuardMotion(JailGuard* self, s32 motion, s32 frames);
static void GuardShakes(JailGuard* self, s32 flags);
static void GuardClearSecond(JailGuard* self);
static void GuardLies(JailGuard* self, s32 time);
static void GuardIsTaken(JailGuard* self, s32 time);
static void GuardIsDragged(JailGuard* self, s32 time);
static void GuardIsDropped(JailGuard* self, s32 time);
static s32 GuardIsTakenNow(JailGuard* self);
static s32 GuardIsLetGoNow(JailGuard* self);
static s32 GuardTakeHitsLying(JailGuard* self);
static void GuardTakenPlace(JailGuard* self, Vec4* to);
static s32 GuardMoveToHands(JailGuard* self, s32 frames);
static void GuardSlipsAway(JailGuard* self);
static s32 GuardStayInHands(JailGuard* self, s32 frames);
static void GuardDraggedPlace(JailGuard* self, Vec4* to);
static void GuardIsChoked(JailGuard* self, s32 time);
static void GuardIsHeld(JailGuard* self, s32 time);
static void GuardStruggles(JailGuard* self, s32 time);
static void GuardGotFree(JailGuard* self, s32 time);
static void GuardIsLetGo(JailGuard* self, s32 time);
static void GuardSinksDown(JailGuard* self, s32 time);
static void GuardStayInArms(JailGuard* self);
static s32 GuardFollowHold(JailGuard* self);
static s32 GuardBreaksFree(JailGuard* self);
static void GuardIsThrown(JailGuard* self, s32 time);
static void GuardStaggers(JailGuard* self, s32 time);

enum {                              /* mMotion */
    kMotionStands,
    kMotionWalks,
    kMotionGoesBack,
    kMotionAims,
    kMotion4_,
    kMotionFlinches,
    kMotionWatches,
    kMotionCalls,
    kMotionFalls,
    kMotionFallsFromBlow,
    kMotionFallsDead,
    kMotionLies,
    kMotionLiesDead,
    kMotionLiesFaceDown,
    kMotionGetsUp,
    kMotionGetsUpFaceDown,
    kMotionKnockedDown,
    kMotionChoked,
    kMotionHeld,
    kMotionLetGo,
    kMotionSinks,
    kMotionSinksDead,
    kMotionStruggles,
    kMotionGotFree,
    kMotionThrown,
    kMotionDroppedFront,
    kMotionDropped,
    kMotionDroppedFaceDown,
    kMotionTakenFront,
    kMotionTakenFrontFaceDown,
    kMotionTaken,
    kMotionTakenFaceDown,
    kMotionDraggedFront,
    kMotionDragged,
    kMotionDraggedFaceDown,
    kMotionStaggers,
    kMotionStaggersBack
};

#define MOTION_ENDED(self) ((self)->mBody.mMotion->mLayers->mFlags & 4)

/* he is less than half a meter above the ground */
#define SHAKE_NEAR_GROUND(self, control)                        \
    if ((control)->mPosition.y - (control)->mGround < 500.0f) { \
        GuardShakes(self, kGuardShakes1);                       \
    }

void fn_7F0A9A68(JailGuard* self) {
    GuardFindSnake(self);
    GuardFindWay(self);
    fn_7F0A8468(self);
    GuardMove(self);
}

static void GuardFindSnake(JailGuard* self) {
    Vec4 to;
    s16 way[4];
    s16 there[4];
    s16 here[4];

    FloatsToShorts(&gSnakePosition.x, there);
    FloatsToShorts(&self->mControl.mPosition.x, here);
    ShortsSubtract(there, here, way);
    way[1] = 0;
    ShortsToFloats(way, &to.x);
    self->mSnakeYaw = VecYaw(&to);
    self->mSnakeDistance = ShortsLength(way);
}

static void GuardFindWay(JailGuard* self) {
    Vec4 way;
    Vec4 next;
    s32 zone;
    s32 map, here, left, goal;

    VecSubtract(&self->mGoal, &self->mControl.mPosition, &way);
    way.y = 0.0f;
    self->mGoalDistance = VecLength(&way);
    if (gFrames % 64 == 0) {
        self->mHere = -1;
        self->mGoalBefore = -1;
    }
    map = fn_7F103FC0(0, &self->mGoal, &zone);
    if (!fn_7F10377C(map, &self->mControl.mPosition, zone)) {
        self->mGoalPlace = fn_7F0337D4(map, zone, zone);
        fn_7F039A44();
        goal = self->mGoalPlace;
        here = fn_7F1025F8(self->mControl.mMap, &self->mControl.mPosition, self->mHere);
        self->mHere = here;
        left = fn_7F1027E8(here, self->mNext);
        if (goal != self->mGoalBefore || left <= 0) {
            self->mGoalBefore = goal;
            if (fn_7F1027E8(here, goal) <= 1) {
                self->mNextPoint = self->mGoal;
                self->mNext = goal;
                VecSubtract(&self->mNextPoint, &self->mControl.mPosition, &next);
                self->mGoalYaw = VecYaw(&next);
                self->mIsFar = 1;
                return;
            } else {
                s32 place = fn_7F1029CC(here, goal, &self->mControl.mPosition);
                MapZone* at = PlaceZoneAt(place);

                self->mNextPoint.x = at->x;
                self->mNextPoint.y = at->y;
                self->mNextPoint.z = at->z;
                self->mNext = place;
            }
        }
        VecSubtract(&self->mNextPoint, &self->mControl.mPosition, &next);
        next.y = 0.0f;
        self->mGoalYaw = VecYaw(&next);
        self->mIsFar = 1;
    } else {
        self->mGoalYaw = VecYaw(&way);
        self->mIsFar = 0;
    }
}

static void GuardMove(JailGuard* self) {
    s32 time;
    GuardAct act = self->mAct;

    time = self->mActTime++;
    GuardTurn(self);
    self->mTurn.y = self->mYaw - self->mSpotYaw;
    BodyTurnBone(&self->mBody, &self->mTurn, 2);
    if (act == NULL) {
        act = self->mAct = GuardStands;
    }
    act(self, time);
    self->mControl.mHeight = self->mBody.mHeight;
    self->mControl.x40_ = 500;
    if (self->mFall < 0 && self->mControl.mOnGround) {
        self->mFall = 0;
    }
    self->mFall -= 16;
    self->mControl.mStep.y = self->mFall;
    GuardMoveMark(self);
}

static void GuardTurn(JailGuard* self) {
    self->mYaw = EaseAngleBy8(self->mYaw, self->mAimYaw);
}

static void GuardMoveMark(JailGuard* self) {
    fn_7F041A9C(&self->mMark, self->mYaw, 0x200, 8128.0f, 0);
}

/* 1: he does what he wants to. */
static s32 GuardDoCommand(JailGuard* self) {
    if (self->mCommand & kGuardAims) {
        GuardDo(self, GuardActAims);
        return 1;
    }
    if (self->mCommand & kGuardWatches) {
        GuardDo(self, GuardActWatches);
        return 1;
    }
    if (self->mCommand & kGuardCalls) {
        GuardDo(self, GuardActCalls);
        return 1;
    }
    return 0;
}

static void GuardStands(JailGuard* self, s32 time) {
    self->mControl.mStep.x = self->mControl.mStep.z = 0.0f;
    fn_7F0A8FDC(self);
    if (time == 0) {
        self->mHurtKind = 0;
        GuardMotion(self, kMotionStands, 40);
    }
    if (GuardTakeHits(self)) {
        return;
    }
    if (GuardDoCommand(self)) {
        return;
    }
    if (self->mWalkYaw >= 0) {
        GuardDo(self, GuardWalks);
    }
    self->mControl.mTurn.y = self->mSpotYaw;
    self->mControl.mStep = lbl_7F493220;
}

static void GuardActAims(JailGuard* self, s32 time) {
    s32 command;

    fn_7F0A8FDC(self);
    command = self->mCommand;
    self->mControl.mStep.x = self->mControl.mStep.z = 0.0f;
    if (GuardTakeHits(self)) {
        return;
    }
    if (time == 0) {
        GuardMotion(self, kMotionAims, 40);
    }
    if (!(command & kGuardAims)) {
        GuardDo(self, GuardStands);
        return;
    }
    self->mControl.mStep = lbl_7F493220;
    self->mControl.mTurn.y = self->mSpotYaw;
    if (command & kGuardShoots) {
        GuardDo(self, GuardActShoots);
    }
}

static void GuardActWatches(JailGuard* self, s32 time) {
    fn_7F0A8FDC(self);
    self->mControl.mStep.x = self->mControl.mStep.z = 0.0f;
    if (time == 0) {
        GuardMotion(self, kMotionWatches, 40);
    }
    if (GuardTakeHits(self)) {
        return;
    }
    if (!(self->mCommand & kGuardWatches)) {
        if (!GuardDoCommand(self)) {
            GuardDo(self, GuardStands);
        }
    } else {
        self->mControl.mTurn.y = self->mSpotYaw;
    }
}

static void GuardActCalls(JailGuard* self, s32 time) {
    if (time == 0) {
        GuardMotion(self, kMotionAims, 40);
    }
    if (time == 60) {
        GuardMotion(self, kMotionCalls, 40);
    }
    if (time > 60 && MOTION_ENDED(self)) {
        GuardDo(self, GuardStands);
    } else {
        self->mControl.mStep = lbl_7F493220;
        fn_7F0A8FDC(self);
    }
}

static void GuardActShoots(JailGuard* self, s32 time) {
    fn_7F0A8FDC(self);
    if (GuardTakeHits(self)) {
        return;
    }
    if (self->mCommand & kGuardShoots) {
        GuardMotion(self, kMotionAims, 0);
        GuardFire(self);
    }
    self->mControl.mStep = lbl_7F493220;
    if (MOTION_ENDED(self) || (self->mCommand & kGuardCalls)) {
        GuardDo(self, GuardActAims);
    }
}

static void GuardGoesBack(JailGuard* self, s32 time) {
    self->mHurtKind = 11;
    if (self->mIsFar) {
        self->mControl.mTurn.y = self->mGoalYaw;
    } else {
        self->mControl.mRotation.y = self->mControl.mTurn.y = self->mGoalYaw;
    }
    self->mIsFar = 0;
    fn_7F0A9010(self);
    if (time == 0) {
        GuardMotion(self, kMotionGoesBack, 40);
    }
    if (self->mGoalDistance < 50) {
        GuardDo(self, GuardStands);
    }
}

static void GuardWalks(JailGuard* self, s32 time) {
    s32 yaw = self->mWalkYaw;

    fn_7F0A9010(self);
    if (time == 0) {
        GuardMotion(self, kMotionWalks, 40);
    }
    if (GuardDoCommand(self)) {
        return;
    }
    if (yaw < 0) {
        GuardDo(self, GuardStands);
        GuardClearSecond(self);
    }
}

static void GuardFlinches(JailGuard* self, s32 time) {
    s32 cry;

    self->mControl.mStep.x = self->mControl.mStep.z = 0.0f;
    if (GuardTakeHits(self)) {
        return;
    }
    if (time == 0) {
        GuardMotion(self, kMotionFlinches, 40);
        cry = rand() & 1;
        SoundPlayFull(&self->mControl.mPosition, self->mCries[cry]);
    }
    if (MOTION_ENDED(self)) {
        fn_7F0A8FDC(self);
        GuardDo(self, GuardStands);
    }
}

/* Mission over: his voice, and the music stops (a guess). */
#define GUARD_DIES(self)                                                                                        \
    gPlayStopWait = 600;                                                                                        \
    gState->x15dc_ = 3;                                                                                         \
    (self)->mVoice = fn_800501FC((self)->mLastWords[(self)->mLastWord] & 0xFFFF, 100, &(self)->mControl.mPosition, 0, 0, 0, 34, 0, 0, \
                                 32);                                                                           \
    fn_7F39991C();                                                                                              \
    SoundCommandNow(0xFF807FF1)

static void GuardFalls(JailGuard* self, s32 time) {
    fn_7F0A9010(self);
    SHAKE_NEAR_GROUND(self, &self->mControl);
    if (time == 0) {
        if (self->mDamage.mLife <= 0) {
            GUARD_DIES(self);
            GuardMotion(self, kMotionFallsDead, 40);
            self->mHurtKind = 5;
        } else {
            GuardMotion(self, kMotionFalls, 40);
            self->mHurtKind = 8;
        }
    }
    if (MOTION_ENDED(self) || lbl_805594C0 == 2) {
        GuardDo(self, GuardLies);
    }
}

static void GuardFallsFromBlow(JailGuard* self, s32 time) {
    fn_7F0A9010(self);
    SHAKE_NEAR_GROUND(self, &self->mControl);
    if (time == 0) {
        if (self->mDamage.mLife <= 0) {
            GUARD_DIES(self);
            GuardMotion(self, kMotionFallsDead, 40);
            self->mHurtKind = 5;
        } else {
            GuardMotion(self, kMotionFallsFromBlow, 40);
            self->mHurtKind = 6;
        }
    }
    if (MOTION_ENDED(self) || lbl_805594C0 == 2) {
        GuardDo(self, GuardLies);
    }
}

static void GuardIsKnockedDown(JailGuard* self, s32 time) {
    s32 cry;

    SHAKE_NEAR_GROUND(self, &self->mControl);
    self->mControl.mStep.x = self->mControl.mStep.z = 0.0f;
    fn_7F0A9010(self);
    if (time == 0) {
        self->mHurtKind = 7;
        cry = rand() & 1;
        SoundPlayFull(&self->mControl.mPosition, self->mCries[cry]);
        GuardMotion(self, kMotionKnockedDown, 40);
    }
    if (MOTION_ENDED(self) || lbl_805594C0 == 2) {
        GuardDo(self, GuardLies);
    }
}

static void GuardGetsUp(JailGuard* self, s32 time) {
    s32 motion;

    fn_7F0A9010(self);
    TargetClearFlagsCopy(self->mTargets, 0x100);
    if (time == 0) {
        motion = kMotionGetsUp;
        if (self->mIsOnBack == 0) {
            motion = kMotionGetsUpFaceDown;
        }
        fn_7F2F6FA4(4, &self->mBody, 0, 180, 16);
        GuardMotionNow(self, motion, 40);
        if (self->mStamina <= 0 || self->mWake <= 0) {
            self->mWake = self->mStamina = 100;
        }
        self->mMarksKind = 0x60000000;
        fn_7F22DA88(self->mMarks, self->mMarksKind);
    }
    if (MOTION_ENDED(self)) {
        if (self->mGoalDistance > 500) {
            GuardDo(self, GuardGoesBack);
        } else {
            GuardDo(self, GuardStands);
        }
    }
}

/* 1: something hit him, and he does what comes of it. */
static s32 GuardTakeHits(JailGuard* self) {
    Target* target;
    s32 i, part;
    s32 isHurt = 0;
    s32 isHeld = 0;
    s32 isThrown = 0;
    u32 hit;

    if (gGameStatus & 0x78000040) {
        fn_7F0AAFD4(self);
    } else {
        if (self->mTouch.mHit & 0x80) {
            fn_7F0A9010(self);
            if (self->mTouch.mKind & 0x4000000000LL) {
                GuardDo(self, GuardStaggers);
            }
            self->mTouch.mHit = 0;
            self->mTouch.mKind = 0;
            isHurt = 1;
        } else {
            for (i = kFigureTargets - 1; i >= 0; i--) {
                target = &self->mTargets[i];
                hit = target->mHit;
                if (hit & 2) {
                    fn_7F0A9010(self);
                    if (target->mTouch->xc_ & 0x1000) {
                        self->mStamina -= 12;
                        isHeld = 1;
                        target->mTouch->xc_ &= ~0x1000;
                        GuardDo(self, GuardIsChoked);
                    } else if (target->mTouch->xc_ & 0x8000) {
                        self->mStamina -= 34;
                        GuardDo(self, GuardIsThrown);
                        isThrown = 1;
                    }
                    isHurt = 1;
                    target->mKind = 0;
                    target->mHit = 0;
                    break;
                }
                if (hit & 1) {
                    self->mHitTarget = i;
                    if (target->mKind & 0x30310000000LL) {                  /* a blow, */
                        if (target->mKind & 0x2210000000LL) {               /* the last of several */
                            if (gSnakeStatus & 0x10000000000000LL) {
                                self->mStamina -= 33;
                                SoundPlayAt(0x35, &self->mControl.mPosition, 1);
                                NewPadVibrationTimed(0xF3179E, 0);
                            } else if (gWeaponFlags[SnakeStance()] & 0x80000) {
                                SoundPlayAt(0x88, &self->mControl.mPosition, 1);
                                NewPadVibrationTimed(0xE85AE5, 0);
                                self->mStamina = 0;
                            } else {
                                self->mStamina -= 33;
                                SoundPlayAt(0x35, &self->mControl.mPosition, 1);
                                NewPadVibrationTimed(0xF3179E, 0);
                            }
                            GuardDo(self, GuardIsKnockedDown);
                        } else {
                            if (gWeaponFlags[SnakeStance()] & 0x70000) {
                                SoundPlayAt(0x34, &self->mControl.mPosition, 1);
                                NewPadVibrationTimed(0xE85AE4, 0);
                                self->mStamina -= 20;
                            } else {
                                SoundPlayAt(0x34, &self->mControl.mPosition, 1);
                                self->mStamina -= 20;
                            }
                            if (self->mStamina <= 0) {
                                GuardDo(self, GuardFallsFromBlow);
                            } else {
                                GuardDo(self, GuardFlinches);
                            }
                        }
                    } else if (target->mKind & 0x80002) {                   /* puts him to sleep */
                        part = fn_7F0B2170(i);
                        fn_7F12BFFC(&self->mBody, part, &target->x80_);
                        self->mWake -= 25;
                        if (target->mDamage->mLife <= 0 || self->mWake <= 0 || i == 3 || i == 2) {
                            if (lbl_805594C0 != 2) {
                                if (target->mDamage->mLife <= 0) {
                                    gPlayStopWait = 600;
                                }
                                self->mWake = 0;
                                GuardDo(self, GuardFalls);
                            } else {
                                self->mWake = 1;
                            }
                        } else {
                            GuardDo(self, GuardFlinches);
                        }
                    } else if (target->mKind & 0x800) {                     /* stuns him */
                        if (lbl_805594C0 != 2) {
                            if (target->mDamage->mLife <= 0) {
                                gPlayStopWait = 600;
                            }
                            self->mStamina = 0;
                            GuardDo(self, GuardFalls);
                        } else {
                            self->mStamina = 1;
                        }
                    } else if (target->mKind & 0x800000004801CLL) {        /* a bullet */
                        fn_7F3A1F28(self->mScars, i, target->mKind, target, &self->mHitAt);
                        if (i == 3 || i == 2) {
                            target->mDamage->mLife = 0;
                            fn_7F20AD2C(&self->mBody.mObject->mParts[11].mMatrix, &self->mBody.mObject->mParts[11].mMatrix.mRow[3],
                                        &target->mDamage->x00_, 0);
                        }
                        ActorLink(self, fn_7F1E50F0(&target->mMatrix, &target->x80_, &target->mDamage->x00_, 0, 0));
                        if (target->mDamage->mLife <= 0) {
                            gPlayStopWait = 600;
                            self->mBleeds = 1;
                            GuardDo(self, GuardFalls);
                        } else {
                            GuardDo(self, GuardFlinches);
                        }
                    } else if (target->mKind & 0x203E0) {                   /* an explosion */
                        target->x80_ = self->mControl.mPosition;
                        fn_7F3A1F28(self->mScars, i, target->mKind, target, &self->mHitAt);
                        ActorLink(self, fn_7F1E50F0(&target->mMatrix, &target->x80_, &target->mDamage->x00_, 0, 0));
                        if (target->mDamage->mLife <= 0 || i == 3 || i == 2) {
                            gPlayStopWait = 600;
                            target->mDamage->mLife = 0;
                            self->mBleeds = 1;
                            GuardDo(self, GuardFalls);
                        } else {
                            GuardDo(self, GuardIsKnockedDown);
                        }
                    }
                    if (!(target->mKind & 0x400)) {
                        fn_7F0A9010(self);
                        target->mKind = 0;
                        isHurt = 1;
                        break;
                    }
                    TargetForget(target);
                    target->mHit = 0;
                }
            }
        }
        if (!isHeld && !isThrown) {
            if (self->mHolder != NULL) {
                self->mHolder->mFlags |= 0x20001;
                self->mHolder = NULL;
            }
            self->mHeldFlags = 0;
        }
        if (isHurt) {
            fn_7F0AAFD4(self);
        }
    }
    return isHurt;
}

void fn_7F0AAFD4(JailGuard* self) {
    Target* target;
    s32 i;

    for (i = kFigureTargets - 1; i >= 0; i--) {
        target = &self->mTargets[i];
        TargetForget(target);
        target->mHit = 0;
    }
    TargetForgetPush(&self->mTouch);
}

static Vec4 sMuzzle = {5.0f, -50.0f, 6.0f, 0.0f};
static Vec4 sBulletFrom = {5.0f, -200.0f, 6.0f, 0.0f};

static void GuardFire(JailGuard* self) {
    Matrix muzzle;
    Matrix bullet;
    Matrix* gun = &self->mGun.mObject->mParts[0].mMatrix;

    TransformSet(gun);
    TransformMove(&sMuzzle);
    TransformGet(&muzzle);
    fn_7F26ED88(gun, &self->mGun, &self->mControl.mPosition);
    fn_7F2615E8(&muzzle, 0, 0);
    TransformSet(&self->mGun.mObject->mParts[0].mMatrix);
    TransformMove(&sBulletFrom);
    TransformGet(&bullet);
    self->mShot = fn_7F27727C(&bullet, 0x723, 2, 25, self->mSpread, 20000, 1000, 18);
    SoundPlayAt(0x2D, &self->mControl.mPosition, 1);
}

/* The numbers of his motions, by the enum above. */
static s16 sMotions[] = {0,    1,    2,    3,    4,    5,    0,    6,    7,    0x23, 8,    9,    0xA,  0x14, 0xB,  0x15, 0xC,  0x13, 0xF,
                         0x10, 0x11, 0xE,  0x12, 0xD,  0x16, 0x17, 0x18, 0x19, 0x1A, 0x1B, 0x1C, 0x1D, 0x1E, 0x1F, 0x20, 0x21, 0x22};

/* One motion alone; its layer gets the flag 0x80000000. */
static void GuardMotionNow(JailGuard* self, s32 motion, s32 frames) {
    s32 i;

    for (i = 0; i <= 2; i++) {
        fn_7F110AA0(self->mBody.mMotion, i);
    }
    self->mMotion = motion;
    fn_7F042C94(&self->mBody, 0, sMotions[motion], 0, 0xFFFFFF, frames);
    self->mBody.mMotion->mLayers->mFlags |= 0x80000000;
}

static void GuardDo(JailGuard* self, GuardAct act) {
    self->mAct = act;
    self->mActTime = 0;
    self->mControl.mTurn.z = 0;
    self->mControl.mTurn.x = 0;
}

static void GuardMotion(JailGuard* self, s32 motion, s32 frames) {
    self->mMotion = motion;
    fn_7F042C94(&self->mBody, 0, sMotions[motion], 0, 0xFFFFFF, frames);
}

static void GuardShakes(JailGuard* self, s32 flags) {
    self->mShakeFlags |= flags;
}

static void GuardClearSecond(JailGuard* self) {
    self->xec0_ = 0;
    self->xec8_ = 0;
    self->mControl.mTurn.z = 0;
    self->mControl.mTurn.x = 0;
}

static void GuardLies(JailGuard* self, s32 time) {
    Target* targets = self->mTargets;
    s32 motion;

    self->mControl.mStep = lbl_7F493220;
    GuardShakes(self, kGuardShakes1);
    fn_7F129620(&self->mControl.mPosition);
    if (self->mStamina <= 0 || self->mWake <= 0) {
        fn_7F0A8FDC(self);
        fn_7F0A91B4(self);
        fn_7F0B1F08(targets, 0x102);
        TargetClearFlagsCopy(targets, kTargetOff);
    } else {
        fn_7F0A9010(self);
        TargetClearFlagsCopy(targets, 0x100);
    }
    if (time == 0) {
        if (self->mHurtKind == 7 || self->mHurtKind == 2) {
            self->mControl.mTurn.y += 0x800;
            self->mControl.mTurn.y &= 0xFFF;
            self->mControl.mRotation.y = self->mControl.mTurn.y;
        }
        if (self->mHurtKind == 7 || self->mHurtKind == 8) {
            self->mHeldFlags = 2;
            self->mIsOnBack = 1;
        } else {
            self->mHeldFlags = 4;
            self->mIsOnBack = 0;
        }
        if (self->mDamage.mLife <= 0) {
            motion = self->mHurtKind == 9 ? kMotionLiesFaceDown : kMotionLiesDead;
        } else {
            switch (self->mHurtKind) {
            case 2:
            case 6:
            case 9:
                motion = kMotionLiesFaceDown;
                break;
            default:
                motion = kMotionLies;
                break;
            }
            if (self->mMarksKind != 0x20000002 || self->mWake > 0) {
                if (self->mWake <= 0) {
                    self->mMarksKind = 0x20000002;
                    fn_7F22DA88(self->mMarks, self->mMarksKind);
                } else if (self->mStamina <= 0) {
                    self->mMarksKind = 0x20000005;
                    fn_7F22DA88(self->mMarks, self->mMarksKind);
                }
            }
        }
        if (self->mFallsNot == 0) {
            GuardMotion(self, motion, 320);
        } else {
            self->mFallsNot = 0;
        }
        if (self->mBleeds) {
            fn_7F0DCF70(&self->mBody, 3000, 0, self->mControl.mMapBit, 500.0f);
        }
    }
    if (GuardIsTakenNow(self)) {
        return;
    }
    if (self->mDamage.mLife <= 0) {
        if (self->mLastWord != -2 && !fn_80051BB0(self->mVoice, 0, 0)) {
            if (self->mLastWord == -1) {
                gPlayStopWait = 60;
                self->mLastWord = -2;
            } else {
                self->mLastWord = -1;
            }
        }
        return;
    }
    if (GuardTakeHitsLying(self)) {
        return;
    }
    if ((self->mStamina > 0 && self->mWake > 0 && time >= 30) || lbl_805594C0 == 2) {
        GuardDo(self, GuardGetsUp);
    } else if (time >= 300 || lbl_805594C0 == 2) {
        GuardDo(self, GuardGetsUp);
    }
}

/* Snake takes him by the arms or legs, to drag him: */
static void GuardIsTaken(JailGuard* self, s32 time) {
    Control* control = &self->mControl;
    Target* targets = self->mTargets;
    s32 yaw, turn, motion;
    Vec4 way;

    fn_7F0A9010(self);
    fn_7F0B1F08(targets, 0x102);
    TargetClearFlagsCopy(targets, kTargetOff);
    if (self->mHeldFlags & kHeldFront) {
        GuardShakes(self, kGuardShakes2);
    } else {
        GuardShakes(self, kGuardShakes3);
    }
    if (time == 0) {
        PSVEC4Subtract(&self->mHolder->mControl->mPosition, &control->mPosition, &way);
        yaw = fn_7F174188(&way);
        if (self->mIsOnBack == 0) {
            if (self->mHeldFlags & kHeldFront) {
                turn = yaw + 0x800;
                motion = kMotionTakenFrontFaceDown;
            } else {
                turn = yaw;
                motion = kMotionTakenFaceDown;
            }
        } else {
            if (self->mHeldFlags & kHeldFront) {
                turn = yaw;
                self->mIsOnBack = 0;
                motion = kMotionTakenFront;
            } else {
                motion = kMotionTaken;
                turn = yaw + 0x800;
            }
        }
        GuardMotionNow(self, motion, 320);
        control->mTurn.y = turn;
        control->mTurn.x = 0;
    }
    if (GuardIsLetGoNow(self)) {
        return;
    }
    if (time < 16) {
        if (GuardMoveToHands(self, 16 - time)) {
            return;
        }
    } else {
        s32 frames = fn_7F1738EC(self->mBody.mMotion->mLayers);

        if (GuardStayInHands(self, frames)) {
            return;
        }
    }
    self->mBody.mFlags &= ~1;
    if (MOTION_ENDED(self)) {
        GuardDo(self, GuardIsDragged);
    }
}

/* walks backwards with him, */
static void GuardIsDragged(JailGuard* self, s32 time) {
    fn_7F0A9010(self);
    fn_7F0B1F08(self->mTargets, 0x102);
    TargetClearFlagsCopy(self->mTargets, kTargetOff);
    if (self->mHeldFlags & kHeldFront) {
        GuardShakes(self, kGuardShakes2);
    } else {
        GuardShakes(self, kGuardShakes3);
    }
    if (time == 0) {
        GuardMotionNow(self,
                       (self->mHeldFlags & kHeldFront) ? kMotionDraggedFront
                       : self->mIsOnBack == 0 ? kMotionDraggedFaceDown : kMotionDragged,
                       40);
    }
    if (GuardStayInHands(self, 0)) {
        return;
    }
    if (time > 30 || (self->mHeldFlags & kHeldPulled) || (self->mHeldFlags & kHeldEnds)) {
        GuardDo(self, GuardIsDropped);
    }
}

/* and drops him. */
static void GuardIsDropped(JailGuard* self, s32 time) {
    Control* control = &self->mControl;
    s32 motion;

    fn_7F0A9010(self);
    TargetClearFlagsCopy(self->mTargets, 0x102);
    fn_7F0B1F08(self->mTargets, kTargetOff);
    SHAKE_NEAR_GROUND(self, control);
    if (time == 0) {
        if (self->mHolder != NULL) {
            self->mHolder->mFlags |= 1;
            self->mHolder = NULL;
        }
        self->mHeldFlags &= ~kHeldEnds;
        if (self->mHeldFlags & kHeldFront) {
            motion = kMotionDroppedFront;
        } else {
            motion = self->mIsOnBack == 0 ? kMotionDroppedFaceDown : kMotionDropped;
        }
        if (self->mTag.mNumber >= 0 && self->mTag.mPocket.mCount == 0) {
            fn_7F14B02C(&self->mTag.mPocket, &self->mControl.mPosition, 0, self->mTag.mNumber, 1.0f);
            self->mTag.mIsShown = -1;
        }
        GuardMotionNow(self, motion, 40);
    }
    if (control->mPosition.y - control->mGround < 500.0f) {
        ControlLieOnSlope(control);
    }
    if (MOTION_ENDED(self)) {
        if (self->mStamina <= 0) {
            self->mStamina = 100;
        }
        if (self->mWake <= 0) {
            self->mWake = 100;
        }
        GuardDo(self, GuardGetsUp);
    }
}

static s32 GuardIsTakenNow(JailGuard* self) {
    if (self->mHolder != NULL) {
        self->mTargets[0].mHit = 0;
        self->mTargets[0].mKind = 0;
        GuardDo(self, GuardIsTaken);
        return 1;
    }
    return 0;
}

static s32 GuardIsLetGoNow(JailGuard* self) {
    if (self->mHeldFlags & kHeldEnds) {
        self->mHolder = NULL;
        self->mHeldFlags &= ~kHeldEnds;
        GuardDo(self, GuardIsDropped);
        return 1;
    }
    return 0;
}

/* The same as GuardTakeHits while he lies. */
static s32 GuardTakeHitsLying(JailGuard* self) {
    Target* target;
    s32 i, part;
    s32 isHurt = 0;

    if (gGameStatus & 0x78000040) {
        fn_7F0AAFD4(self);
    } else {
        for (i = kFigureTargets - 1; i >= 0; i--) {
            target = &self->mTargets[i];
            if (!(target->mHit & 1)) {
                continue;
            }
            target->mDamage->x00_ = lbl_7F493220;
            self->mHitTarget = i;
            if (target->mDamage->mLife <= 0) {
                if (target->mKind & 0x80000000683FCLL) {
                    fn_7F0DCF70(&self->mBody, 3000, 0, self->mControl.mMapBit, 500.0f);
                }
                self->mMarksKind = 0x60000000;
                fn_7F22DA88(self->mMarks, self->mMarksKind);
                gPlayStopWait = 600;
                self->mHurtKind = 10;
                GuardDo(self, GuardFalls);
                continue;
            }
            if (target->mKind & 0x80002) {
                part = fn_7F0B2170(i);
                fn_7F12BFFC(&self->mBody, part, &target->x80_);
                self->mWake = 0;
                GuardShakes(self, kGuardShakesPart);
                self->mFallsNot = 1;
                GuardDo(self, GuardLies);
            } else if (target->mKind & 0x80000000683FCLL) {
                if (target->mKind & 0x203E0) {
                    target->x80_ = self->mControl.mPosition;
                }
                fn_7F3A1F28(self->mScars, i, target->mKind, target, &self->mHitAt);
                ActorLink(self, fn_7F1E50F0(&target->mMatrix, &target->x80_, &target->mDamage->x00_, 0, 0));
                if (i == 3 || i == 2) {
                    target->mDamage->mLife = 0;
                } else {
                    GuardShakes(self, kGuardShakesPart);
                }
                if (target->mDamage->mLife <= 0) {
                    gPlayStopWait = 600;
                    target->mDamage->mLife = 0;
                    self->mHurtKind = 10;
                    self->mBleeds = 1;
                    GuardDo(self, GuardLies);
                }
            }
            fn_7F0A9010(self);
            isHurt = 1;
            target->mHit = 0;
            target->mKind = 0;
            break;
        }
        if (isHurt) {
            fn_7F0AAFD4(self);
        }
    }
    return isHurt;
}

/* Puts the point before the wall that is between it and the one who holds him. */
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

/* By whether he is taken from the front, and lies on his back. */
static Vec4 sTakenPlaces[4] = {{0.0f, -421.119f, 1192.692f, 0.0f},
                           {26.483f, -393.755f, 940.002f, 0.0f},
                           {0.0f, -346.867f, 1192.629f, 0.0f},
                           {45.761f, -317.266f, 946.003f, 0.0f}};

static void GuardTakenPlace(JailGuard* self, Vec4* to) {
    Vec4 way;
    Vec4 at;
    Vec4* offset;
    Control* control = self->mHolder->mControl;

    at = control->mPosition;
    TransformMake(&at, &control->mRotation);
    if (self->mHeldFlags & kHeldFront) {
        if (self->mIsOnBack == 0) {
            offset = &sTakenPlaces[1];
        } else {
            offset = &sTakenPlaces[3];
        }
    } else {
        if (self->mIsOnBack == 0) {
            offset = &sTakenPlaces[0];
        } else {
            offset = &sTakenPlaces[2];
        }
    }
    TransformPoints(offset, to, 1);
    KEEP_OFF_WALLS(self, &at, to);
}

/* He is moved to where the hands of the one who drags him are, in so many frames. 1: he can't get there */
static s32 GuardMoveToHands(JailGuard* self, s32 frames) {
    Control* control = &self->mControl;
    Vec4 to;
    Vec4 at;

    self->mBody.mFlags &= ~1;
    GuardTakenPlace(self, &to);
    at.x = EaseFIn(control->mPosition.x, to.x, frames);
    at.z = EaseFIn(control->mPosition.z, to.z, frames);
    control->mStep.x += at.x - control->mPosition.x;
    control->mStep.z += at.z - control->mPosition.z;
    ControlLieOnSlope(control);
    if (control->mFlags & 2) {
        at.y = EaseFIn(control->mPosition.y, to.y, frames);
        if (fn_7F10B744(control->mMap, &at, &control->mPosition, 0xF, 0x20, 0x20)) {
            GuardSlipsAway(self);
            return 1;
        }
        control->mPosition.y = at.y;
    }
    return 0;
}

static void GuardSlipsAway(JailGuard* self) {
    self->mControl.mStep = lbl_7F493220;
    if (self->mHolder != NULL) {
        self->mHolder->mFlags |= 1;
        self->mHolder = NULL;
        self->mHeldFlags &= ~kHeldEnds;
    }
    GuardDo(self, GuardFalls);
}

/* He goes along with them, as steep as the ground is between the two. */
static s32 GuardStayInHands(JailGuard* self, s32 frames) {
    Control* control = &self->mControl;
    Control* holder;
    s32 lies, found;
    f32 up;
    Vec4 to;
    Vec4 at;

    GuardDraggedPlace(self, &to);
    switch (self->mMotion) {
    case kMotionTakenFrontFaceDown:
    case kMotionTakenFaceDown:
    case kMotionDraggedFaceDown:
        lies = 1;
        break;
    case kMotionTakenFront:
    case kMotionDragged:
        lies = 2;
        break;
    case kMotionTaken:
    case kMotionDraggedFront:
    default:
        lies = 0;
        break;
    }
    switch (self->mMotion) {
    case kMotionDraggedFaceDown:
        control->mTurn.y = control->mRotation.y = self->mHolder->mControl->mRotation.y + 0x800;
        break;
    case kMotionDraggedFront:
    case kMotionDragged:
        control->mTurn.y = control->mRotation.y = self->mHolder->mControl->mRotation.y;
        break;
    }
    if (frames < 0) {
        frames = 0;
    }
    at.x = EaseFIn(control->mPosition.x, to.x, frames);
    at.z = EaseFIn(control->mPosition.z, to.z, frames);
    control->mStep.x += at.x - control->mPosition.x;
    control->mStep.z += at.z - control->mPosition.z;
    if (control->mFlags & 2) {
        holder = self->mHolder->mControl;
        up = fn_7F1736F0(&control->mPosition, control->mMap, control->xc0_, control->xb4_) - holder->mGround;
        if (up > 0.0f) {
            if (up > 450.0f) {
                up = 450.0f;
            }
            switch (lies) {
            case 0:
                to.y += up / 2.0f;
                control->mTurn.x = (s32)(-384.0f * (up / 450.0f));
                break;
            case 1:
                to.y += up / 2.0f;
                control->mTurn.x = (s32)(384.0f * (up / 450.0f));
                break;
            default:
                to.y += up;
                control->mTurn.x = (s32)(2.0f * (-384.0f * (up / 450.0f)));
                break;
            }
        } else {
            control->mRotation.x = (s32)EaseFIn(control->mRotation.x, 0.0f, frames);
        }
        at.y = EaseFIn(control->mPosition.y, to.y, frames);
        if (fn_7F10B744(control->mMap, &at, &control->mPosition, 0xF, 0x20, 0x20)) {
            GuardSlipsAway(self);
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

static Vec4 sDraggedPlaces[4] = {{0.0f, -382.115f, 422.438f, 0.0f},
                             {0.0f, -113.487f, 291.057f, 0.0f},
                             {0.0f, -294.03f, 463.501f, 0.0f},
                             {-35.0f, 0.0f, 372.0f, 0.0f}};

static void GuardDraggedPlace(JailGuard* self, Vec4* to) {
    Vec4 way;
    Vec4 at;
    Vec4* offset;
    Control* control = self->mHolder->mControl;

    at = control->mPosition;
    TransformMake(&at, &control->mRotation);
    if (self->mHeldFlags & kHeldFront) {
        if (self->mIsOnBack == 0) {
            offset = &sDraggedPlaces[1];
        } else {
            offset = &sDraggedPlaces[3];
        }
    } else {
        if (self->mIsOnBack == 0) {
            offset = &sDraggedPlaces[0];
        } else {
            offset = &sDraggedPlaces[2];
        }
    }
    TransformPoints(offset, to, 1);
    KEEP_OFF_WALLS(self, &at, to);
}

/* Snake has him by the neck and chokes him, */
static void GuardIsChoked(JailGuard* self, s32 time) {
    fn_7F0A90A8(self);
    fn_7F0A91B4(self);
    self->mHurtKind = 1;
    if (time == 0) {
        GuardMotionNow(self, kMotionChoked, 40);
        if (fn_800516D4(0x74D, 0x74D, 12, 0, 0, 3)) {
            fn_800516D4(0x74D, 0x74D, 2, 24, 0, 3);
        }
        SoundPlayAt(0x74D, &self->mControl.mPosition, 1);
    }
    if (GuardFollowHold(self)) {
        return;
    }
    if (GuardBreaksFree(self)) {
        return;
    }
    if (MOTION_ENDED(self)) {
        GuardDo(self, GuardIsHeld);
    } else {
        GuardStayInArms(self);
    }
}

/* only holds him, */
static void GuardIsHeld(JailGuard* self, s32 time) {
    fn_7F0A90A8(self);
    fn_7F0A91B4(self);
    self->mHurtKind = 1;
    if (time == 0) {
        GuardMotionNow(self, kMotionHeld, 40);
    }
    if (GuardFollowHold(self)) {
        return;
    }
    if (GuardBreaksFree(self)) {
        return;
    }
    if (time > 180 && self->mStamina > 0 && self->mWake > 0) {
        GuardDo(self, GuardStruggles);
    } else {
        GuardStayInArms(self);
    }
}

/* until he struggles free. */
static void GuardStruggles(JailGuard* self, s32 time) {
    fn_7F0A90A8(self);
    fn_7F0A91B4(self);
    self->mHurtKind = 1;
    if (time == 0) {
        GuardMotionNow(self, kMotionStruggles, 40);
    }
    if (GuardFollowHold(self)) {
        return;
    }
    if (GuardBreaksFree(self)) {
        return;
    }
    GuardStayInArms(self);
    if (time == 120) {
        self->mHolder->mFlags |= 0x20001;
        self->mHolder = NULL;
        self->mHeldFlags = 0;
        GuardDo(self, GuardGotFree);
    }
}

static void GuardGotFree(JailGuard* self, s32 time) {
    fn_7F0A90A8(self);
    fn_7F0A91B4(self);
    self->mHurtKind = 1;
    if (time == 0) {
        GuardMotionNow(self, kMotionGotFree, 40);
    }
    if (GuardFollowHold(self)) {
        return;
    }
    if (MOTION_ENDED(self)) {
        if (self->mGoalDistance > 500) {
            GuardDo(self, GuardGoesBack);
        } else {
            GuardDo(self, GuardStands);
        }
    }
}

static void GuardIsLetGo(JailGuard* self, s32 time) {
    fn_7F0A90A8(self);
    fn_7F0A91B4(self);
    self->mHurtKind = 1;
    if (time == 0) {
        GuardMotionNow(self, kMotionLetGo, 40);
    }
    if (GuardFollowHold(self)) {
        return;
    }
    if (MOTION_ENDED(self)) {
        if (self->mGoalDistance > 500) {
            GuardDo(self, GuardGoesBack);
        } else {
            GuardDo(self, GuardStands);
        }
    }
}

/* He was choked until he is out, or dead. */
static void GuardSinksDown(JailGuard* self, s32 time) {
    self->mHurtKind = 9;
    fn_7F0A9010(self);
    SHAKE_NEAR_GROUND(self, &self->mControl);
    if (time == 0) {
        GuardMotion(self, self->mDamage.mLife > 0 ? kMotionSinks : kMotionSinksDead, 40);
        if (self->mHolder != NULL) {
            self->mHolder->mFlags |= 0x20001;
            self->mHolder = NULL;
        }
        self->mHeldFlags = 0;
    }
    if (MOTION_ENDED(self) || lbl_805594C0 == 2) {
        GuardDo(self, GuardLies);
    }
}

static Vec4 sHeldAt = {12.2626f, 24.601f, 219.95f, 0.0f};

/* He goes along with the one who holds him, but not through walls. */
static void GuardStayInArms(JailGuard* self) {
    Vec4 way;
    Vec4 to;
    Vec4 at;
    Control* control = self->mHolder->mControl;

    at = control->mPosition;
    TransformMake(&at, &control->mRotation);
    TransformPoints(&sHeldAt, &to, 1);
    at.y = control->x38_[1] + control->x38_[0];
    KEEP_OFF_WALLS(self, &at, &to);
    self->mControl.mTurn.y = self->mHolder->mControl->mRotation.y;
    self->mControl.mStep.x += to.x - self->mControl.mPosition.x;
    self->mControl.mStep.z += to.z - self->mControl.mPosition.z;
    self->mControl.mPosition.y = EaseFIn(self->mControl.mPosition.y, to.y, 0);
}

/* Snake does something else with him than before: 1. */
static s32 GuardFollowHold(JailGuard* self) {
    if (self->mHeldFlags & 0x1000) {                /* chokes him again */
        self->mStamina -= 11;
        self->mHeldFlags &= ~0x1000;
        GuardDo(self, GuardIsChoked);
        self->mTargets[0].mHit &= ~2LL;
        return 1;
    }
    if (self->mHeldFlags & kHeldEnds) {
        if (self->mHolder != NULL) {
            self->mHolder->mFlags |= 1;
            self->mHolder = NULL;
        }
        self->mHeldFlags = 0;
        fn_7F0A9010(self);
        if (self->mStamina > 0) {
            GuardDo(self, GuardIsLetGo);
        } else {
            GuardDo(self, GuardSinksDown);
        }
        self->mTargets[0].mHit &= ~2LL;
        return 1;
    }
    if (self->mHeldFlags & kHeldThrown) {           /* breaks his neck */
        if (self->mHolder != NULL) {
            self->mHolder->mFlags |= 1;
            self->mHolder = NULL;
        }
        self->mHeldFlags = 0;
        fn_7F0A9010(self);
        self->mDamage.mLife = 0;
        gPlayStopWait = 0xFFFF;
        GuardDo(self, GuardSinksDown);
        self->mTargets[0].mHit &= ~2LL;
        return 1;
    }
    if (self->mHeldFlags & 0x8000) {                /* throws him */
        self->mStamina -= 34;
        if (self->mHolder != NULL) {
            self->mHolder->mFlags |= 0x20001;
            self->mHolder = NULL;
        }
        self->mHeldFlags = 0;
        GuardDo(self, GuardIsThrown);
        self->mTargets[0].mHit &= ~2LL;
        return 1;
    }
    return 0;
}

static s32 GuardBreaksFree(JailGuard* self) {
    s32 isFree = 0;

    if (self->mHeldFlags & kHeldPulled) {
        self->mHolder->mFlags |= 0x20001;
        self->mHolder = NULL;
        self->mHeldFlags = 0;
        fn_7F0A9010(self);
        GuardDo(self, GuardGotFree);
        isFree = 1;
    }
    return isFree;
}

static void GuardIsThrown(JailGuard* self, s32 time) {
    Control* control = &self->mControl;

    self->mHurtKind = 2;
    fn_7F0A9010(self);
    SHAKE_NEAR_GROUND(self, control);
    if (time == 0) {
        GuardMotion(self, kMotionThrown, 40);
        if (self->mHolder != NULL && self->mHolder->mControl != NULL) {
            control->mTurn.y = self->mHolder->mControl->mRotation.y;
        }
    }
    if (time > 40 && time < 50) {
        fn_7F12AD6C(&self->mBlow, &self->mBlowDamage, &self->mBody, &self->mControl, 1);
    }
    if (time == 50) {
        SoundPlayAt(0x74C, &control->mPosition, 1);
    }
    if (time > 50) {
        if (self->mHolder != NULL) {
            self->mHolder->mFlags |= 1;
            self->mHolder = NULL;
        }
        self->mHeldFlags = 0;
    }
    if (control->mPosition.y - control->mGround < 500.0f) {
        control->mTurn.x = fn_7F12A86C(control, 1000.0f);
    }
    if (MOTION_ENDED(self)) {
        self->mHolder = NULL;
        self->mHeldFlags = 0;
        if (self->mStamina <= 0) {
            SoundPlayAt(0x74E, &control->mPosition, 1);
        }
        GuardDo(self, GuardLies);
    }
}

/* Somebody ran into him. */
static void GuardStaggers(JailGuard* self, s32 time) {
    Control* control = &self->mControl;
    s32 motion, yaw;

    self->mHurtKind = 3;
    fn_7F0A9010(self);
    if (time == 0) {
        yaw = fn_7F17427C(&control->mPosition, &self->mTouch.x80_);
        motion = AngleBetween(control->mTurn.y, yaw) > 0x400 ? kMotionStaggersBack : kMotionStaggers;
        SoundPlayAt(0x74C, &control->mPosition, 1);
        GuardMotionNow(self, motion, 40);
    }
    if (MOTION_ENDED(self)) {
        if (self->mGoalDistance > 500) {
            GuardDo(self, GuardGoesBack);
        } else {
            GuardDo(self, GuardStands);
        }
    }
}
