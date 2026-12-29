#include "Game/Watcher.h"

#include "Engine/GameState.h"
#include "Engine/Vector.h"
#include "Game/Control.h"
#include "Game/Effects.h"
#include "Game/HeadMarks.h"
#include "Game/Meryl.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"

/* Snake holds a guard up from behind: he raises his hands, and while Snake stays behind him or walks round him he does what he is told,
 * even shakes out his pockets or his dog tag. When Snake has gone he looks round and reports it. WatcherWork.x308_ = 14 in the files that
 * call this. What the steps and orders show is mostly a guess. */

enum {                              /* bones, for a motion */
    kAllBones = 0xFFFFFF
};

enum {
    kMotionEnds = 4                 /* MotionLayer.mFlags */
};

enum {                              /* WatcherActs.mOrders here */
    kOrderFreeze = 1,
    kOrderAim = 2,
    kOrderHandsUp = 3,
    kOrderHandsUpTag = 4,           /* the same, and his dog tag is seen */
    kOrderHandsDown = 5,
    kOrderRadio = 6,
    kOrderSpeak = 7,
    kOrderHurt = 8,                 /* a hand goes to his arm */
    kOrderShout = 9,
    kOrderStand = 10,
    kOrderLook = 11,
    kOrderRecover = 12,
    kOrderObey = 13,
    kOrderShake = 14,
    kOrderTurnRound = 15,
    kOrderRefuse = 16,
    kOrderDrawGun = 17,
    kOrderShoot = 18
};

enum {                              /* WatcherWork.x30c_, the step he is at */
    kStepSurprise = 1,
    kStepRaiseHands = 2,
    kStepHandsUp = 3,
    kStepHandsDown = 4,             /* Snake hasn't been there for a while */
    kStepRadio = 5,                 /* takes up his radio */
    kStepRadioFails = 6,
    kStepReport = 7,
    kStepMessenger = 8,             /* goes to report it himself, */
    kStepMessengerNear = 9,
    kStepMessengerSpeaks = 10,
    kStepNoRadio = 11,              /* or doesn't at all */
    kStepRecover = 12,
    kStepGo = 13,
    kStepObey = 14,
    kStepDone = 15,
    kStepShake = 16,
    kStepGoRecover = 17,
    kStepLook = 18,
    kStepStartled = 19,
    kStepTurnRound = 20,
    kStepLookRound = 21,
    kStepRefuse = 22,
    kStepDrawGun = 23,
    kStepShoot = 24,
    kStepSurprise2 = 25             /* those with 0x400 in x330_ begin here */
};

enum {
    kHeldUp = 0x200                 /* WatcherWork.x254_ */
};

enum {                              /* gSnakeStatus */
    kSnakeAims = 0x800              /* a guess */
};

#define kSnakeIsHidden 0x4000000000000000LL     /* a guess */

#define STEP(work, step) ((work)->x30c_ = (step), (work)->x314_ = 0)


/* Stands with his hands up, */
static void ActHandsUp(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 0x4000000080001LL);
    if (time == 0) {
        fn_7F125F38(acts, 0, 8, 0, kAllBones, 40, 4);
        acts->mFace->mStars = 2;
    }
    if (acts->mCheck(acts)) {
        acts->mFace->mStars = 0;
        return;
    }
    if (acts->mOrders != acts->xfd8_) {
        if (!acts->mObey(acts)) {
            acts->mFace->mStars = 0;
            fn_7F11599C(acts, fn_7F1263C4);
        }
        return;
    }
    if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    }
}

/* and with his dog tag to be seen. */
static void ActHandsUpTag(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 0x4000000080001LL);
    if (time == 0) {
        fn_7F125F38(acts, 0, 8, 0, kAllBones, 40, 4);
        if (acts->mTagPocket.mCount == 0) {
            acts->mFace->mTagIsShown = 1;
        }
        acts->mFace->mStars = 2;
    }
    if (acts->mCheck(acts)) {
        acts->mFace->mStars = 0;
        acts->mFace->mTagIsShown = 0;
        acts->mNumbers[1] = -1;
        return;
    }
    if (acts->mOrders != acts->xfd8_) {
        if (!acts->mObey(acts)) {
            fn_7F11599C(acts, fn_7F1263C4);
        }
        acts->mFace->mStars = 0;
        acts->mFace->mTagIsShown = 0;
        return;
    }
    if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    }
}

static void ActHandsDown(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 0x4000000000001LL);
    if (time < 95) {
        fn_7F115CE4(acts, 0x80000);
    }
    if (time == 0) {
        fn_7F125F38(acts, 0, acts->mMotion, 0, kAllBones, 40, 3);
        acts->mFace->mStars = 2;
    }
    if (acts->mCheck(acts)) {
        acts->mFace->mStars = 0;
        return;
    }
    if (acts->mOrders != acts->xfd8_) {
        if (!acts->mObey(acts)) {
            acts->mFace->mStars = 0;
            fn_7F11599C(acts, fn_7F1263C4);
        }
        return;
    }
    if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    }
}

static void ActFreeze(WatcherActs* acts, s32 time) {
    if (time == 0) {
        fn_7F125F38(acts, 0, acts->mMotion, 0, kAllBones, 40, 3);
        acts->mFace->mStars = 2;
    }
    if (acts->mCheck(acts)) {
        acts->mFace->mStars = 0;
        return;
    }
    if (acts->mOrders != acts->xfd8_ && acts->mObey(acts)) {
        acts->mFace->mStars = 0;
        return;
    }
    if (acts->mBody->mMotion->mLayers->mFlags & kMotionEnds) {
        acts->xf4c_ = 1;
        acts->mFace->mStars = 0;
        fn_7F11599C(acts, fn_7F1263C4);
    } else if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    }
}

static void ActObey(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 0x4000000080001LL);
    if (time == 0) {
        fn_7F125F38(acts, 0, acts->mMotion, 0, kAllBones, 40, 5);
        acts->mFace->mStars = 3;
    }
    if (acts->mCheck(acts)) {
        acts->mFace->mStars = 0;
        return;
    }
    if (acts->mOrders != acts->xfd8_ && acts->mObey(acts)) {
        acts->mFace->mStars = 0;
        return;
    }
    if (acts->mBody->mMotion->mLayers->mFlags & kMotionEnds) {
        acts->xf4c_ = 1;
        acts->mFace->mStars = 0;
        fn_7F11599C(acts, ActHandsUpTag);
    } else if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    }
}

static void ActShake(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 0x4000000080001LL);
    if (time == 0) {
        fn_7F125F38(acts, 0, acts->mMotion, 0, kAllBones, 40, 5);
        acts->mFace->mStars = 2;
    }
    if (acts->mCheck(acts)) {
        acts->mFace->mStars = 0;
        return;
    }
    if (acts->mOrders != acts->xfd8_) {
        if (!acts->mObey(acts)) {
            acts->mFace->mStars = 0;
            fn_7F11599C(acts, fn_7F1263C4);
        }
        return;
    }
    if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    }
}

static void ActTurnRound(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 0x4000000000001LL);
    if (time == 0) {
        fn_7F125F38(acts, 0, acts->mMotion, 0, kAllBones, 40, 3);
        acts->mFace->mStars = 2;
    }
    if (time > 38 && time < 167) {
        fn_7F115CE4(acts, 0x80000);
    }
    if (acts->mCheck(acts)) {
        acts->mFace->mStars = 0;
        return;
    }
    if (acts->mOrders != acts->xfd8_ && acts->mObey(acts)) {
        acts->mFace->mStars = 0;
        return;
    }
    if (acts->mBody->mMotion->mLayers->mFlags & kMotionEnds) {
        acts->xf4c_ = 1;
        acts->mFace->mStars = 0;
        fn_7F11599C(acts, fn_7F1263C4);
    } else if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    }
}

static Vec4 sBlowWay = {0.0f, -100.0f, 100.0f, 0.0f};
static Vec4 sBlowSize = {300.0f, 300.0f, 300.0f, 0.0f};

/* The same for some, who strike out behind them. */
static void ActStrikeBack(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 0x4000000000001LL);
    if (time == 0) {
        fn_7F125F38(acts, 0, acts->mMotion, 0, kAllBones, 40, 3);
        acts->mFace->mStars = 2;
    }
    if (time == 12) {
        fn_7F132C50(acts, 0x200000000LL, 20, &sBlowSize, &sBlowWay);
    }
    if (acts->mCheck(acts)) {
        acts->mFace->mStars = 0;
        return;
    }
    if (acts->mOrders != acts->xfd8_ && acts->mObey(acts)) {
        acts->mFace->mStars = 0;
        return;
    }
    if (acts->mBody->mMotion->mLayers->mFlags & kMotionEnds) {
        acts->xf4c_ = 1;
        acts->mFace->mStars = 0;
        fn_7F11599C(acts, fn_7F1263C4);
    } else if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    }
}

static void ActRefuse(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 0x4000000080001LL);
    if (time == 0) {
        fn_7F125F38(acts, 0, acts->mMotion, 0, kAllBones, 40, 5);
        acts->mFace->mStars = 6;
    }
    if (acts->mCheck(acts)) {
        acts->mFace->mStars = 0;
        return;
    }
    if (acts->mOrders != acts->xfd8_) {
        acts->mFace->mStars = 0;
        if (!acts->mObey(acts)) {
            fn_7F11599C(acts, fn_7F1263C4);
        }
        return;
    }
    if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    }
}

static void ActDrawGun(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 0x4000000000001LL);
    if (time == 0) {
        fn_7F125F38(acts, 0, acts->mMotion, 0x271, kAllBones, 40, 3);
        acts->mFace->mStars = 2;
        ActorLink(acts->mActor, fn_7F227E18(&acts->mBody->mObject->mParts[12].mMatrix));
    }
    if (time < 42) {
        fn_7F115CE4(acts, 0x80000);
    }
    if (acts->mCheck(acts)) {
        acts->mFace->mStars = 0;
        return;
    }
    if (acts->mOrders != acts->xfd8_ && acts->mObey(acts)) {
        acts->mFace->mStars = 0;
        return;
    }
    if (acts->mBody->mMotion->mLayers->mFlags & kMotionEnds) {
        acts->xf4c_ = 1;
        acts->mFace->mStars = 0;
        fn_7F11599C(acts, fn_7F1263C4);
    } else if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    }
}

static void ActShoot(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 0x101);
    acts->mControl->mStep = lbl_7F493220;
    if (time == 0) {
        fn_7F125F38(acts, 0, acts->mMotion, 0, kAllBones, 40, 3);
        fn_7F12BB10(acts, 2, &acts->mAimAt);
        fn_7F115CE4(acts, 0x8000000);
    }
    if (acts->mCheck(acts)) {
        return;
    }
    if (acts->mOrders != acts->xfd8_ && acts->mObey(acts)) {
        return;
    }
    if (acts->mBody->mMotion->mLayers->mFlags & kMotionEnds) {
        acts->xf4c_ = 1;
    }
    if (acts->mBody->mMotion->mLayers->mFlags & 1) {
        fn_7F11599C(acts, fn_7F1263C4);
    } else if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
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
    case kOrderLook:
        fn_7F1159D8(acts, fn_7F127290, fn_7F1261DC(acts), orders);
        break;
    case kOrderFreeze:
        fn_7F1159D8(acts, ActFreeze, fn_7F126174(acts), orders);
        break;
    case kOrderHandsUp:
        fn_7F1159D8(acts, ActHandsUp, 8, orders);
        break;
    case kOrderHandsUpTag:
        fn_7F1159D8(acts, ActHandsUpTag, 8, orders);
        break;
    case kOrderHandsDown:
        fn_7F1159D8(acts, ActHandsDown, 0x26, orders);
        break;
    case kOrderRecover:
        fn_7F1159D8(acts, fn_7F12801C, 0xC1, orders);
        break;
    case kOrderRadio:
        fn_7F1159D8(acts, fn_7F127518, 0x5F, orders);
        break;
    case kOrderHurt:
        fn_7F1159D8(acts, fn_7F127940, 10, orders);
        break;
    case kOrderSpeak:                   /* goes on with what he has begun */
        acts->mMotion = 0x19;
        acts->xfd8_ = acts->mOrders;
        acts->mTime = 600;
        return 0;
    case kOrderShout:
        fn_7F1159D8(acts, fn_7F127290, 0x5D, orders);
        break;
    case kOrderStand:
        fn_7F1159D8(acts, fn_7F128EBC, fn_7F126174(acts), orders);
        break;
    case kOrderObey:
        fn_7F1159D8(acts, ActObey, 9, orders);
        break;
    case kOrderShake:
        fn_7F1159D8(acts, ActShake, 0x25, orders);
        break;
    case kOrderTurnRound:
        if (acts->mTraits & 0x4000) {
            fn_7F1159D8(acts, ActStrikeBack, 0x13F, orders);
        } else {
            fn_7F1159D8(acts, ActTurnRound, 0x3B, orders);
        }
        break;
    case kOrderRefuse:
        fn_7F1159D8(acts, ActRefuse, 0x27, orders);
        break;
    case kOrderDrawGun:
        fn_7F1159D8(acts, ActDrawGun, 0x3B, orders);
        break;
    case kOrderAim:
        motion = fn_7F126274(acts);
        fn_7F1159D8(acts, fn_7F1281BC, motion, acts->mOrders);
        break;
    case kOrderShoot:
        motion = fn_7F126274(acts);
        fn_7F1159D8(acts, ActShoot, motion, acts->mOrders);
        break;
    }
    return 1;
}

/* What ends it: 1: Snake is away or can't threaten him, 2: he sees him or hears something. 0: nothing. */
static s32 IsOver(WatcherWork* work) {
    if (gGameStatus & 1) {
        return 1;
    }
    if (work->mNoticed & 0x10) {
        return 2;
    }
    if (work->x324_ & 0x20) {
        if (work->x186_ == 2) {
            return 2;
        }
        if (work->x186_ == 1) {
            return 2;
        }
    }
    if (work->x186_ == 3) {
        if (work->mSnakeDistance > 4000) {
            return 1;
        }
        if (SnakeStance() == 0) {
            return 1;
        }
        if (SnakeStance() == 12) {
            return 1;
        }
        if (SnakeStance() == 16) {
            return 1;
        }
        if (SnakeStance() == 21) {
            return 1;
        }
        if (SnakeStance() == 10) {
            return 1;
        }
        if (SnakeStance() == 11) {
            return 1;
        }
        if (SnakeStance() == 14) {
            return 1;
        }
        if (SnakeStance() == 17) {
            return 1;
        }
    }
    if (work->mSnakeDistance < 4000 && fn_7F16F2B0() == 4) {
        return 1;
    }
    return 0;
}

/* He wants to report it: by radio, by himself, or not at all. voice: what he says; noticed: bits of x254_ that are done with then. */
static void Report(WatcherWork* work, s32 voice, s32 noticed) {
    work->x2ec_ = voice;
    work->x2f0_ = noticed;
    if (work->x330_ & 0x400) {
        STEP(work, kStepNoRadio);
    } else if ((work->mActs->xf0e_ & 3) == 3 || (work->x324_ & 4)) {
        fn_7F12DA40(work, &work->mGoal);
        work->x324_ |= 0x100;
        work->x30c_ = kStepMessenger;
        work->mActs->xf4e_ = kGoesRunning;
        work->x314_ = 0;
    } else if (fn_7F129390()) {
        STEP(work, kStepNoRadio);
    } else if (work->mActs->mTraits & 0x200000) {
        STEP(work, kStepNoRadio);
    } else if (fn_7F129460(work->mActs)) {
        STEP(work, kStepReport);
    } else {
        work->x320_ |= 8;
        work->x30c_ = kStepRadio;
    }
}

static void StepRadio(WatcherWork* work) {
    work->x320_ |= 8;
    if (work->x314_ == 0) {
        work->mActs->mOrders = kOrderRadio;
    }
    if (work->mActs->xf4c_ == 3) {
        if ((work->mFace.xac_ & 0x10000) || (gGameStatus & 0x10)) {
            work->x30c_ = kStepRadioFails;
        } else {
            work->x30c_ = kStepReport;
        }
        work->x314_ = 0;
    } else {
        work->x314_++;
    }
}

static void StepReport(WatcherWork* work) {
    work->x320_ |= 8;
    if (work->x314_ == 0) {
        work->x318_ = fn_7F16D914(work->x2ec_, work);
        if (work->x318_ < 0) {
            work->x318_ = 240;
        }
        fn_7F129438(work, &work->mControl->mPosition, work->mControl->mMap);
    }
    if (fn_7F129460(work->mActs)) {
        work->mActs->mOrders = kOrderShout;
        if (work->x314_ > work->x318_) {
            work->mActs->mOrders = kOrderSpeak;
            if (WatcherRaisesAlarm(work->x2f0_)) {
                fn_7F16F938(lbl_80571120);
            }
            work->x254_ &= ~work->x2f0_;
            if (work->x2f0_ & 0x220) {
                work->x324_ &= ~0x800;
            }
            STEP(work, kStepDone);
            return;
        }
    } else {
        if (work->x314_ == work->x318_) {
            work->mActs->mOrders = kOrderSpeak;
            if (WatcherRaisesAlarm(work->x2f0_)) {
                fn_7F16F938(lbl_80571120);
            }
        }
        if (work->x314_ < work->x318_) {
            if ((work->mFace.xac_ & 0x10000) || (gGameStatus & 0x10)) {
                fn_7F16DC0C(work);
                STEP(work, kStepRadioFails);
                return;
            }
        }
        if (work->mActs->xf4c_ == 1) {
            if (WatcherRaisesAlarm(work->x2f0_)) {
                fn_7F16F938(lbl_80571120);
            }
            work->x254_ &= ~work->x2f0_;
            if (work->x2f0_ & 0x220) {
                work->x324_ &= ~0x800;
            }
            STEP(work, kStepDone);
            return;
        }
    }
    work->x314_++;
}

static void StepRadioFails(WatcherWork* work) {
    if (work->x314_ == 0) {
        work->mActs->mOrders = kOrderHurt;
    }
    if (work->x314_ == 115) {
        work->x324_ |= 4;
    }
    if (work->mActs->xf4c_ == 1) {
        fn_7F12DA40(work, &work->mGoal);
        work->x30c_ = kStepMessenger;
        work->mActs->xf4e_ = kGoesRunning;
        work->x314_ = 0;
        work->x314_ = 0;
    } else {
        work->x314_++;
    }
}

static void StepMessenger(WatcherWork* work) {
    fn_7F12DA40(work, &work->mGoal);
    if (fn_7F12D1BC(work->mState, &work->mGoal, work->mControl, work->x314_)) {
        if (work->x2ec_ == 0) {
            work->x254_ &= ~work->x2f0_;
            work->x324_ = 0;
            if (work->x2f0_ & 0x220) {
                work->x324_ &= ~0x800;
            }
            STEP(work, kStepDone);
        } else {
            STEP(work, kStepMessengerSpeaks);
        }
    } else {
        work->mActs->mWantedYaw = work->mGoal.x10_;
        work->x314_++;
    }
}

static void StepMessengerNear(WatcherWork* work) {
    if (fn_7F12D2EC(&work->mGoal, &work->mControl->mPosition, 250) < 0) {
        if (work->x2ec_ == 0) {
            work->x254_ &= ~work->x2f0_;
            work->x324_ = 0;
            if (work->x2f0_ & 0x220) {
                work->x324_ &= ~0x800;
            }
            STEP(work, kStepDone);
        } else {
            STEP(work, kStepMessengerSpeaks);
        }
    } else {
        work->mActs->mWantedYaw = work->mGoal.x10_;
        work->x314_++;
    }
}

static void StepMessengerSpeaks(WatcherWork* work) {
    if (work->x314_ == 0) {
        work->mFace.xac_ &= ~0x10000;
        fn_7F12C0EC(work->mActs);
        work->x318_ = fn_7F16D914(0x18A00005, work);
        if (work->x318_ < 0) {
            work->x318_ = 240;
        }
    }
    if (work->x314_ > work->x318_) {
        if (WatcherRaisesAlarm(work->x2f0_)) {
            fn_7F16F938(lbl_80571120);
        }
        work->x254_ &= ~work->x2f0_;
        work->x324_ = 0;
        STEP(work, kStepDone);
    } else {
        work->x314_++;
    }
}

static void StepNoRadio(WatcherWork* work) {
    if (work->x314_ == 0) {
        fn_7F12A928(work->mActs, 12, 0x8001);
    }
    if (work->x314_ > 120) {
        work->x254_ &= ~work->x2f0_;
        if (work->x2f0_ & 0x220) {
            work->x324_ &= ~0x800;
        }
        STEP(work, kStepDone);
    } else {
        work->x314_++;
    }
}

static void StepLook(WatcherWork* work) {
    work->mActs->mOrders = kOrderLook;
    if (work->x314_ == 0) {
        fn_7F12A928(work->mActs, 12, 0x8000);
    }
    if (work->x314_ > 8) {
        Report(work, 0x1C000007, kHeldUp);
        work->x314_ = 0;
    } else {
        work->mActs->mWantedYaw = work->x184_;
        work->x314_++;
    }
}

/* Aims into the zones around, another one every second. */
static void StepLookRound(WatcherWork* work) {
    s32 zone;
    s32 turn;

    work->mActs->mOrders = kOrderLook;
    if (work->x314_ == 200) {
        fn_7F12A928(work->mActs, 12, 0x8001);
    }
    if (work->x314_ % 60 == 0) {
        zone = fn_7F12A774(work->mControl->mPlace & 0xFF, work->x314_ / 60, work->mControl->mMap);
        if (zone != 0xFF) {
            work->mActs->mAimYaw = fn_7F12A818(&work->mControl->mPosition, zone, work->mControl->mMap);
        } else if (work->x314_ < 180) {
            work->x314_ = 180;
        }
    }
    turn = AngleBetween(work->mControl->mTurn.y, work->mActs->mAimYaw);
    if (turn < 0x400) {
        if (turn > 0x400) {             /* never */
            work->mActs->mWantedYaw = work->mActs->mAimYaw;
        }
        work->x334_ |= 0x800;
    } else if (work->x314_ > 180) {
        if (gState->x13e_ == 2) {
            work->x334_ |= 0x400;
        }
    }
    if (work->x314_ > 320) {
        Report(work, 0x1C000007, kHeldUp);
        work->x314_ = 0;
    } else {
        if (work->x314_ < 3) {
            work->mActs->mWantedYaw = work->x184_;
        }
        work->x314_++;
    }
}

static void StepSurprise(WatcherWork* work) {
    if (work->x314_ == 0) {
        fn_7F12A928(work->mActs, 12, 0x8000);
        SoundPlayAt(0x50, &work->mActs->mControl->mPosition, 1);
        work->mActs->mOrders = kOrderFreeze;
        if (!fn_7F129460(work->mActs)) {
            work->x324_ &= ~0x20;
        }
    }
    if (!fn_7F129460(work->mActs) && work->x186_ == 3) {
        work->x324_ |= 0x20;
    }
    if (work->x314_ > 30) {
        if (fn_7F129460(work->mActs)) {
            if ((work->mActs->mTraits & 8) || work->mActs->xf0e_ != 0) {
                work->x30c_ = kStepLookRound;
            } else {
                work->x30c_ = kStepTurnRound;
            }
        } else {
            fn_7F16D01C(0x150, work);
            work->x30c_ = kStepRaiseHands;
        }
        work->x314_ = 0;
    } else {
        work->x314_++;
    }
}

static void StepSurprise2(WatcherWork* work) {
    work->mActs->mOrders = kOrderFreeze;
    work->mActs->mWantedYaw = work->x184_;
    if (work->x314_ == 0) {
        work->mActs->mWantedYaw = work->x184_;
        work->x324_ &= ~0x20;
        SoundPlayAt(0x50, &work->mActs->mControl->mPosition, 1);
    }
    if (work->x186_ == 3) {
        work->x324_ |= 0x20;
    }
    if (work->x314_ == 20) {
        if (!(gSnakeStatus & kSnakeIsHidden)) {
            if (work->x186_ == 3) {
                fn_7F16D090(0x749, work);
            } else {
                fn_7F16D090(0x750, work);
            }
        } else {
            fn_7F16D090(0x74F, work);
        }
    }
    if (work->x314_ == 30) {
        if (!(gSnakeStatus & kSnakeIsHidden)) {
            if (work->x186_ == 3) {
                fn_7F12A928(work->mActs, 12, 0x8000);
                work->mAlarm = 18;
            } else {
                fn_7F12A928(work->mActs, 12, 0x8004);
                work->mAlarm = 8;
            }
        } else {
            fn_7F12A928(work->mActs, 12, 0x8004);
            work->mAlarm = 8;
        }
    }
    if (work->x314_ > 30 && work->x186_ != 3) {
        STEP(work, kStepLookRound);
    } else {
        work->x314_++;
    }
}

static void StepRaiseHands(WatcherWork* work) {
    work->x320_ |= 0x10000;
    work->mActs->mOrders = kOrderHandsUp;
    if (work->x314_ > 60) {
        STEP(work, kStepHandsUp);
    } else {
        work->x314_++;
    }
}

/* 2: Snake, whom he sees, faces him and aims (a guess, by stances and lbl_80580A24); 1: one of his targets has that kind; 0: neither. */
static s32 SnakeThreatens(WatcherWork* work) {
    s32 way;
    u64 kinds;

    if (work->x186_ != 3) {
        return 0;
    }
    way = AngleWay(gSnakeControl->mRotation.y, work->mControl->mRotation.y);
    if ((gSnakeStatus & kSnakeAims) && (SnakeStance() == 5 || SnakeStance() == 6 || SnakeStance() == 7)) {
        if (way > 0x600 || way < -0x600) {
            return 2;
        }
    }
    if (way > 0x538 || way < -0x538) {
        if (lbl_80580A24 == 2 || lbl_80580A24 == 3 || lbl_80580A24 == 4 || lbl_80580A24 == 5 || lbl_80580A24 == 6 || lbl_80580A24 == 7 ||
            lbl_80580A24 == 15 || lbl_80580A24 == 18 || lbl_80580A24 == 19) {
            return 2;
        }
    }
    kinds = work->mActs->mTargets2[0].mKind;
    kinds |= work->mActs->mTargets2[2].mKind;
    if (!(kinds & 0x40000000000LL)) {
        return 0;
    }
    return 1;
}

static void StepObey(WatcherWork* work) {
    if (work->x314_ == 0) {
        fn_7F16D01C(0x154, work);
        work->mActs->mOrders = kOrderObey;
    }
    if (fn_7F12AAE8(work)) {
        work->x324_ &= ~0x20;
    }
    if (work->x186_ == 3) {
        work->x324_ |= 0x20;
    }
    if (work->mActs->xf4c_ != 0) {
        work->mActs->mOrders = kOrderHandsUpTag;
        STEP(work, kStepShake);
    } else {
        work->x314_++;
    }
}

/* His dog tag falls, or what he has in his pocket. */
static void StepShake(WatcherWork* work) {
    work->mActs->mOrders = kOrderShake;
    if (work->x314_ == 30) {
        if (work->mActs->mTag >= 0 && work->mActs->mTagPocket.mCount == 0) {
            fn_7F14B02C(&work->mActs->mTagPocket, &work->mControl->mPosition, work->x32c_, work->mActs->mTag, 1.0f);
            work->mActs->mFace->mTagIsShown = -1;
        } else {
            fn_7F14B18C(&work->mActs->mPocket2, &work->mControl->mPosition, work->x32c_, 1.0f);
        }
    }
    if (fn_7F12AAE8(work)) {
        work->x324_ &= ~0x20;
    }
    if (work->x186_ == 3) {
        work->x324_ |= 0x20;
    }
    if (work->x314_ > 150 && !SnakeThreatens(work)) {
        STEP(work, kStepHandsUp);
    } else {
        work->x314_++;
    }
}

static void StepHandsUp(WatcherWork* work) {
    s32 threat;

    work->x320_ |= 0x10000;
    work->mActs->mOrders = kOrderHandsUpTag;
    if (work->x314_ > 100) {
        STEP(work, kStepHandsDown);
        return;
    }
    if (gState->mDifficulty < 40) {
        if (fn_7F12AAE8(work)) {
            work->x314_ = 0;
            work->x324_ &= ~0x20;
        } else if (work->x324_ & 0x20) {
            work->x314_++;
        }
    } else {
        if (fn_7F12AAE8(work)) {
            work->x314_ = 0;
            work->x324_ &= ~0x20;
        } else {
            work->x314_++;
        }
    }
    threat = SnakeThreatens(work);
    if (threat) {
        if ((work->x32c_ & 0x20000000) && threat < 2 && work->mActs->xf0e_ == 0) {
            if (work->x31c_ >= 3) {
                work->x30c_ = kStepDrawGun;
            } else {
                work->x30c_ = kStepRefuse;
            }
        } else {
            work->x30c_ = kStepObey;
        }
        work->x314_ = 0;
        return;
    }
    if (work->x186_ == 3) {
        work->x324_ |= 0x20;
    }
}

static void StepHandsDown(WatcherWork* work) {
    work->mActs->mOrders = kOrderHandsDown;
    if (fn_7F12AAE8(work)) {
        work->x324_ &= ~0x20;
        SoundPlayAt(0x50, &work->mActs->mControl->mPosition, 1);
        STEP(work, kStepHandsUp);
        return;
    }
    if (work->x314_ > 120) {
        if ((work->mActs->xf0e_ & 3) == 3) {
            Report(work, 0x1C000007, kHeldUp);
        } else {
            work->x30c_ = kStepLook;
        }
        work->x314_ = 0;
        return;
    }
    work->x314_++;
}

static void StepStartled(WatcherWork* work) {
    work->mActs->mOrders = kOrderHandsUpTag;
    if (work->x314_ == 0) {
        fn_7F12A928(work->mActs, 12, 0x8004);
    }
    if (work->x314_ > 120) {
        Report(work, 0x1C000007, kHeldUp);
        work->x314_ = 0;
    } else {
        work->x314_++;
    }
}

static void StepGo(WatcherWork* work) {
    if (fn_7F12D1BC(work->mState, &work->mGoal, work->mControl, work->x314_)) {
        Report(work, 0x1C000007, kHeldUp);
        work->x314_ = 0;
    } else {
        work->mActs->mWantedYaw = work->mGoal.x10_;
        work->x314_++;
    }
}

static void StepGoRecover(WatcherWork* work) {
    fn_7F12DA40(work, &work->mGoal);
    if (fn_7F12D1BC(work->mState, &work->mGoal, work->mControl, work->x314_)) {
        STEP(work, kStepRecover);
    } else {
        work->mActs->mWantedYaw = work->mGoal.x10_;
        work->x314_++;
    }
}

static void StepRecover(WatcherWork* work) {
    work->mActs->mOrders = kOrderRecover;
    if (work->mActs->xf4c_ != 0) {
        work->x324_ &= ~0x800;
        work->x254_ &= ~kHeldUp;
        STEP(work, kStepDone);
    } else {
        work->x314_++;
    }
}

static void StepTurnRound(WatcherWork* work) {
    work->mActs->mOrders = kOrderTurnRound;
    if (work->mActs->xf4c_ == 1) {
        STEP(work, kStepLookRound);
        return;
    }
    if (work->mActs->mNumbers[0] == 0x13F) {
        if (work->x314_ < 14) {
            work->mActs->mWantedYaw = work->x184_ + 0x800;
        }
    } else if (work->x314_ > 180) {
        work->mActs->mWantedYaw = work->x184_ + 0x800;
    }
    work->x314_++;
}

static void StepDrawGun(WatcherWork* work) {
    work->mActs->mOrders = kOrderDrawGun;
    if (work->mActs->xf4c_ == 1) {
        work->mActs->mOrders = kOrderAim;
        STEP(work, kStepShoot);
        return;
    }
    if (work->x314_ > 45) {
        work->mActs->mWantedYaw = work->x184_ + 0x800;
    }
    work->x314_++;
}

/* A shot every fourth frame. */
static void StepShoot(WatcherWork* work) {
    if (work->x314_ % 4 == 0) {
        if (work->x314_ > 15) {
            STEP(work, kStepLook);
            return;
        }
        work->mActs->mOrders = kOrderShoot;
        work->x28c_++;
    } else {
        work->mActs->mOrders = kOrderAim;
    }
    work->mActs->mWantedYaw = work->x184_;
    work->x314_++;
}

/* He says no, up to three times. */
static void StepRefuse(WatcherWork* work) {
    work->mActs->mOrders = kOrderRefuse;
    if (work->x314_ == 0) {
        if (work->x31c_ == 0) {
            fn_7F16D914(0xC040034, work);
        } else if (work->x31c_ == 2) {
            fn_7F16D914(0xC040035, work);
        }
        work->x31c_++;
    }
    if (fn_7F12AAE8(work)) {
        work->x324_ &= ~0x20;
    }
    if (work->x186_ == 3) {
        work->x324_ |= 0x20;
    }
    if (SnakeThreatens(work) >= 2) {
        fn_7F16DC0C(work);
        STEP(work, kStepObey);
        return;
    }
    if (work->x314_ > 120 && !SnakeThreatens(work)) {
        work->mActs->mOrders = kOrderHandsUpTag;
        STEP(work, kStepHandsUp);
        return;
    }
    work->x314_++;
}

/* What is looked at after the steps: Snake is gone or was seen, */
static void CheckOver(WatcherWork* work) {
    s32 over = IsOver(work);

    if (over) {
        if (over == 2) {
            work->mAlarm = 18;
        }
        STEP(work, kStepLook);
        return;
    }
    if (work->x186_ < 2 && work->mSnakeDistance > 4100) {
        work->x324_ &= ~0x800;
    }
    if (fn_7F12AAE8(work)) {
        work->x324_ |= 0x800;
    }
}

static void CheckStartled(WatcherWork* work) {
    if (work->x328_ & 4) {
        STEP(work, kStepStartled);
    }
}

static void CheckSnakeBack(WatcherWork* work) {
    if (!(gSnakeStatus & kSnakeIsHidden) && fn_7F12AAE8(work)) {
        SoundPlayAt(0x50, &work->mActs->mControl->mPosition, 1);
        work->mAlarm = 18;
    }
    if (work->x186_ == 3) {
        work->mAlarm = 18;
    }
}

/* or he sees him, now that he is free. */
static void CheckSeen(WatcherWork* work) {
    if (work->x186_ == 3) {
        work->mAlarm = 18;
    }
}

void fn_7F144218(WatcherWork* work) {
    if (!fn_7F129460(work->mActs) && work->x186_ == 3) {
        work->mAlarm = 8;
    }
    switch (work->x30c_) {
    case kStepSurprise:
        StepSurprise(work);
        break;
    case kStepSurprise2:
        StepSurprise2(work);
        CheckOver(work);
        break;
    case kStepRaiseHands:
        StepRaiseHands(work);
        CheckOver(work);
        break;
    case kStepObey:
        StepObey(work);
        CheckOver(work);
        break;
    case kStepShake:
        StepShake(work);
        CheckOver(work);
        break;
    case kStepHandsUp:
        StepHandsUp(work);
        CheckStartled(work);
        CheckOver(work);
        break;
    case kStepHandsDown:
        StepHandsDown(work);
        CheckOver(work);
        break;
    case kStepGo:
        StepGo(work);
        CheckOver(work);
        break;
    case kStepStartled:
        StepStartled(work);
        CheckSnakeBack(work);
        break;
    case kStepLook:
        StepLook(work);
        CheckSeen(work);
        break;
    case kStepRadio:
        StepRadio(work);
        CheckSeen(work);
        break;
    case kStepReport:
        StepReport(work);
        CheckSeen(work);
        break;
    case kStepRadioFails:
        StepRadioFails(work);
        CheckSeen(work);
        break;
    case kStepMessenger:
        StepMessenger(work);
        CheckSeen(work);
        break;
    case kStepMessengerNear:
        StepMessengerNear(work);
        break;
    case kStepMessengerSpeaks:
        StepMessengerSpeaks(work);
        CheckSeen(work);
        break;
    case kStepNoRadio:
        StepNoRadio(work);
        CheckSeen(work);
        break;
    case kStepGoRecover:
        StepGoRecover(work);
        CheckSeen(work);
        break;
    case kStepRecover:
        StepRecover(work);
        CheckSeen(work);
        break;
    case kStepDone:
        WatcherStepDone(work);
        CheckSeen(work);
        break;
    case kStepDrawGun:
        StepDrawGun(work);
        break;
    case kStepShoot:
        StepShoot(work);
        break;
    case kStepTurnRound:
        StepTurnRound(work);
        break;
    case kStepLookRound:
        StepLookRound(work);
        if (work->x330_ & 0x400) {
            CheckSeen(work);
        }
        break;
    case kStepRefuse:
        StepRefuse(work);
        CheckOver(work);
        break;
    }
}

static void Begin2(WatcherWork* work);

/* It begins, */
void fn_7F144464(WatcherWork* work) {
    if (work->x330_ & 0x400) {
        Begin2(work);
        return;
    }
    work->mActs->mObey = Obey;
    work->mActs->mWantedYaw = -1;
    work->mActs->mOrders = 0;
    work->mActs->xfd8_ = -1;
    fn_7F1292D0(work);
    work->x254_ = kHeldUp;
    work->x30c_ = kStepSurprise;
    if (work->mSnakeDistance < 4000) {
        work->x324_ |= 0x800;
    }
    work->x318_ = 0;
    work->x31c_ = 0;
    work->x314_ = 0;
    work->mLookColor = 3;
    fn_7F16DC0C(work);
}

static void Begin2(WatcherWork* work) {
    work->mActs->mObey = Obey;
    work->mActs->mWantedYaw = -1;
    work->mActs->mOrders = 0;
    work->mActs->xfd8_ = -1;
    fn_7F1292D0(work);
    work->x254_ = kHeldUp;
    work->x30c_ = kStepSurprise2;
    if (work->mSnakeDistance < 4000) {
        work->x324_ |= 0x800;
    }
    work->x318_ = 0;
    work->x31c_ = 0;
    work->x314_ = 0;
    work->mLookColor = 3;
    fn_7F16DC0C(work);
}

/* or begins with his hands up already. */
void fn_7F1445C0(WatcherWork* work) {
    if (work->x330_ & 0x400) {
        work->mActs->mWantedYaw = work->x184_;
        work->x30c_ = kStepLookRound;
    } else {
        work->mActs->mWantedYaw = -1;
        work->x30c_ = kStepHandsUp;
    }
    work->mActs->mObey = Obey;
    work->mActs->mOrders = 0;
    work->mActs->xfd8_ = -1;
    fn_7F1292D0(work);
    work->x254_ = kHeldUp;
    work->mLookColor = 3;
    if (work->mSnakeDistance < 4000) {
        work->x324_ |= 0x800;
    }
    work->x318_ = 0;
    work->x31c_ = 0;
    work->x314_ = 0;
    work->mActs->xf4e_ = kGoesWalking;
}
