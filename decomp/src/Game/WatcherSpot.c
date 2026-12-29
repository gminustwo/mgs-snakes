#include "Game/Watcher.h"

#include "Engine/GameState.h"
#include "Engine/Vector.h"
#include "Game/Effects.h"
#include "Game/GuardTools.h"
#include "Game/Spots.h"
#include "Game/Status.h"

/* A guard has noticed a spot (Game/Spots.h): something lies there. He says so, goes there, looks at it and goes on, or reports it by radio.
 * WatcherWork.x308_ = 4 in the files that call this. What the steps and orders show is mostly a guess. */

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
    kOrderLookHigh = 7,
    kOrderRadio = 8,
    kOrderSpeak = 9,
    kOrderHurt = 10,                /* a hand goes to his arm */
    kOrderShout = 11,
    kOrderStand = 12,
    kOrderTurnToDoor = 13,
    kOrderOpen = 14
};

enum {                              /* WatcherWork.x30c_, the step he is at */
    kStepNotice = 0,
    kStepGoggles = 1,               /* his goggles go down */
    kStepLookRound = 2,
    kStepSetOff = 3,
    kStepLookLow = 4,
    kStepDone = 5,
    kStepArrive = 6,
    kStepSign = 7,
    kStepLookHigh = 8,
    kStepRadio = 9,                 /* takes up his radio */
    kStepRadioFails = 10,
    kStepReport = 11,
    kStepMessenger = 12,            /* goes to report it himself, */
    kStepMessengerNear = 13,
    kStepMessengerSpeaks = 14,
    kStepNoRadio = 15,              /* or doesn't at all */
    kStepGo = 16,
    kStepGoStraight = 17,
    kStepGoToDoor = 18,
    kStepTurnToDoor = 19,
    kStepOpenDoor = 20
};

enum {                              /* Spot.mValue */
    kSpotIsNothing = 0x8,           /* a guess */
    kSpotIsThing = 0x20,            /* he looks at it closely */
    kSpotIsGone = 0x1000,           /* a guess */
    kSpotIsNoticed = 0x10000000
};

enum {
    kNoticedSpot = 0x8000           /* WatcherWork.x254_ */
};

#define STEP(work, step) ((work)->x30c_ = (step), (work)->x314_ = 0)

static void ActLookOn(WatcherActs* acts, s32 time);

/* Bends down to it or looks up, */
static void ActLook(WatcherActs* acts, s32 time) {
    if (acts->mOrders != kOrderLookHigh && !(*acts->mWorkFlags2 & 0x400)) {
        fn_7F115CE4(acts, 0x80000);
    }
    if (time == 0) {
        fn_7F125F38(acts, 0, acts->mMotion, 0, kAllBones, 40, 3);
        acts->mFace->mStars = 6;
    }
    if (acts->mCheck(acts)) {
        acts->mFace->mStars = 0;
        return;
    }
    if (acts->mOrders != acts->xfd8_) {
        if (!acts->mObey(acts)) {
            fn_7F11599C(acts, fn_7F1263C4);
        }
        acts->mFace->mStars = 0;
        return;
    }
    if (time > 152 && time < 166) {
        fn_7F115D00(acts, 0x2000);
    }
    if (acts->mBody->mMotion->mLayers->mFlags & kMotionEnds) {
        if (acts->mMotion == 0x188) {
            fn_7F11599C(acts, fn_7F1263C4);
            acts->mFace->mStars = 0;
            acts->mOrders = 0;
            return;
        }
        acts->xf4c_ = 2;
        fn_7F11599C(acts, ActLookOn);
    } else if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    }
}

static void ActLookMoves(WatcherActs* acts, s32 time);

/* stays so for 6 to 14 seconds, */
static void ActLookOn(WatcherActs* acts, s32 time) {
    if (acts->mOrders != kOrderLookHigh && !(*acts->mWorkFlags2 & 0x400)) {
        fn_7F115CE4(acts, 0x81000);
    }
    if (time == 0) {
        fn_7F125F38(acts, 0, acts->mOrders == kOrderLookHigh ? 0x21 : 0x1E, 0, kAllBones, 40, 3);
        acts->mHeldTime = fn_7F173B8C(240) + 600;
        acts->mFace->mStars = 6;
    }
    if (acts->mCheck(acts)) {
        acts->mFace->mStars = 0;
        return;
    }
    if (acts->mOrders != acts->xfd8_) {
        if (!acts->mObey(acts)) {
            fn_7F11599C(acts, fn_7F1263C4);
        }
        acts->mFace->mStars = 0;
        return;
    }
    if (time > acts->mHeldTime) {
        fn_7F11599C(acts, ActLookMoves);
    }
}

/* and moves once in between. */
static void ActLookMoves(WatcherActs* acts, s32 time) {
    if (acts->mOrders != kOrderLookHigh && !(*acts->mWorkFlags2 & 0x400)) {
        fn_7F115CE4(acts, 0x80000);
    }
    fn_7F115CE4(acts, 0x1000);
    if (time == 0) {
        fn_7F125F38(acts, 0, acts->mOrders == kOrderLookHigh ? 0x22 : 0x1F, 0, kAllBones, 40, 3);
        acts->mFace->mStars = 5;
    }
    if (acts->mCheck(acts)) {
        acts->mFace->mStars = 0;
        return;
    }
    if (acts->mOrders != acts->xfd8_) {
        if (!acts->mObey(acts)) {
            fn_7F11599C(acts, fn_7F1263C4);
        }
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
        fn_7F1159D8(acts, ActLook, *acts->mWorkFlags2 & 0x400 ? 0x188 : 0x1D, orders);
        break;
    case kOrderLookHigh:
        fn_7F1159D8(acts, ActLook, *acts->mWorkFlags2 & 0x400 ? 0x188 : 0x20, orders);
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
    case kOrderOpen:
        fn_7F1159D8(acts, fn_7F128CB4, 0x6D, orders);
        break;
    case kOrderTurnToDoor:
        fn_7F1159D8(acts, fn_7F126D0C, fn_7F126204(acts), orders);
        break;
    }
    return 1;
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

/* He goes to his goal until it is as near as "range", then "then" follows, */
static void GoTo(WatcherWork* work, void (*then)(WatcherWork* work), s32 range) {
    work->x30c_ = kStepGo;
    work->x2fc_ = then;
    if (range < 0) {
        range = 350;
    }
    work->x2ec_ = range;
    work->x2f0_ = -1;
}

/* or that step, if his way ends before. */
static void GoToOr(WatcherWork* work, void (*then)(WatcherWork* work), s32 range, s32 step) {
    GoTo(work, then, range);
    work->x2f0_ = step;
}

static void StepGo(WatcherWork* work) {
    s32 yaw;
    s32 way;
    ZoneDoor* door;

    if (gState->x13e_ == 2 && work->mActs->xf4e_ == kGoesAiming) {
        work->x334_ |= 0x400;
    }
    if (fn_7F12D3A0(&work->mControl->mPosition, &work->mGoal.mAt, work->x2ec_)) {
        work->x2fc_(work);
        work->x314_ = 0;
        return;
    }
    way = fn_7F12D240(work->mState, &work->mGoal, work->mControl, work->x314_);
    if (way < 0) {
        if (work->x2f0_ < 0 || way == -2) {
            work->x2fc_(work);
        } else {
            work->x30c_ = work->x2f0_;
        }
        work->x314_ = 0;
        return;
    }
    if (way == 1) {
        door = ZoneDoorBetween(work->mState->mPlace, work->mState->x14_);
        if (door != NULL) {
            if ((door->mFlags & 0x41) == 0x41 && !(door->mFlags & 0x88)) {
                fn_7F12981C(door, 0, &work->mActs->mGoTo, &yaw);
                work->mActs->mAimYaw = yaw;
                STEP(work, kStepGoToDoor);
                return;
            }
            work->x2fc_(work);
            work->x314_ = 0;
            return;
        }
    }
    work->mActs->mWantedYaw = work->mGoal.x10_;
    work->x314_++;
}

static void StepGoStraight(WatcherWork* work) {
    if (gState->x13e_ == 2 && work->mActs->xf4e_ == kGoesAiming) {
        work->x334_ |= 0x400;
    }
    if (fn_7F12D2EC(&work->mGoal, &work->mControl->mPosition, work->x2ec_) < 0) {
        work->x2fc_(work);
        work->x314_ = 0;
        return;
    }
    if (!fn_7F12D06C(&work->mGoal.mAt, work->mGoal.mPlace)) {
        work->x2fc_(work);
        work->x314_ = 0;
        return;
    }
    work->mActs->mWantedYaw = work->mGoal.x10_;
    work->x314_++;
}

static void StepGoToDoor(WatcherWork* work) {
    if (fn_7F12D3A0(&work->mControl->mPosition, &work->mActs->mGoTo, 350)) {
        STEP(work, kStepTurnToDoor);
    } else {
        work->mActs->mWantedYaw = fn_7F17427C(&work->mControl->mPosition, &work->mActs->mGoTo);
        work->x314_++;
    }
}

static void StepTurnToDoor(WatcherWork* work) {
    work->mActs->mOrders = kOrderTurnToDoor;
    if (work->mActs->xf4c_ != 0 || work->x314_ > 300) {
        STEP(work, kStepOpenDoor);
    } else {
        work->mActs->mWantedYaw = work->mActs->mAimYaw;
        work->x314_++;
    }
}

static void StepOpenDoor(WatcherWork* work) {
    ZoneDoor* door;

    if (work->x314_ == 0) {
        door = ZoneDoorBetween(work->mState->mPlace, work->mState->x14_);
        if (door != NULL) {
            ZoneDoorAsk(door, 100, 5, 0);
        }
        work->mActs->mOrders = kOrderOpen;
    }
    if (work->mActs->xf4c_ != 0) {
        work->x2fc_(work);
        work->x314_ = 0;
    } else {
        work->x314_++;
    }
}

static void Arrived(WatcherWork* work) {
    STEP(work, kStepArrive);
}

static void StepNotice(WatcherWork* work) {
    if (work->x314_ == 0) {
        fn_7F12A928(work->mActs, 12, 0x8004);
        fn_7F16D01C(0x140, work);
        fn_7F173978(work->mActs->mBody, &work->mGoal.mAt, work->mControl->mMapBit);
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
        GoToOr(work, Arrived, -1, kStepGoStraight);
        work->x314_ = 0;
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
        GoToOr(work, Arrived, -1, kStepGoStraight);
        work->x314_ = 0;
    } else {
        work->x314_++;
    }
}

/* Does it lie out of his reach? */
static s32 SpotIsAway(WatcherWork* work, Spot* spot) {
    f32 high;

    if (fn_7F1742B4(&work->mControl->mPosition, &spot->mPosition) > 500) {
        return 1;
    }
    high = work->mControl->mGround - spot->mPosition.y;
    if ((high >= 0.0f ? high : -high) > 250.0f) {
        return 1;
    }
    return 0;
}

static void StepArrive(WatcherWork* work) {
    Spot* spot;

    if (gState->x13e_ == 2) {
        work->mActs->mOrders = kOrderWait;
    } else if (!(work->x330_ & 0x400)) {
        work->x334_ |= 0x10200;
    }
    if (work->x314_ == 0) {
        work->mActs->mWantedYaw = fn_7F17427C(&work->mControl->mPosition, &work->mGoal.mAt);
    }
    if (work->x314_ == 60) {
        spot = CommonSpotGet(work->mSpot);
        if (spot != NULL && (spot->mValue & kSpotIsThing)) {
            fn_7F16D01C(0x158, work);
            fn_7F12A928(work->mActs, 12, 0x8006);
            if (SpotIsAway(work, spot)) {
                work->x30c_ = kStepLookHigh;
            } else {
                work->x30c_ = kStepLookLow;
            }
            work->x314_ = 0;
            return;
        }
        if (spot != NULL && (spot->mValue & kSpotIsNothing)) {
            fn_7F12A928(work->mActs, 12, 0x8000);
        } else {
            fn_7F12A928(work->mActs, 12, 0x8005);
            if (gState->x13e_ != 2) {
                fn_7F16D01C(0x144, work);
            }
        }
    }
    if (work->x314_ == 180) {
        spot = CommonSpotGet(work->mSpot);
        if (spot != NULL && (spot->mValue & kSpotIsThing)) {
            if (SpotIsAway(work, spot)) {
                work->x30c_ = kStepLookHigh;
            } else {
                work->x30c_ = kStepLookLow;
            }
        } else if (spot != NULL && (spot->mValue & kSpotIsNothing)) {
            Report(work, 0x1C00000D, kNoticedSpot);
        } else {
            work->x254_ &= ~kNoticedSpot;
            work->x30c_ = kStepDone;
        }
        work->x314_ = 0;
        return;
    }
    work->x314_++;
}

static void StepLookLow(WatcherWork* work) {
    Spot* spot;

    if (work->x314_ <= 85 || work->x314_ >= 180) {
        if (!(work->x330_ & 0x400)) {
            work->x334_ |= 0x10200;
        }
    }
    if (work->x314_ >= 495 && (work->x330_ & 0x400)) {
        spot = CommonSpotGet(work->mSpot);
        if (spot != NULL && (spot->mValue & kSpotIsThing)) {
            CommonSpotRemove(spot);
        }
    }
    spot = CommonSpotGet(work->mSpot);
    if (spot == NULL || (spot != NULL && (spot->mValue & kSpotIsGone))) {
        STEP(work, kStepLookRound);
    } else {
        work->mActs->mOrders = kOrderLookLow;
        work->x314_++;
    }
}

static void StepLookHigh(WatcherWork* work) {
    Spot* spot;

    if (work->x314_ <= 85 || work->x314_ >= 180) {
        if (!(work->x330_ & 0x400)) {
            work->x334_ |= 0x10200;
        }
    }
    spot = CommonSpotGet(work->mSpot);
    if (spot == NULL || (spot != NULL && (spot->mValue & kSpotIsGone))) {
        STEP(work, kStepLookRound);
    } else {
        work->mActs->mOrders = kOrderLookHigh;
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
        work->x254_ &= ~kNoticedSpot;
        STEP(work, kStepDone);
        return;
    }
    if (gState->x13e_ == 2) {
        work->mActs->mOrders = kOrderWait;
    }
    work->x314_++;
}

void fn_7F1417B0(WatcherWork* work) {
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
    case kStepGoToDoor:
        StepGoToDoor(work);
        break;
    case kStepTurnToDoor:
        StepTurnToDoor(work);
        break;
    case kStepOpenDoor:
        StepOpenDoor(work);
        break;
    case kStepArrive:
        StepArrive(work);
        break;
    case kStepLookRound:
        StepLookRound(work);
        break;
    case kStepLookLow:
        StepLookLow(work);
        break;
    case kStepLookHigh:
        StepLookHigh(work);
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

/* It begins. */
void fn_7F141894(WatcherWork* work) {
    Spot* spot;
    s32 pace;

    work->x30c_ = kStepNotice;
    work->mActs->mObey = Obey;
    work->mActs->mWantedYaw = -1;
    work->mActs->mOrders = 0;
    work->mActs->xfd8_ = -1;
    fn_7F1292D0(work);
    work->x254_ |= kNoticedSpot;
    work->mSpot = work->mSpotSeen;
    spot = CommonSpotGet(work->mSpot);
    spot->mValue |= kSpotIsNoticed;
    fn_7F12DDC0(&work->mGoal, &spot->mPosition, spot->mPlace);
    work->x314_ = work->x318_ = pace = 0;
    work->mActs->mAimAt = work->mGoal.mAt;
    if (gState->x13e_ == 2) {
        pace = 5;
    }
    work->mActs->xf4e_ = pace;
    work->mLookColor = 3;
    fn_7F16DD8C(work);
}

/* He leaves it at having noticed the spot. */
void fn_7F141994(WatcherWork* work) {
    CommonSpotGet(work->mSpotSeen)->mValue |= kSpotIsNoticed;
}
