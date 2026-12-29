#include "Game/Watcher.h"

#include "Engine/GameState.h"
#include "Engine/Vector.h"
#include "Game/Effects.h"
#include "Game/GuardTools.h"
#include "Game/Status.h"

/* A guard is sent to the point where his squad wants somebody to look (WatcherSquad.x278_): he goes there and looks round. Near to
 * WatcherSpot.c, whose radio is here too, though no step leads to it. What the steps and orders show is mostly a guess. */

enum {                              /* bones, for a motion */
    kAllBones = 0xFFFFFF
};

enum {
    kMotionEnds = 4                 /* MotionLayer.mFlags */
};

enum {                              /* WatcherActs.mOrders here */
    kOrderWait = 1,
    kOrderSign = 2,
    kOrderAim = 3,
    kOrderStartled = 4,
    kOrderListen = 5,
    kOrderLookLow = 6,
    kOrderRadio = 7,
    kOrderSpeak = 8,
    kOrderHurt = 9,                 /* a hand goes to his arm */
    kOrderShout = 10,
    kOrderStand = 11
};

enum {                              /* WatcherWork.x30c_, the step he is at */
    kStepNotice = 0,
    kStepGoggles = 1,               /* his goggles go down */
    kStepGo = 2,
    kStepLookRound = 3,
    kStepSetOff = 4,
    kStepGoStraight = 5,
    kStepDone = 7,
    kStepSign = 9,
    kStepRadio = 10,                /* takes up his radio */
    kStepRadioFails = 11,
    kStepReport = 12,
    kStepMessenger = 13,            /* goes to report it himself, */
    kStepMessengerNear = 14,
    kStepMessengerSpeaks = 15,
    kStepNoRadio = 16               /* or doesn't at all */
};

enum {
    kWasSent = 0x8000               /* WatcherWork.x254_: what is cleared at the end, though 0x1000000 was set */
};

#define STEP(work, step) ((work)->x30c_ = (step), (work)->x314_ = 0)

static void ActLookOn(WatcherActs* acts, s32 time);

/* Bends down, */
static void ActLook(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 0x81000);
    if (time == 0) {
        fn_7F125F38(acts, 0, acts->mMotion, 0, kAllBones, 40, 3);
        acts->mFace->mStars = 6;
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
        acts->xf4c_ = 2;
        fn_7F11599C(acts, ActLookOn);
    } else if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    }
}

static void ActLookMoves(WatcherActs* acts, s32 time);

/* stays so for 6 to 14 seconds, */
static void ActLookOn(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 0x81000);
    if (time == 0) {
        fn_7F125F38(acts, 0, 0x1E, 0, kAllBones, 40, 3);
        acts->mHeldTime = fn_7F173B8C(240) + 600;
        acts->mFace->mStars = 6;
    }
    if (acts->mCheck(acts)) {
        acts->mFace->mStars = 0;
        return;
    }
    if (acts->mOrders != acts->xfd8_ && acts->mObey(acts)) {
        acts->mFace->mStars = 0;
        return;
    }
    if (time > acts->mHeldTime) {
        fn_7F11599C(acts, ActLookMoves);
    }
}

/* and moves once in between. */
static void ActLookMoves(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 0x81000);
    if (time == 0) {
        fn_7F125F38(acts, 0, 0x1F, 0, kAllBones, 40, 3);
        acts->mFace->mStars = 5;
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
        acts->xf4c_ = 2;
        fn_7F11599C(acts, ActLookOn);
    }
}

/* WatcherActs.mObey for all this. */
static s32 Obey(WatcherActs* acts) {
    s32 orders = acts->mOrders;

    if (orders == 0) {
        return 0;
    }
    switch (orders) {
    case kOrderWait:
        fn_7F1159D8(acts, fn_7F127290, fn_7F1261DC(acts), orders);
        break;
    case kOrderSign:
        fn_7F1159D8(acts, fn_7F127434, 0x13, orders);
        break;
    case kOrderAim:
        fn_7F1159D8(acts, fn_7F127E14, 0x15, orders);
        break;
    case kOrderStartled:
        fn_7F1159D8(acts, fn_7F127094, fn_7F126174(acts), orders);
        break;
    case kOrderListen:
        fn_7F1159D8(acts, fn_7F128A98, 0x6C, orders);
        break;
    case kOrderLookLow:
        fn_7F1159D8(acts, ActLook, 0x1D, orders);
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
    }
    return 1;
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

static void StepNotice(WatcherWork* work) {
    if (work->x314_ == 0) {
        fn_7F12A928(work->mActs, 12, 0x8004);
    }
    if (work->mActs->xf4c_ != 0) {
        if (gState->x13e_ == 2 && (work->mActs->mTraits & 2)) {
            work->x30c_ = kStepSign;
        } else if ((work->x32c_ & 0x20) && work->mActs->mFace->mGoggles == 1) {
            work->x30c_ = kStepGoggles;
        } else {
            work->x30c_ = kStepSetOff;
        }
        work->x314_ = 0;
    } else {
        work->mActs->mWantedYaw = fn_7F17427C(&work->mControl->mPosition, &work->mGoal.mAt);
        work->mActs->mOrders = kOrderStartled;
        work->x314_++;
    }
}

static void StepSetOff(WatcherWork* work) {
    if (work->x314_ == 0) {
        work->mActs->mWantedYaw = fn_7F17427C(&work->mControl->mPosition, &work->mGoal.mAt);
    }
    if (work->x314_ > 60) {
        STEP(work, kStepGo);
    } else {
        if (gState->x13e_ == 2) {
            work->mActs->mOrders = kOrderWait;
        }
        work->x314_++;
    }
}

static void StepSign(WatcherWork* work) {
    if (work->x314_ == 0) {
        work->mActs->mOrders = kOrderListen;
    }
    if (work->x314_ == 20) {
        fn_7F16D01C(0x160, work);
    }
    if (work->mActs->xf4c_ != 0) {
        if ((work->x32c_ & 0x20) && work->mActs->mFace->mGoggles == 1) {
            work->x30c_ = kStepGoggles;
        } else {
            work->x30c_ = kStepSetOff;
        }
        work->x314_ = 0;
    } else {
        work->x314_++;
    }
}

static void StepGoggles(WatcherWork* work) {
    if (work->x314_ == 0) {
        work->mActs->mOrders = kOrderAim;
    }
    if (work->mActs->xf4c_ != 0) {
        STEP(work, kStepGo);
    } else {
        work->x314_++;
    }
}

static void StepGo(WatcherWork* work) {
    if (gState->x13e_ == 2) {
        work->x334_ |= 0x400;
    } else {
        work->x334_ |= 0x10300;
    }
    if (fn_7F1742B4(&work->mControl->mPosition, &work->mGoal.mAt) < 450) {
        STEP(work, kStepLookRound);
        return;
    }
    if (fn_7F12D1BC(work->mState, &work->mGoal, work->mControl, work->x314_)) {
        if (fn_7F12D06C(&work->mGoal.mAt, work->mGoal.mPlace)) {
            work->x30c_ = kStepGoStraight;
        } else {
            work->x30c_ = kStepLookRound;
        }
        work->x314_ = 0;
        return;
    }
    work->mActs->mWantedYaw = work->mGoal.x10_;
    work->x314_++;
}

static void StepGoStraight(WatcherWork* work) {
    if (gState->x13e_ == 2) {
        work->x334_ |= 0x400;
    } else {
        work->x334_ |= 0x10200;
    }
    if (fn_7F12D2EC(&work->mGoal, &work->mControl->mPosition, 450) < 0) {
        STEP(work, kStepLookRound);
    } else {
        work->mActs->mWantedYaw = work->mGoal.x10_;
        work->x314_++;
    }
}

/* Aims into the zones around, another one every second. */
static void StepLookRound(WatcherWork* work) {
    s32 zone;
    s32 turn;

    if (work->x314_ == 200) {
        fn_7F12A928(work->mActs, 12, 0x8005);
        if (gState->x13e_ != 2) {
            fn_7F16D01C(0x144, work);
        }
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
    if (work->x314_ == 240) {
        work->x254_ &= ~kWasSent;
        STEP(work, kStepDone);
        return;
    }
    if (gState->x13e_ == 2) {
        work->mActs->mOrders = kOrderWait;
    }
    work->x314_++;
}

/* A frame, */
void fn_7F145740(WatcherWork* work) {
    switch (work->x30c_) {
    case kStepNotice:
        StepNotice(work);
        break;
    case kStepSetOff:
        StepSetOff(work);
        break;
    case kStepSign:
        StepSign(work);
        break;
    case kStepGoggles:
        StepGoggles(work);
        break;
    case kStepGo:
        StepGo(work);
        break;
    case kStepGoStraight:
        StepGoStraight(work);
        break;
    case kStepLookRound:
        StepLookRound(work);
        break;
    case kStepRadio:
        StepRadio(work);
        break;
    case kStepReport:
        StepReport(work);
        break;
    case kStepRadioFails:
        StepRadioFails(work);
        break;
    case kStepMessenger:
        StepMessenger(work);
        break;
    case kStepMessengerNear:
        StepMessengerNear(work);
        break;
    case kStepMessengerSpeaks:
        StepMessengerSpeaks(work);
        break;
    case kStepNoRadio:
        StepNoRadio(work);
        break;
    case kStepDone:
        WatcherStepDone(work);
        break;
    }
}

/* and how it begins. */
void fn_7F1457F4(WatcherWork* work) {
    s32 pace;

    work->x30c_ = kStepNotice;
    work->mActs->mObey = Obey;
    work->mActs->mWantedYaw = -1;
    work->mActs->mOrders = 0;
    work->mActs->xfd8_ = -1;
    fn_7F1292D0(work);
    work->x254_ |= 0x1000000;
    fn_7F12D9E0(&work->mGoal, &work->mSquad->x278_, work->mSquad->x288_);
    work->x314_ = work->x318_ = pace = 0;
    work->mActs->mAimAt = work->mGoal.mAt;
    if (gState->x13e_ == 2) {
        pace = 5;
    }
    work->mActs->xf4e_ = pace;
    work->mLookColor = 3;
}
