#include "Game/Watcher.h"

#include "Engine/GameState.h"
#include "Engine/Vector.h"
#include "Game/Control.h"
#include "Game/Ground.h"
#include "Game/MapBoxes.h"
#include "Game/Situation.h"
#include "Game/Status.h"
#include "Runtime/String.h"

/* What the usual guard does during the alarm: he goes to Snake or to the place that the script gave him, shoots, loads, hits when Snake is
 * near, and goes on in his own way when his arms or legs are hurt. When the squad says so he goes for another target (x194_). What the bits
 * and most of the numbers mean is a guess. */

enum {                              /* bones, for a motion */
    kAllBones = 0xFFFFFF
};

enum {                              /* WatcherActs.mOrders here, see Obey */
    kOrderSign = 1,
    kOrderGoggles = 2,
    kOrderWait = 3,
    kOrderAim = 4,
    kOrderHit = 5,
    kOrderShoot = 6,
    kOrderLoad = 7,
    kOrder8 = 8,
    kOrderKick = 9,                 /* in place of kOrderHit with a hurt arm */
    kOrderSurprised = 10,
    kOrderLook = 11,
    kOrderStand = 12
};

enum {                              /* WatcherWork.x308_ */
    kStateGoggles = 0,              /* puts something on first */
    kStateCome = 1,                 /* goes to where Snake is thought to be */
    kStatePost = 2,                 /* goes to his own place, x294_ */
    kStateFight = 3,
    kStateGuard = 4,                /* stands at that place */
    kStateHurt = 5,                 /* kStateFight with hurt arms or legs */
    kState6 = 6,
    kStateOther = 7,                /* goes to the other target */
    kStateFightOther = 8,
    kStateLeave = 9                 /* only the one with x330_ 0x400 */
};

enum {                              /* WatcherWork.x30c_, the step of it */
    kStepGoggles = 0,
    kStepGo = 1,
    kStepClose = 2,
    kStepAim = 3,
    kStepShoot = 4,
    kStepLoad = 5,
    kStepHit = 6,
    kStep7 = 7,
    kStepRetreat = 8,
    kStepWait = 9,
    kStepHelpless = 10,             /* neither leg is well */
    kStepSurprised = 11,            /* Snake turns his back or the like */
    kStepWatch = 12,
    kStepPause = 13,
    kStepAtDoor = 14,
    kStepLeave = 15,
    kStepGone = 16
};

enum {                              /* WatcherHits.xf0e_ */
    kHurtArm = 1, kHurtArms = 3, kHurtLegs = 0xC, kHurtAny = 0xF
};

enum { kSees = 3 };                 /* WatcherThing.mSeen */

enum { kMagazine = 31, kBoxSafe = 0x8E42A8 };       /* the box as in Game/WatcherActor.c */

#define STEP(work, step) ((work)->x30c_ = (step), (work)->x314_ = 0)

static void ActSign(WatcherActs* acts, s32 time) {
    if (time == 0) {
        fn_7F115B94(acts, 0, 0x7E, 0, kAllBones, 40);
        fn_7F12A928(acts, 12, 0x8000);
    }
    if (acts->mBody->mMotion->mLayers->mFlags & 4) {
        acts->xf4c_ = 1;
    }
    if (acts->mBody->mMotion->mLayers->mFlags & 1) {
        fn_7F11599C(acts, fn_7F1263C4);
    }
}

/* Stands and looks to both sides. */
static void ActLook(WatcherActs* acts, s32 time) {
    s32 phase;

    acts->mBody->mFlags |= 1;
    acts->mControl->mStep = lbl_7F493220;
    fn_7F115CE4(acts, 1);
    if (time == 0) {
        fn_7F125F38(acts, 0, acts->mMotion, 0, kAllBones, 40, 3);
    }
    if (acts->mCheck(acts)) {
        return;
    }
    if (acts->mOrders != acts->xfd8_) {
        if (!acts->mObey(acts)) {
            fn_7F11599C(acts, fn_7F1263C4);
        }
        return;
    }
    if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    }
    phase = time % 270;
    if (phase == 0) {
        acts->mAimYaw = acts->mControl->mTurn.y;
    } else if (phase == 90) {
        acts->mAimYaw = acts->mControl->mTurn.y + 0x200;
    } else if (phase == 180) {
        acts->mAimYaw = acts->mControl->mTurn.y - 0x200;
    }
    if (phase == 269) {
        acts->xf4c_ = 1;
    }
}

/* WatcherActs.mObey for all this. */
static s32 Obey(WatcherActs* acts) {
    s32 orders = acts->mOrders;
    s32 motion;

    if (orders == 0) {
        return 0;
    }
    switch (orders) {
    case kOrderSign:
        fn_7F1159D8(acts, ActSign, 0x73, orders);
        break;
    case kOrderAim:
        motion = fn_7F126274(acts);
        fn_7F1159D8(acts, fn_7F1281BC, motion, acts->mOrders);
        break;
    case kOrderWait:
        fn_7F1159D8(acts, fn_7F127290, fn_7F1261DC(acts), orders);
        break;
    case kOrderHit:
        fn_7F1159D8(acts, fn_7F1282B8, 0x57, orders);
        break;
    case kOrderShoot:
        motion = fn_7F126274(acts);
        fn_7F1159D8(acts, fn_7F128510, motion, acts->mOrders);
        break;
    case kOrderLoad:
        fn_7F1159D8(acts, fn_7F128684, acts->mTraits & 0x4000 ? 0x159 : 0x40, orders);
        break;
    case kOrderGoggles:
        fn_7F1159D8(acts, fn_7F127E14, 0x15, orders);
        break;
    case kOrder8:
        fn_7F1159D8(acts, fn_7F12801C, 0xC1, orders);
        break;
    case kOrderKick:
        fn_7F1159D8(acts, fn_7F1284D8, 0xF7, orders);
        break;
    case kOrderSurprised:
        fn_7F1159D8(acts, fn_7F127290, fn_7F1261DC(acts), orders);
        break;
    case kOrderLook:
        fn_7F1159D8(acts, ActLook, fn_7F126174(acts), orders);
        break;
    case kOrderStand:
        fn_7F1159D8(acts, fn_7F128EBC, fn_7F126174(acts), orders);
        break;
    }
    return 1;
}

/* Is he to go for the other target? */
static s32 WantsOther(WatcherWork* work) {
    if ((work->x32c_ & 0x400000) == 0) {
        return 0;
    }
    return (fn_7F16E37C() & 8) != 0;
}

/* What he begins with. */
static void Choose(WatcherWork* work) {
    if ((work->x32c_ & 0x20) && work->mActs->mFace->mGoggles == 1) {
        work->x308_ = kStateGoggles;
        work->x30c_ = kStepGoggles;
    } else if (work->mSnake.mSeen == kSees) {
        if (!(work->x330_ & 0x400)) {
            work->x308_ = kStateFight;
            work->x30c_ = kStepAim;
        } else {
            work->x308_ = kStateLeave;
            work->x30c_ = kStepLeave;
        }
    } else if (WantsOther(work)) {
        work->x308_ = kStateOther;
        work->x30c_ = kStepGo;
        fn_7F12DB14(&work->x194_, &work->mGoal);
    } else if (work->x330_ & 0x400) {
        work->x308_ = kStateLeave;
        work->x30c_ = kStepLeave;
    } else if (work->x2a4_ != 0) {
        work->x308_ = kStatePost;
        work->x30c_ = kStepGo;
        fn_7F12DB54(&work->mGoal, &work->x294_, work->x2a4_);
    } else {
        work->x308_ = kStateCome;
        work->x30c_ = kStepGo;
        fn_7F12D90C(work->mState, &work->mGoal, work->mSquad);
    }
    work->x314_ = 0;
}

/* The next step for one who is hurt. */
static void ChooseHurt(WatcherWork* work) {
    s16 hurt;

    work->x308_ = kStateHurt;
    work->x314_ = 0;
    hurt = work->mActs->xf0e_;
    if ((hurt & kHurtLegs) == kHurtLegs) {
        work->x30c_ = kStepHelpless;
    } else if ((hurt & kHurtArms) == kHurtArms) {
        fn_7F12DA40(work, &work->mGoal);
        work->x30c_ = kStepRetreat;
    } else if (work->x28c_ >= kMagazine) {
        work->x30c_ = kStep7;
    } else if (hurt & kHurtLegs) {
        if (work->mSnake.mSeen == kSees) {
            if (!(hurt & kHurtArm)) {
                work->x30c_ = kStepAim;
            } else {
                work->x30c_ = kStep7;
            }
        } else {
            work->x30c_ = kStep7;
        }
    } else if (hurt & kHurtArm) {
        if (work->mSnake.mSeen == kSees && work->mSnake.mDistance < 1000 && !(hurt & kHurtLegs) && !(gSnakeStatus & 0x620)) {
            STEP(work, kStepHit);
        } else {
            work->x30c_ = kStep7;
        }
    } else if (work->mSnake.mSeen == kSees) {
        work->x30c_ = kStepAim;
    } else {
        work->x30c_ = kStep7;
    }
}

/* 0: Snake has bit 0x800000000 and doesn't look the same way as he. */
static s32 MayShoot(WatcherWork* work) {
    s32 way;

    if (!(gSnakeStatus & 0x800000000LL)) {
        return 1;
    }
    way = AngleWay(gSnakeControl->mRotation.y, work->mControl->mRotation.y);
    if (way > 0x400) {
        return 0;
    }
    return way >= -0x400;
}

static void PutOnGoggles(WatcherWork* work) {
    if (work->x314_ == 0) {
        work->mActs->mOrders = kOrderGoggles;
    }
    if (work->mActs->xf4c_) {
        if (work->mSnake.mSeen == kSees) {
            work->x308_ = kStateFight;
            work->x30c_ = kStepAim;
        } else if (WantsOther(work)) {
            work->x308_ = kStateOther;
            work->x30c_ = kStepGo;
            fn_7F12DB14(&work->x194_, &work->mGoal);
        } else if (work->x2a4_ != 0) {
            work->x308_ = kStatePost;
            work->x30c_ = kStepGo;
            fn_7F12DB54(&work->mGoal, &work->x294_, work->x2a4_);
        } else {
            work->x308_ = kStateCome;
            work->x30c_ = kStepGo;
            fn_7F12D90C(work->mState, &work->mGoal, work->mSquad);
        }
        work->x314_ = 0;
    } else {
        work->mActs->mWantedYaw = work->mSnake.x18_;
        work->x314_++;
    }
}

static void FightAim(WatcherWork* work) {
    work->mActs->mOrders = kOrderAim;
    if (!(work->x330_ & 0x400)) {
        if (!(work->x2ec_ & 2)) {
            if (work->mSnake.mSeen != kSees && work->mSnake.mDistance > 1500) {
                if (WantsOther(work)) {
                    work->x308_ = kStateOther;
                    work->x30c_ = kStepGo;
                    fn_7F12DB14(&work->x194_, &work->mGoal);
                } else if (work->x2a4_ != 0) {
                    fn_7F12DB54(&work->mGoal, &work->x294_, work->x2a4_);
                    if (fn_7F12D00C(&work->mGoal.mAt, &work->mState->mAt, work->mControl->mMap)) {
                        work->x308_ = kStateGuard;
                        work->x30c_ = kStepWait;
                    } else {
                        work->x308_ = kStatePost;
                        work->x30c_ = kStepGo;
                    }
                } else {
                    work->x308_ = kStateCome;
                    work->x30c_ = kStepGo;
                }
                work->x314_ = 0;
                return;
            }
            if (!MayShoot(work)) {
                if (work->x2ec_ & 1) {
                    work->x30c_ = kStepWatch;
                } else {
                    work->x2ec_ |= 1;
                    work->x30c_ = kStepSurprised;
                }
                work->x314_ = 0;
                return;
            }
        }
        if (!(gSnakeStatus & 0x8000)) {
            if (work->mSnake.mDistance < 1000 && !(gSnakeStatus & 0x620) && work->mSnake.mSeen == kSees) {
                work->x2ec_ &= ~2;
                STEP(work, kStepHit);
                return;
            }
            if (work->x314_ > 20) {
                work->x2ec_ &= ~2;
                STEP(work, kStepShoot);
                return;
            }
        }
    }
    work->mActs->mWantedYaw = work->mSnake.x18_;
    work->x314_++;
}

static void GuardWait(WatcherWork* work) {
    if (work->mSnake.mSeen == kSees || work->mSnake.mDistance < 1000) {
        work->mActs->mOrders = kOrderAim;
        work->x308_ = kStateFight;
        STEP(work, kStepAim);
    } else if (WantsOther(work)) {
        work->x308_ = kStateOther;
        work->x30c_ = kStepGo;
        fn_7F12DB14(&work->x194_, &work->mGoal);
        work->x314_ = 0;
    } else {
        work->mActs->mOrders = kOrderWait;
        work->mActs->mWantedYaw = work->mSnake.x18_;
        work->x314_++;
    }
}

static void ComeGo(WatcherWork* work) {
    fn_7F12D90C(work->mState, &work->mGoal, work->mSquad);
    if (fn_7F12D1BC(work->mState, &work->mGoal, work->mControl, work->x314_)) {
        work->mActs->mWantedYaw = work->mGoal.x10_;
        STEP(work, kStepClose);
        return;
    }
    if (WantsOther(work)) {
        work->x308_ = kStateOther;
        work->x30c_ = kStepGo;
        fn_7F12DB14(&work->x194_, &work->mGoal);
        work->x314_ = 0;
        return;
    }
    if (work->mSnake.mSeen >= 2) {
        if (work->mSnake.mSeen == kSees && work->mSnake.mDistance < work->mLookLengths[1] - 4000) {
            work->x308_ = kStateFight;
            STEP(work, kStepAim);
            return;
        }
        work->mActs->mAimAt = gSnakePosition;
        work->x334_ |= 0x400;
    }
    work->mActs->mWantedYaw = work->mGoal.x10_;
    work->x314_++;
}

static void ComeClose(WatcherWork* work) {
    fn_7F12D90C(work->mState, &work->mGoal, work->mSquad);
    if (fn_7F12D2EC(&work->mGoal, &work->mControl->mPosition, 350) < 0) {
        work->x308_ = kStateFight;
        STEP(work, kStepHit);
        return;
    }
    if (work->x314_ & 0x20) {
        work->mState->mPlace = fn_7F1025F8(work->mControl->mMap, &work->mState->mAt, -1);
    }
    if (!fn_7F12B578(work)) {
        STEP(work, kStepGo);
        return;
    }
    if (WantsOther(work)) {
        work->x308_ = kStateOther;
        work->x30c_ = kStepGo;
        fn_7F12DB14(&work->x194_, &work->mGoal);
        work->x314_ = 0;
        return;
    }
    if (work->mSnake.mSeen == kSees) {
        if (work->mSnake.mDistance < work->mLookLengths[1] - 4000) {
            work->x308_ = kStateFight;
            STEP(work, kStepAim);
            return;
        }
        work->mActs->mAimAt = gSnakePosition;
        work->x334_ |= 0x400;
    }
    work->mActs->mWantedYaw = work->mGoal.x10_;
    work->x314_++;
}

static void PostGo(WatcherWork* work) {
    if (fn_7F12D1BC(work->mState, &work->mGoal, work->mControl, work->x314_)) {
        work->mActs->mWantedYaw = work->mGoal.x10_;
        STEP(work, kStepClose);
    } else {
        work->mActs->mWantedYaw = work->mGoal.x10_;
        work->x314_++;
    }
}

static void PostClose(WatcherWork* work) {
    if (!(work->x330_ & 0x400)) {
        if (fn_7F12D2EC(&work->mGoal, &work->mControl->mPosition, 350) < 0) {
            work->x308_ = kStateFight;
            STEP(work, kStepAim);
            return;
        }
    } else {
        work->x308_ = kStateFight;
        STEP(work, kStepAim);
        return;
    }
    work->mActs->mWantedYaw = work->mGoal.x10_;
    work->x314_++;
}

static void SixthClose(WatcherWork* work) {
    if (fn_7F12D2EC(&work->mGoal, &work->mControl->mPosition, 250) < 0) {
        work->x308_ = kStateGuard;
        STEP(work, kStepWait);
    } else {
        work->mActs->mWantedYaw = work->mGoal.x10_;
        work->x314_++;
    }
}

static void FightHit(WatcherWork* work) {
    if (work->x314_ == 0) {
        work->mActs->mOrders = work->mActs->xf0e_ & kHurtArm ? kOrderKick : kOrderHit;
    }
    if (work->mActs->xf4c_) {
        STEP(work, kStepAim);
        return;
    }
    if (work->x314_ < 1) {
        work->mActs->mWantedYaw = work->mGoal.x10_;
    }
    work->x314_++;
}

static void FightSurprised(WatcherWork* work) {
    if (work->x314_ == 0) {
        fn_7F12A928(work->mActs, 12, 0x8000);
    }
    if (work->x314_ > 60) {
        STEP(work, kStepWatch);
    } else {
        work->mActs->mOrders = kOrderSurprised;
        work->mActs->mWantedYaw = work->mSnake.x18_;
        work->x314_++;
    }
}

static void FightWatch(WatcherWork* work) {
    work->mActs->mOrders = kOrderAim;
    if (work->mSnake.mSeen != kSees || MayShoot(work)) {
        if (WantsOther(work)) {
            work->x308_ = kStateOther;
            work->x30c_ = kStepGo;
            fn_7F12DB14(&work->x194_, &work->mGoal);
            work->x314_ = 0;
            return;
        }
        if (work->x2a4_ != 0) {
            fn_7F12DB54(&work->mGoal, &work->x294_, work->x2a4_);
            if (fn_7F12D00C(&work->mGoal.mAt, &work->mState->mAt, work->mControl->mMap)) {
                work->x308_ = kStateGuard;
                work->x30c_ = kStepWait;
            } else {
                work->x308_ = kStatePost;
                work->x30c_ = kStepGo;
            }
        } else {
            work->x308_ = kStateCome;
            work->x30c_ = kStepGo;
        }
        work->x314_ = 0;
        return;
    }
    if (work->mSnake.mDistance < 1000 && !(gSnakeStatus & 0x620)) {
        STEP(work, kStepHit);
        return;
    }
    work->mActs->mWantedYaw = work->mSnake.x18_;
    work->x314_++;
}

static void FightShoot(WatcherWork* work) {
    if (work->x28c_ >= kMagazine) {
        if (work->mActs->xf0e_ & kHurtArms) {
            ChooseHurt(work);
        } else {
            STEP(work, kStepLoad);
        }
        return;
    }
    if (work->x314_ % 4 == 0 && !(work->x330_ & 0x400)) {
        if (rand() % 3 == 0) {
            work->mActs->mOrders = kOrderAim;
            STEP(work, kStepAim);
            return;
        }
        work->mActs->mOrders = kOrderShoot;
        work->x28c_++;
    } else {
        work->mActs->mOrders = kOrderAim;
    }
    work->mActs->mWantedYaw = work->mSnake.x18_;
    work->x314_++;
}

static void FightLoad(WatcherWork* work) {
    if (work->x314_ == 0) {
        work->mActs->mOrders = kOrderLoad;
        work->x28c_ = 0;
    }
    if (work->mActs->xf4c_) {
        STEP(work, kStepAim);
    } else {
        work->mActs->mWantedYaw = work->mSnake.x18_;
        work->x314_++;
    }
}

static void HurtAim(WatcherWork* work) {
    work->mActs->mOrders = kOrderAim;
    if (work->mSnake.mSeen != kSees) {
        ChooseHurt(work);
        return;
    }
    if (work->mSnake.mDistance < 1000 && !(work->mActs->xf0e_ & kHurtLegs) && !(gSnakeStatus & 0x620)) {
        STEP(work, kStepHit);
        return;
    }
    if (work->x314_ > 20) {
        if (!(work->mActs->xf0e_ & kHurtArm)) {
            STEP(work, kStepShoot);
            return;
        }
        ChooseHurt(work);
    }
    work->mActs->mWantedYaw = work->mSnake.x18_;
    work->x314_++;
}

static void HurtSeventh(WatcherWork* work) {
    work->mActs->mOrders = kOrder8;
    if (work->mActs->xf4c_) {
        work->mActs->mOrders = 0;
        Choose(work);
    } else {
        work->x314_++;
    }
}

static void HurtRetreat(WatcherWork* work) {
    fn_7F12DA40(work, &work->mGoal);
    if (fn_7F12D1BC(work->mState, &work->mGoal, work->mControl, work->x314_)) {
        STEP(work, kStep7);
    } else {
        work->mActs->mWantedYaw = work->mGoal.x10_;
        work->x314_++;
    }
}

static void HurtHelpless(WatcherWork* work) {
    work->x314_++;
}

static void HurtWait(WatcherWork* work) {
    if (work->x314_ > 60) {
        ChooseHurt(work);
        return;
    }
    if (!(work->mActs->xf0e_ & kHurtArm)) {
        work->mActs->mOrders = kOrderWait;
        work->mActs->mWantedYaw = work->mSnake.x18_;
    }
    work->x314_++;
}

static void OtherGo(WatcherWork* work) {
    s32 way;

    fn_7F12DB14(&work->x194_, &work->mGoal);
    way = fn_7F12D240(work->mState, &work->mGoal, work->mControl, work->x314_);
    if (way < 0) {
        if (way == -2) {
            work->x308_ = kStateFightOther;
            work->x30c_ = kStepAim;
        } else {
            work->mActs->mWantedYaw = work->mGoal.x10_;
            work->x30c_ = kStepClose;
        }
        work->x314_ = 0;
        return;
    }
    if (work->mSnake.mSeen == kSees && (work->mSnake.mDistance < 1000 || !(fn_7F16F600(work->x130_, work->x132_) & 0x2000))) {
        work->x320_ |= 0x2000;
        work->mActs->mOrders = kOrderAim;
        work->x308_ = kStateFight;
        STEP(work, kStepAim);
        return;
    }
    if (work->x194_.mSeen >= kSees) {
        work->x2ec_ |= 2;
        work->x308_ = kStateFightOther;
        STEP(work, kStepAim);
        return;
    }
    work->mActs->mWantedYaw = work->mGoal.x10_;
    work->x314_++;
}

static void OtherClose(WatcherWork* work) {
    fn_7F12DB14(&work->x194_, &work->mGoal);
    if (fn_7F12D0BC(work->mGoal.mPlace)) {
        work->x308_ = kStateFightOther;
        STEP(work, kStepAim);
        return;
    }
    if (fn_7F12D2EC(&work->mGoal, &work->mControl->mPosition, 350) < 0) {
        work->x2ec_ |= 2;
        work->x308_ = kStateFightOther;
        STEP(work, kStepHit);
        return;
    }
    if (work->x314_ & 0x20) {
        work->mState->mPlace = fn_7F1025F8(work->mControl->mMap, &work->mState->mAt, -1);
    }
    if (!fn_7F12B578(work)) {
        STEP(work, kStepGo);
        return;
    }
    if (work->mSnake.mSeen == kSees) {
        work->mActs->mOrders = kOrderAim;
        work->x308_ = kStateFight;
        STEP(work, kStepAim);
        return;
    }
    if (work->x194_.mSeen == kSees) {
        work->x2ec_ |= 2;
        work->x308_ = kStateFightOther;
        STEP(work, kStepAim);
        return;
    }
    work->mActs->mWantedYaw = work->mGoal.x10_;
    work->x314_++;
}

/* kStateFight's steps for the other target. */
static void OtherAim(WatcherWork* work) {
    work->x334_ |= 0x4000;
    work->mActs->mOrders = kOrderAim;
    work->mActs->mAimAt = *work->x194_.mAt;
    if (!(work->x2ec_ & 2)) {
        if (work->x314_ > 30 && work->x194_.mSeen != kSees && ZoneMarkedOnWay(work->mControl->mPlace, *work->x194_.mPlace) < 0) {
            work->x308_ = kStateOther;
            STEP(work, kStepGo);
            return;
        }
        if (work->x314_ > 40 && work->mSnake.mSeen == kSees) {
            work->x2ec_ |= 2;
            work->mActs->mOrders = kOrderAim;
            work->x308_ = kStateFight;
            STEP(work, kStepAim);
            return;
        }
    }
    if (!(gSnakeStatus & 0x8000)) {
        if (work->x194_.mDistance < 1000) {
            work->x2ec_ &= ~2;
            STEP(work, kStepHit);
            return;
        }
        if (work->x314_ > 60) {
            work->x2ec_ &= ~2;
            STEP(work, kStepShoot);
            return;
        }
    }
    work->mActs->mWantedYaw = work->x194_.x18_;
    work->x314_++;
}

static void OtherShoot(WatcherWork* work) {
    work->x334_ |= 0x4000;
    work->mActs->mAimAt = *work->x194_.mAt;
    if (work->x28c_ >= kMagazine) {
        if (work->mActs->xf0e_ & kHurtArms) {
            ChooseHurt(work);
        } else {
            STEP(work, kStepLoad);
        }
        return;
    }
    if (work->x314_ % 4 == 0) {
        if (rand() % 3 == 0) {
            work->mActs->mOrders = kOrderAim;
            STEP(work, kStepAim);
            return;
        }
        work->mActs->mOrders = kOrderShoot;
        work->x28c_++;
    } else {
        work->mActs->mOrders = kOrderAim;
    }
    work->mActs->mWantedYaw = work->x194_.x18_;
    work->x314_++;
}

static void OtherLoad(WatcherWork* work) {
    work->x334_ |= 0x4000;
    work->mActs->mAimAt = *work->x194_.mAt;
    if (work->x314_ == 0) {
        work->mActs->mOrders = kOrderLoad;
        work->x28c_ = 0;
    }
    if (work->mActs->xf4c_) {
        STEP(work, kStepAim);
    } else {
        work->mActs->mWantedYaw = work->x194_.x18_;
        work->x314_++;
    }
}

static void OtherPause(WatcherWork* work) {
    work->mActs->mOrders = kOrderAim;
    if (work->x314_ > 180) {
        STEP(work, kStepAim);
        return;
    }
    if (work->mSnake.mSeen == kSees) {
        work->mActs->mOrders = kOrderAim;
        work->x308_ = kStateFight;
        STEP(work, kStepAim);
        return;
    }
    work->mActs->mWantedYaw = work->mSnake.x18_;
    work->x314_++;
}

static void Goggles(WatcherWork* work) {
    switch (work->x30c_) {
    case kStepGoggles:
        PutOnGoggles(work);
        break;
    }
}

static void Come(WatcherWork* work) {
    switch (work->x30c_) {
    case kStepGo:
        ComeGo(work);
        break;
    case kStepClose:
        ComeClose(work);
        break;
    }
}

/* The one with x330_ 0x400 runs to a door and shuts himself in. */
static void ToDoor(WatcherWork* work) {
    if (work->x314_ == 0) {
        if ((s8)fn_7F13AE9C()) {
            work->mActs->mOrders = kOrderStand;
            STEP(work, kStepAtDoor);
            return;
        }
        fn_7F13AEC8(work, work->x30c_);
    } else if (fn_7F12D1BC(work->mState, &work->mGoal, work->mControl, work->x314_)) {
        fn_7F13AFA8(1);
        STEP(work, kStepAtDoor);
    }
    work->mActs->mWantedYaw = work->mGoal.x10_;
    work->x314_++;
}

static void Hide(WatcherWork* work) {
    switch (work->x30c_) {
    case kStepRetreat:
        ToDoor(work);
        break;
    case kStepAtDoor:
        fn_7F13C4D4(work);
        break;
    }
}

static void LeaveGo(WatcherWork* work) {
    if (work->x314_ == 0) {
        fn_7F13AF3C(work, work->x30c_);
    } else if (fn_7F12D1BC(work->mState, &work->mGoal, work->mControl, work->x314_)) {
        work->x308_ = kStateFight;
        STEP(work, kStepAim);
    }
    work->mActs->mWantedYaw = work->mGoal.x10_;
    work->x314_++;
}

static void LeaveGone(WatcherWork* work) {
    work->x314_++;
}

static void Leave(WatcherWork* work) {
    switch (work->x30c_) {
    case kStepLeave:
        LeaveGo(work);
        break;
    case kStepGone:
        LeaveGone(work);
        break;
    }
}

static void Post(WatcherWork* work) {
    switch (work->x30c_) {
    case kStepGo:
        PostGo(work);
        break;
    case kStepClose:
        PostClose(work);
        break;
    }
    if (work->x330_ & 0x400) {
        return;
    }
    if (work->mSnake.mSeen == kSees && !(gSnakeStatus & 0x1000) &&
        (work->mSnake.mDistance < 1000 || !(fn_7F16F600(work->x130_, work->x132_) & 0x2000))) {
        work->x320_ |= 0x2000;
        work->x308_ = kStateFight;
        STEP(work, kStepAim);
        return;
    }
    if (WantsOther(work)) {
        work->x308_ = kStateOther;
        work->x30c_ = kStepGo;
        fn_7F12DB14(&work->x194_, &work->mGoal);
        work->x314_ = 0;
    }
}

static void Sixth(WatcherWork* work) {
    switch (work->x30c_) {
    case kStepClose:
        SixthClose(work);
        break;
    }
    if (WantsOther(work)) {
        work->x308_ = kStateOther;
        work->x30c_ = kStepGo;
        fn_7F12DB14(&work->x194_, &work->mGoal);
        work->x314_ = 0;
    } else if (work->mSnake.mSeen == kSees) {
        work->x308_ = kStateFight;
        STEP(work, kStepAim);
    }
}

static void Fight(WatcherWork* work) {
    work->x320_ |= 0x2000;
    switch (work->x30c_) {
    case kStepAim:
        FightAim(work);
        break;
    case kStepShoot:
        FightShoot(work);
        break;
    case kStepLoad:
        FightLoad(work);
        break;
    case kStepHit:
        FightHit(work);
        break;
    case kStepSurprised:
        FightSurprised(work);
        break;
    case kStepWatch:
        FightWatch(work);
        break;
    }
}

static void StandGuard(WatcherWork* work) {
    switch (work->x30c_) {
    case kStepWait:
        GuardWait(work);
        break;
    }
}

static void FightHurt(WatcherWork* work) {
    switch (work->x30c_) {
    case kStepWait:
        HurtWait(work);
        break;
    case kStepAim:
        HurtAim(work);
        break;
    case kStepShoot:
        FightShoot(work);
        break;
    case kStepLoad:
        FightLoad(work);
        break;
    case kStepHit:
        FightHit(work);
        break;
    case kStep7:
        HurtSeventh(work);
        break;
    case kStepRetreat:
        HurtRetreat(work);
        break;
    case kStepHelpless:
        HurtHelpless(work);
        break;
    }
}

static void ToOther(WatcherWork* work) {
    switch (work->x30c_) {
    case kStepGo:
        OtherGo(work);
        break;
    case kStepClose:
        OtherClose(work);
        break;
    }
}

static void FightOther(WatcherWork* work) {
    switch (work->x30c_) {
    case kStepAim:
        OtherAim(work);
        break;
    case kStepShoot:
        OtherShoot(work);
        break;
    case kStepLoad:
        OtherLoad(work);
        break;
    case kStepHit:
        FightHit(work);
        break;
    case kStepPause:
        OtherPause(work);
        break;
    }
}

void fn_7F1582A8(WatcherWork* work) {
    switch (work->x308_) {
    case kStateGoggles:
        Goggles(work);
        break;
    case kStateCome:
        Come(work);
        break;
    case kStatePost:
        Post(work);
        break;
    case kState6:
        Sixth(work);
        break;
    case kStateFight:
        Fight(work);
        break;
    case kStateGuard:
        StandGuard(work);
        break;
    case kStateHurt:
        FightHurt(work);
        break;
    case kStateOther:
        ToOther(work);
        break;
    case kStateFightOther:
        FightOther(work);
        break;
    }
    if (work->mSnake.mSeen == kSees) {
        work->mAlarm = 0x400;
        fn_7F16E364(1);
    }
    if (work->mNoticed & 0x1800) {
        work->mAlarm = 0x400;
        if (!(fn_7F16E37C() & 3)) {
            fn_7F1701B4(&gNoisePlace, gNoiseMap);
        }
    }
    if (work->x324_ & 0x40) {
        work->x318_++;
        if (work->x318_ > 60) {
            work->x318_ = 0;
            work->x324_ &= ~0x40;
        }
    }
}

void fn_7F1583C4(WatcherWork* work) {
    switch (work->x308_) {
    case kStateGoggles:
        Goggles(work);
        break;
    case kStateCome:
        Hide(work);
        break;
    case kStateLeave:
        Leave(work);
        break;
    case kStatePost:
        Post(work);
        break;
    case kState6:
        Sixth(work);
        break;
    case kStateFight:
        Fight(work);
        break;
    case kStateGuard:
        StandGuard(work);
        break;
    case kStateHurt:
        FightHurt(work);
        break;
    }
    if (work->mSnake.mSeen == kSees) {
        work->mAlarm = 0x400;
    }
    if (work->mNoticed & 0x1800) {
        work->mAlarm = 0x400;
    }
    if (work->x324_ & 0x40) {
        work->x318_++;
        if (work->x318_ > 60) {
            work->x318_ = 0;
            work->x324_ &= ~0x40;
        }
    }
}

void fn_7F1584AC(WatcherWork* work) {
    if (work->x330_ & 0x400) {
        work->x254_ = 0;
        work->mActs->mObey = Obey;
        work->mActs->mWantedYaw = -1;
        work->mActs->mOrders = kOrderWait;
        work->mActs->xfd8_ = -1;
        work->x304_ = 1;
        Choose(work);
        work->x2ec_ = 0;
        work->x314_ = 0;
        work->x318_ = 0;
        work->mActs->xf4e_ = kGoesRunning;
        if (MapBoxHolds(work->mControl->mMap, &work->mControl->mPosition, kBoxSafe)) {
            work->x308_ = kStateCome;
            work->x30c_ = kStepRetreat;
        }
    } else {
        work->x254_ = 0;
        work->mActs->mObey = Obey;
        work->mActs->mWantedYaw = -1;
        work->mActs->mOrders = kOrderWait;
        work->mActs->xfd8_ = -1;
        work->x304_ = 1;
        if (work->mActs->xf0e_ & kHurtAny) {
            work->x308_ = kStateHurt;
            work->x30c_ = kStepWait;
        } else {
            if (work->x2a4_ == 0) {
                fn_7F129D8C(work->mControl, lbl_80580B20, 8);
            }
            Choose(work);
        }
        work->x2ec_ = 0;
        work->x314_ = 0;
        work->x318_ = 0;
        work->mActs->xf4e_ = kGoesRunning;
        work->x324_ = 0;
        fn_7F16DD8C(work);
    }
}

void fn_7F158628(WatcherWork* work) {
    s32 place;

    if (work->x330_ & 0x400) {
        return;
    }
    work->x254_ = 0;
    work->mActs->mObey = Obey;
    work->mActs->mWantedYaw = -1;
    work->mActs->mOrders = 0;
    work->mActs->xfd8_ = -1;
    work->x304_ = 1;
    if (work->mActs->xf0e_ & kHurtAny) {
        work->x308_ = kStateHurt;
        STEP(work, kStepWait);
    } else {
        if (work->x2a4_ != 0) {
            place = fn_7F1025F8(work->x2a4_, &work->x294_, -1);
        } else {
            place = lbl_80580B20;
        }
        fn_7F129D8C(work->mControl, place, 8);
        Choose(work);
    }
    work->x2ec_ = 0;
    work->x314_ = 0;
    work->x318_ = 0;
    work->mActs->xf4e_ = kGoesRunning;
    work->x324_ = 0;
}
