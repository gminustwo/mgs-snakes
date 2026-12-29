#include "Game/Watcher.h"

#include "Engine/GameState.h"
#include "Engine/Vector.h"
#include "Game/Effects.h"
#include "Game/Ground.h"
#include "Game/GuardTools.h"
#include "Game/Spots.h"
#include "Game/Status.h"

/* A guard who found one of a row of spots, such as tracks (WatcherWork.x308_ is 5): he follows them from one to the next (Game/Spots.h),
 * looks around where they end, and reports what lies there. What the spots are and what the steps show is partly a guess. */

enum { kAllBones = 0xFFFFFF };

enum {                              /* WatcherActs.mTraits: kinds of guards that move in their own way */
    kTraitA = 0x8,
    kTraitC = 0x4000,
    kTraitStays = 0x200000
};

enum {                              /* WatcherActs.mOrders here */
    kOrderStand = 1,
    kOrderWonder = 2,
    kOrderGoggles = 3,              /* his goggles go down */
    kOrderTurn = 4,
    kOrderShrug = 5,
    kOrderRadioOut = 6,
    kOrderRadioAway = 7,
    kOrderAlarm = 8,
    kOrderCall = 9,
    kOrderNod = 10,
    kOrderGo = 11,
    kOrderDoor = 12,                /* opens a door */
    kOrderSign = 13,
    kOrderShrug2 = 14,
    kOrderStand2 = 15
};

enum {                              /* WatcherWork.x30c_ */
    kStepFind = 0,
    kStepGoggles = 1,
    kStepNear = 2,
    kStepLook = 3,                  /* looks into the zones around */
    kStepTurn = 4,
    kStepFollow = 5,
    kStepDone = 6,
    kStepNext = 8,                  /* looks for the next spot */
    kStepShrug = 9,
    kStepRadioOut = 10,
    kStepAlarm = 11,                /* he can't reach anybody */
    kStepCall = 12,
    kStepRun = 13,
    kStepRunNear = 14,
    kStepRest = 15,
    kStepLeave = 16,
    kStepGo = 17,
    kStepGoNear = 18,
    kStepThere = 19,
    kStepToDoor = 20,
    kStepAtDoor = 21,
    kStepOpen = 22,
    kStepSign = 23,
    kStepTurnAgain = 24,
    kStepFollowFast = 25,
    kStepStand = 26,
    kStepFollowAlone = 27,
    kStepGiveUp = 28
};

enum { kSearches = 0x10000 };       /* WatcherWork.x254_ */

enum {                              /* Spot.mValue */
    kSpotReports = 0x8,             /* to be reported */
    kSpotIsHiding = 0x400,          /* a guess: a place where one can hide */
    kSpotIsSeen = 0x10000000
};

#define STEP(work, step) ((work)->x30c_ = (step), (work)->x314_ = 0)

/* What he reported is settled. */
#define SETTLE(work)                                \
    (work)->x254_ &= ~(work)->x2f0_;                \
    if ((work)->x2f0_ & 0x220) {                    \
        (work)->x324_ &= ~0x800;                    \
    }

/* Has a motion once, then stands. */
static void ActDoor(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 1);
    if (time == 0) {
        fn_7F125F38(acts, 0, acts->mMotion, 0, kAllBones, 40, 3);
    }
    if (acts->mCheck(acts)) {
        return;
    }
    if (acts->mOrders != acts->xfd8_ && acts->mObey(acts)) {
        return;
    }
    if (acts->mBody->mMotion->mLayers->mFlags & 4) {
        acts->xf4c_ = 1;
        fn_7F11599C(acts, fn_7F1263C4);
    } else if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    }
}

static void ActOnce(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 1);
    if (time == 0) {
        fn_7F125F38(acts, 0, acts->mMotion, 0, kAllBones, 40, 3);
    }
    if (acts->mCheck(acts)) {
        return;
    }
    if (acts->mOrders != acts->xfd8_ && acts->mObey(acts)) {
        return;
    }
    fn_7F115CE4(acts, 0x10000000000LL);
    if (acts->mBody->mMotion->mLayers->mFlags & 4) {
        acts->xf4c_ = 1;
        fn_7F11599C(acts, fn_7F1263C4);
    } else if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    }
}

static s32 Obey(WatcherActs* acts) {
    s32 orders = acts->mOrders;

    if (orders == 0) {
        return 0;
    }
    switch (orders) {
    case kOrderStand:
        fn_7F1159D8(acts, fn_7F127290, fn_7F1261DC(acts), orders);
        break;
    case kOrderWonder:
        fn_7F1159D8(acts, fn_7F127434, 0x13, orders);
        break;
    case kOrderGoggles:
        fn_7F1159D8(acts, fn_7F127E14, 0x15, orders);
        break;
    case kOrderTurn:
        acts->xfd8_ = orders;
        fn_7F11599C(acts, fn_7F127094);
        return 1;
    case kOrderShrug:
        fn_7F1159D8(acts, fn_7F128A98, 0x6C, orders);
        break;
    case kOrderRadioOut:
        fn_7F1159D8(acts, fn_7F127518, 0x5F, orders);
        break;
    case kOrderRadioAway:           /* the act of kOrderRadioOut ends by itself */
        acts->mMotion = 0x19;
        acts->xfd8_ = acts->mOrders;
        acts->mTime = 600;
        return 0;
    case kOrderAlarm:
        fn_7F1159D8(acts, fn_7F127940, 0xA, orders);
        break;
    case kOrderCall:
        fn_7F1159D8(acts, fn_7F127290, 0x5D, orders);
        break;
    case kOrderNod:
        fn_7F1159D8(acts, fn_7F128EBC, fn_7F126174(acts), orders);
        break;
    case kOrderDoor:
        fn_7F1159D8(acts, ActDoor, 0x6D, orders);
        break;
    case kOrderGo:
        fn_7F1159D8(acts, fn_7F126D0C, fn_7F126204(acts), orders);
        break;
    case kOrderSign:
        if (acts->mTraits & kTraitA) {
            fn_7F1159D8(acts, ActOnce, 0x105, orders);
        } else if (acts->mTraits & kTraitC) {
            fn_7F1159D8(acts, ActOnce, 0x178, orders);
        } else {
            fn_7F1159D8(acts, ActOnce, 0x64, orders);
        }
        break;
    case kOrderShrug2:
        fn_7F1159D8(acts, fn_7F128A98, 0x6B, orders);
        break;
    case kOrderStand2:
        fn_7F1159D8(acts, fn_7F127290, fn_7F1261DC(acts), orders);
        break;
    }
    return 1;
}

/* Is his goal behind a door he can open? Then he is to go in front of it. */
static s32 GoalHasDoor(WatcherWork* work) {
    ZoneDoor* door = ZoneDoorAt(work->mGoal.mPlace);
    s32 yaw;

    if (door != NULL && (door->mFlags & 0x41) == 0x41 && !(door->mFlags & 0x88)) {
        fn_7F12981C(door, 0, &work->mActs->mGoTo, &yaw);
        work->mActs->mAimYaw = yaw;
        return 1;
    }
    return 0;
}

static Spot* SpotFind(s32 list, s32 number) {
    SpotList* spots = SpotListGet(list);

    if (spots == NULL) {
        return NULL;
    }
    return SpotGet(spots, number);
}

static s32 SeesSpot(WatcherWork* work, Spot* spot) {
    if (fn_7F1328E4(work->mControl->mPlace, spot->mPlace)) {
        if (!(PlaceZoneAt(spot->mPlace)->mFlags & 0x8000)) {
            return 0;
        }
    }
    if (fn_7F129B3C(work->mControl->mMap, &work->mControl->mPosition, &spot->mPosition)) {
        return 0;
    }
    if (gSnakeStatus & 0x4000) {
        if (fn_7F12D3A0(&spot->mPosition, &gSnakePosition, 500)) {
            return 0;
        }
    }
    return 1;
}

/* That spot is his goal now. */
static void GoToSpot(WatcherWork* work, Spot* spot) {
    spot->mValue |= kSpotIsSeen;
    work->x262_ = spot->mNumber;
    fn_7F12DDC0(&work->mGoal, &spot->mPosition, spot->mPlace);
    work->mActs->mAimAt = work->mGoal.mAt;
}

/* Goes on to the next spot if he sees it; returns how far it is, -1: he doesn't. */
static s32 NextSpot(WatcherWork* work) {
    Spot* spot = SpotFind(work->x264_, work->x262_);
    s32 distance, yaw;

    if (spot != NULL && spot->mNext != NULL && SeesSpot(work, spot->mNext)) {
        distance = fn_7F1742F8(&work->mControl->mPosition, &spot->mNext->mPosition);
        if (distance < work->mLookLength) {
            GoToSpot(work, spot->mNext);
            yaw = fn_7F17427C(&work->mControl->mPosition, &work->mGoal.mAt);
            if (fn_7F1743E8(yaw, work->mControl->mRotation.y) > 0x200) {
                work->mActs->mWantedYaw = yaw;
            }
            return distance;
        }
    }
    return -1;
}

/* Do the spots lead into a hiding place, behind a door or to Snake? */
static s32 SpotEnds(WatcherWork* work, Spot* spot) {
    ZoneDoor* door;

    if (spot != NULL) {
        if (spot->mNext != NULL && (spot->mNext->mValue & kSpotIsHiding)) {
            GoToSpot(work, spot->mNext);
            return 1;
        }
        door = ZoneDoorAt(spot->mPlace);
        if (door != NULL && (door->mFlags & 0x41) == 0x41 && !(door->mFlags & 0x88)) {
            GoToSpot(work, spot);
            return 1;
        }
        if (gSnakeStatus & 0x4000) {
            if (fn_7F12D4D0(&spot->mPosition, &gSnakePosition, 500, 1000)) {
                return 1;
            }
        }
    }
    return 0;
}

static void BeginReport(WatcherWork* work, s32 voice, s32 flags) {
    work->x2ec_ = voice;
    work->x2f0_ = flags;
    if (work->x330_ & 0x400) {
        STEP(work, kStepLeave);
    } else if ((work->mActs->xf0e_ & 3) == 3 || (work->x324_ & 4)) {
        fn_7F12DA40(work, &work->mGoal);
        work->x324_ |= 0x100;
        work->x30c_ = kStepRun;
        work->mActs->xf4e_ = kGoesRunning;
        work->x314_ = 0;
    } else if (fn_7F129390()) {
        STEP(work, kStepLeave);
    } else if (work->mActs->mTraits & kTraitStays) {
        STEP(work, kStepLeave);
    } else if (fn_7F129460(work->mActs)) {
        STEP(work, kStepCall);
    } else {
        work->x320_ |= 8;
        work->x30c_ = kStepRadioOut;
    }
}

static void StepRadioOut(WatcherWork* work) {
    work->x320_ |= 8;
    if (work->x314_ == 0) {
        work->mActs->mOrders = kOrderRadioOut;
    }
    if (work->mActs->xf4c_ == 3) {
        if ((work->mFace.xac_ & 0x10000) || (gGameStatus & 0x10)) {
            work->x30c_ = kStepAlarm;
        } else {
            work->x30c_ = kStepCall;
        }
        work->x314_ = 0;
    } else {
        work->x314_++;
    }
}

static void StepCall(WatcherWork* work) {
    work->x320_ |= 8;
    if (work->x314_ == 0) {
        work->x318_ = fn_7F16D914(work->x2ec_, work);
        if (work->x318_ < 0) {
            work->x318_ = 240;
        }
        fn_7F129438(work, &work->mControl->mPosition, work->mControl->mMap);
    }
    if (fn_7F129460(work->mActs)) {
        work->mActs->mOrders = kOrderCall;
        if (work->x314_ > work->x318_) {
            work->mActs->mOrders = kOrderRadioAway;
            if (WatcherRaisesAlarm(work->x2f0_)) {
                fn_7F16F938(lbl_80571120);
            }
            SETTLE(work);
            STEP(work, kStepDone);
            return;
        }
    } else {
        if (work->x314_ == work->x318_) {
            work->mActs->mOrders = kOrderRadioAway;
            if (WatcherRaisesAlarm(work->x2f0_)) {
                fn_7F16F938(lbl_80571120);
            }
        }
        if (work->x314_ < work->x318_ && ((work->mFace.xac_ & 0x10000) || (gGameStatus & 0x10))) {
            fn_7F16DC0C(work);
            STEP(work, kStepAlarm);
            return;
        }
        if (work->mActs->xf4c_ == 1) {
            if (WatcherRaisesAlarm(work->x2f0_)) {
                fn_7F16F938(lbl_80571120);
            }
            SETTLE(work);
            STEP(work, kStepDone);
            return;
        }
    }
    work->x314_++;
}

static void StepAlarm(WatcherWork* work) {
    if (work->x314_ == 0) {
        work->mActs->mOrders = kOrderAlarm;
    }
    if (work->x314_ == 115) {
        work->x324_ |= 4;
    }
    if (work->mActs->xf4c_ == 1) {
        fn_7F12DA40(work, &work->mGoal);
        work->x30c_ = kStepRun;
        work->mActs->xf4e_ = kGoesRunning;
        work->x314_ = 0;
        work->x314_ = 0;
    } else {
        work->x314_++;
    }
}

static void StepRun(WatcherWork* work) {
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
            STEP(work, kStepRest);
        }
    } else {
        work->mActs->mWantedYaw = work->mGoal.x10_;
        work->x314_++;
    }
}

static void StepRunNear(WatcherWork* work) {
    if (fn_7F12D2EC(&work->mGoal, &work->mControl->mPosition, 250) < 0) {
        if (work->x2ec_ == 0) {
            work->x254_ &= ~work->x2f0_;
            work->x324_ = 0;
            if (work->x2f0_ & 0x220) {
                work->x324_ &= ~0x800;
            }
            STEP(work, kStepDone);
        } else {
            STEP(work, kStepRest);
        }
    } else {
        work->mActs->mWantedYaw = work->mGoal.x10_;
        work->x314_++;
    }
}

static void StepRest(WatcherWork* work) {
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

static void StepLeave(WatcherWork* work) {
    if (work->x314_ == 0) {
        fn_7F12A928(work->mActs, 12, 0x8001);
    }
    if (work->x314_ > 120) {
        SETTLE(work);
        STEP(work, kStepDone);
    } else {
        work->x314_++;
    }
}

static void StepFind(WatcherWork* work) {
    if (work->x314_ == 0) {
        fn_7F12A928(work->mActs, 12, 0x8004);
        fn_7F16D01C(0x140, work);
        fn_7F173978(work->mActs->mBody, &work->mGoal.mAt, work->mControl->mMapBit);
    }
    if (work->mActs->xf4c_ != 0) {
        if ((work->x32c_ & 0x20) && work->mActs->mFace->mGoggles == 1) {
            work->x30c_ = kStepGoggles;
        } else {
            work->x30c_ = kStepTurn;
        }
        work->x314_ = 0;
    } else {
        work->mActs->mWantedYaw = fn_7F17427C(&work->mControl->mPosition, &work->mGoal.mAt);
        work->mActs->mOrders = kOrderTurn;
        work->x314_++;
    }
}

static void StepTurnAgain(WatcherWork* work) {
    if (work->x314_ == 0) {
        fn_7F12A928(work->mActs, 12, 0x8004);
    }
    if (work->mActs->xf4c_ != 0) {
        STEP(work, kStepShrug);
    } else {
        work->mActs->mWantedYaw = fn_7F17427C(&work->mControl->mPosition, &work->mGoal.mAt);
        work->mActs->mOrders = kOrderTurn;
        work->x314_++;
    }
}

static void StepTurn(WatcherWork* work) {
    if (work->x314_ == 0) {
        work->mActs->mWantedYaw = fn_7F17427C(&work->mControl->mPosition, &work->mGoal.mAt);
    }
    if (work->x314_ > 60) {
        STEP(work, kStepGo);
    } else {
        if (gState->x13e_ == 2) {
            work->mActs->mOrders = kOrderStand;
        }
        work->x314_++;
    }
}

static void StepShrug(WatcherWork* work) {
    if (work->x314_ == 0) {
        work->mActs->mOrders = kOrderShrug;
    }
    if (work->x314_ == 20) {
        fn_7F16D01C(0x160, work);
    }
    if (work->mActs->xf4c_ != 0) {
        if ((work->x32c_ & 0x20) && work->mActs->mFace->mGoggles == 1) {
            work->x30c_ = kStepGoggles;
        } else {
            work->x30c_ = kStepFollowFast;
        }
        work->x314_ = 0;
    } else {
        work->x314_++;
    }
}

static void StepGoggles(WatcherWork* work) {
    if (work->x314_ == 0) {
        work->mActs->mOrders = kOrderGoggles;
    }
    if (work->mActs->xf4c_ != 0) {
        STEP(work, kStepGo);
    } else {
        work->x314_++;
    }
}

static void StepGo(WatcherWork* work) {
    s32 way, distance;
    Spot* spot;

    if (gState->x13e_ == 2) {
        work->x334_ |= 0x400;
    } else {
        work->x334_ |= 0x10300;
    }
    fn_7F1742F8(&work->mControl->mPosition, &work->mGoal.mAt);
    way = fn_7F12D240(work->mState, &work->mGoal, work->mControl, work->x314_);
    if (way < 0) {
        if (way == -2) {
            work->x30c_ = kStepNext;
        } else if (fn_7F12D06C(&work->mGoal.mAt, work->mGoal.mPlace)) {
            work->mActs->mWantedYaw = work->mControl->mTurn.y;
            work->x30c_ = kStepGoNear;
        } else {
            spot = SpotFind(work->x264_, work->x262_);
            if (spot != NULL && (spot->mValue & kSpotIsHiding)) {
                work->x30c_ = kStepSign;
            } else {
                work->x30c_ = kStepLook;
            }
        }
        work->x314_ = 0;
        return;
    }
    if (way == 1) {
        if (GoalHasDoor(work)) {
            work->x30c_ = kStepToDoor;
        } else if (ZoneDoorBetween(work->mState->mPlace, work->mState->x14_) != NULL) {
            work->x30c_ = kStepLook;
        }
    }
    if (work->x314_ % 14 == 0) {
        spot = SpotFind(work->x264_, work->x262_);
        if (spot != NULL && spot->mNext != NULL && SeesSpot(work, spot->mNext)) {
            distance = fn_7F1742F8(&work->mControl->mPosition, &spot->mNext->mPosition);
            if (distance < work->mLookLength) {
                GoToSpot(work, spot->mNext);
                if (distance < work->mLookLength / 2) {
                    STEP(work, kStepNext);
                    return;
                }
            }
        }
    }
    work->mActs->mWantedYaw = work->mGoal.x10_;
    work->x314_++;
}

static void StepFollow(WatcherWork* work) {
    Spot* spot;
    s32 distance;

    if (gState->x13e_ == 2) {
        work->x334_ |= 0x400;
    } else {
        work->x334_ |= 0x10200;
    }
    if (fn_7F12D2EC(&work->mGoal, &work->mControl->mPosition, 500) < 0) {
        spot = SpotFind(work->x264_, work->x262_);
        if (spot != NULL && spot->mNext != NULL && SeesSpot(work, spot->mNext)) {
            GoToSpot(work, spot->mNext);
            work->mActs->mWantedYaw = work->mControl->mTurn.y;
            STEP(work, kStepGo);
            return;
        }
        if (work->x2ec_ & kSpotReports) {
            work->x30c_ = kStepThere;
        } else {
            work->x30c_ = kStepLook;
        }
        work->x314_ = 0;
        return;
    }
    work->mActs->mWantedYaw = work->mGoal.x10_;
    if (work->x314_ % 14 == 0) {
        spot = SpotFind(work->x264_, work->x262_);
        if (spot != NULL && spot->mNext != NULL && SeesSpot(work, spot->mNext)) {
            distance = fn_7F1742F8(&work->mControl->mPosition, &spot->mNext->mPosition);
            if (distance < work->mLookLength) {
                GoToSpot(work, spot->mNext);
                if (distance < work->mLookLength / 2) {
                    work->x30c_ = kStepNext;
                } else {
                    work->x30c_ = kStepGo;
                }
                work->x314_ = 0;
                return;
            }
        }
    }
    work->x314_++;
}

static void StepNear(WatcherWork* work) {
    if (gState->x13e_ == 2) {
        work->x334_ |= 0x400;
    } else {
        work->x334_ |= 0x10300;
    }
    if (fn_7F12D1BC(work->mState, &work->mGoal, work->mControl, work->x314_)) {
        if (fn_7F12D06C(&work->mGoal.mAt, work->mGoal.mPlace)) {
            work->mActs->mWantedYaw = work->mControl->mTurn.y;
            work->x30c_ = kStepFollow;
        } else {
            work->x30c_ = kStepLook;
        }
        work->x314_ = 0;
    } else {
        work->mActs->mWantedYaw = work->mGoal.x10_;
        work->x314_++;
    }
}

static void StepGoNear(WatcherWork* work) {
    Spot* spot;

    if (gState->x13e_ == 2) {
        work->x334_ |= 0x400;
    } else {
        work->x334_ |= 0x10200;
    }
    if (fn_7F12D2EC(&work->mGoal, &work->mControl->mPosition, 500) < 0) {
        spot = SpotFind(work->x264_, work->x262_);
        if (spot != NULL && spot->mNext != NULL) {
            if (SeesSpot(work, spot->mNext)) {
                GoToSpot(work, spot->mNext);
                STEP(work, kStepNext);
                return;
            }
            if (spot->mNext->mValue & kSpotIsHiding) {
                GoToSpot(work, spot->mNext);
                STEP(work, kStepSign);
                return;
            }
        }
        spot = SpotFind(work->x264_, work->x262_);
        if (spot != NULL && (spot->mValue & kSpotIsHiding)) {
            work->x30c_ = kStepSign;
        } else if (GoalHasDoor(work)) {
            work->x30c_ = kStepToDoor;
        } else {
            work->x30c_ = kStepLook;
        }
        work->x314_ = 0;
    } else {
        work->mActs->mWantedYaw = work->mGoal.x10_;
        work->x314_++;
    }
}

static void StepToDoor(WatcherWork* work) {
    if (fn_7F12D3A0(&work->mControl->mPosition, &work->mActs->mGoTo, 350)) {
        STEP(work, kStepAtDoor);
    } else {
        work->mActs->mWantedYaw = fn_7F17427C(&work->mControl->mPosition, &work->mActs->mGoTo);
        work->x314_++;
    }
}

static void StepAtDoor(WatcherWork* work) {
    work->mActs->mOrders = kOrderGo;
    if (work->mActs->xf4c_ != 0 || work->x314_ > 300) {
        STEP(work, kStepOpen);
    } else {
        work->mActs->mWantedYaw = work->mActs->mAimYaw;
        work->x314_++;
    }
}

static void StepOpen(WatcherWork* work) {
    ZoneDoor* door;

    if (work->x314_ == 0) {
        door = ZoneDoorAt(work->mGoal.mPlace);
        if (door != NULL) {
            ZoneDoorAsk(door, 100, 5, 0);
        }
        work->mActs->mOrders = kOrderDoor;
    }
    if (work->mActs->xf4c_ != 0) {
        STEP(work, kStepLook);
    } else {
        work->x314_++;
    }
}

static void StepNext(WatcherWork* work) {
    s32 distance;
    Spot* spot;

    if (gState->x13e_ == 2) {
        work->mActs->mOrders = kOrderStand;
    } else {
        work->x334_ |= 0x10200;
    }
    if (work->x314_ == 0) {
        work->mActs->mWantedYaw = fn_7F17427C(&work->mControl->mPosition, &work->mGoal.mAt);
    }
    if (work->x314_ % 20 == 19) {
        distance = NextSpot(work);
        if (distance >= 0) {
            if (distance > work->mLookLength / 2) {
                spot = SpotFind(work->x264_, work->x262_);
                if (ZoneMarkedOnWay2(work->mControl->mPlace, spot->mPlace) < 0) {
                    work->x30c_ = kStepGo;
                }
            }
            work->x314_ = 0;
            return;
        }
        spot = SpotFind(work->x264_, work->x262_);
        if (spot != NULL) {
            if (ZoneMarkedOnWay2(work->mControl->mPlace, spot->mPlace) < 0) {
                STEP(work, kStepGo);
                return;
            }
            if (spot->mValue & kSpotIsHiding) {
                STEP(work, kStepSign);
                return;
            }
        }
        STEP(work, kStepLook);
    } else {
        work->x314_++;
    }
}

static void StepThere(WatcherWork* work) {
    if (gState->x13e_ == 2) {
        work->mActs->mOrders = kOrderStand;
    } else {
        work->x334_ |= 0x10200;
    }
    if (work->x314_ == 60) {
        if (work->x2ec_ & 0x20) {
            fn_7F12A928(work->mActs, 12, 0x8006);
        } else if (work->x2ec_ & kSpotReports) {
            fn_7F12A928(work->mActs, 12, 0x8000);
        } else {
            fn_7F12A928(work->mActs, 12, 0x8005);
            if (gState->x13e_ != 2) {
                fn_7F16D01C(0x144, work);
            }
        }
    }
    if (work->x314_ == 180) {
        if (GoalHasDoor(work)) {
            STEP(work, kStepToDoor);
        } else {
            if ((work->x2ec_ & kSpotReports) && gState->x13e_ != 2) {
                BeginReport(work, 0x10000012, kSearches);
            } else {
                work->x254_ &= ~kSearches;
                work->x30c_ = kStepDone;
            }
            work->x314_ = 0;
        }
    } else {
        work->x314_++;
    }
}

static void StepSign(WatcherWork* work) {
    if (work->x314_ == 1) {
        work->mActs->mWantedYaw = fn_7F17427C(&work->mControl->mPosition, &work->mGoal.mAt);
    }
    if (work->x314_ == 60) {
        work->mActs->mOrders = kOrderSign;
    }
    if (work->x314_ > 60 && work->mActs->xf4c_ != 0) {
        STEP(work, kStepLook);
    } else {
        work->x314_++;
    }
}

static void StepLook(WatcherWork* work) {
    s32 zone, turn;

    if (work->x314_ == 200 && !(work->x324_ & 0x80)) {
        fn_7F12A928(work->mActs, 12, 0x8005);
        fn_7F16D01C(0x144, work);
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
        if (turn > 0x400) {         /* never */
            work->mActs->mWantedYaw = work->mActs->mAimYaw;
        }
        work->x334_ |= 0x800;
    } else if (work->x314_ > 180 && gState->x13e_ == 2) {
        work->x334_ |= 0x400;
    }
    if (work->x314_ == 240) {
        if (work->x324_ & 0x80) {
            work->x324_ &= ~0x80;
        }
        work->x254_ &= ~kSearches;
        STEP(work, kStepDone);
    } else {
        if (gState->x13e_ == 2) {
            work->mActs->mOrders = kOrderStand;
        }
        work->x314_++;
    }
}

/* The next three: he follows the spots from where he stands, with his eyes. */
static void StepFollowFast(WatcherWork* work) {
    Spot* spot;

    work->mActs->mOrders = kOrderStand;
    work->x334_ |= 0x400;
    if (work->x314_ == 0) {
        work->mActs->mWantedYaw = fn_7F17427C(&work->mControl->mPosition, &work->mGoal.mAt);
    }
    if (work->x314_ % 6 == 5) {
        if (NextSpot(work) >= 0) {
            work->x314_ = 0;
            return;
        }
        spot = SpotFind(work->x264_, work->x262_);
        if (SpotEnds(work, spot)) {
            STEP(work, kStepGiveUp);
        } else {
            STEP(work, kStepStand);
        }
    } else {
        work->x314_++;
    }
}

static void StepFollowAlone(WatcherWork* work) {
    Spot* spot;

    work->mActs->mOrders = kOrderStand;
    work->x334_ |= 0x400;
    if (work->x314_ == 0) {
        work->mActs->mWantedYaw = fn_7F17427C(&work->mControl->mPosition, &work->mGoal.mAt);
    }
    if (work->x314_ % 6 == 5) {
        if (NextSpot(work) >= 0) {
            work->x314_ = 0;
            return;
        }
        spot = SpotFind(work->x264_, work->x262_);
        if (SpotEnds(work, spot)) {
            STEP(work, kStepGiveUp);
            return;
        }
    }
    if (work->x314_ > 60) {
        work->x254_ &= ~kSearches;
        STEP(work, kStepDone);
    } else {
        work->x314_++;
    }
}

static void StepStand(WatcherWork* work) {
    if (work->x314_ == 0) {
        work->mActs->mOrders = kOrderShrug2;
    }
    if (work->x314_ >= 0 && work->mActs->xf4c_ != 0) {
        work->x254_ &= ~kSearches;
        STEP(work, kStepDone);
    } else {
        work->x314_++;
    }
}

static void StepGiveUp(WatcherWork* work) {
    if (work->x314_ == 0) {
        work->mActs->mOrders = kOrderShrug2;
    }
    if (work->x314_ == 0) {
        fn_7F16D01C(0x160, work);
    }
    if (work->mActs->xf4c_ != 0) {
        STEP(work, kStepGo);
    } else {
        work->x314_++;
    }
}

void fn_7F14A928(WatcherWork* work) {
    switch (work->x30c_) {
    case kStepFind:
        StepFind(work);
        break;
    case kStepTurn:
        StepTurn(work);
        break;
    case kStepShrug:
        StepShrug(work);
        break;
    case kStepGoggles:
        StepGoggles(work);
        break;
    case kStepNear:
        StepNear(work);
        break;
    case kStepFollow:
        StepFollow(work);
        break;
    case kStepGo:
        StepGo(work);
        break;
    case kStepGoNear:
        StepGoNear(work);
        break;
    case kStepNext:
        StepNext(work);
        break;
    case kStepThere:
        StepThere(work);
        break;
    case kStepSign:
        StepSign(work);
        break;
    case kStepLook:
        StepLook(work);
        break;
    case kStepToDoor:
        StepToDoor(work);
        break;
    case kStepAtDoor:
        StepAtDoor(work);
        break;
    case kStepOpen:
        StepOpen(work);
        break;
    case kStepRadioOut:
        StepRadioOut(work);
        break;
    case kStepCall:
        StepCall(work);
        break;
    case kStepAlarm:
        StepAlarm(work);
        break;
    case kStepRun:
        StepRun(work);
        break;
    case kStepRunNear:
        StepRunNear(work);
        break;
    case kStepRest:
        StepRest(work);
        break;
    case kStepLeave:
        StepLeave(work);
        break;
    case kStepTurnAgain:
        StepTurnAgain(work);
        break;
    case kStepFollowFast:
        StepFollowFast(work);
        break;
    case kStepStand:
        StepStand(work);
        break;
    case kStepFollowAlone:
        StepFollowAlone(work);
        break;
    case kStepGiveUp:
        StepGiveUp(work);
        break;
    case kStepDone:
        WatcherStepDone(work);
        break;
    }
}

void fn_7F14AA44(WatcherWork* work) {
    SpotList* list;
    Spot* spot;
    Spot* before;
    s32 pace;

    work->mActs->mObey = Obey;
    work->mActs->mWantedYaw = -1;
    work->mActs->mOrders = 0;
    work->mActs->xfd8_ = -1;
    work->x254_ |= kSearches;
    list = SpotListGet(work->x264_);
    list->mValue |= kSpotIsSeen;
    spot = SpotGet(list, work->x262_);
    for (before = list->mFirst; before != spot; before = before->mNext) {
        before->mValue |= kSpotIsSeen;
    }
    spot->mValue |= kSpotIsSeen;
    fn_7F12DDC0(&work->mGoal, &spot->mPosition, spot->mPlace);
    work->x2ec_ = spot->mValue;
    work->x314_ = work->x318_ = pace = 0;
    work->mActs->mAimAt = work->mGoal.mAt;
    if (gState->x13e_ == 2) {
        pace = 5;
    }
    work->mActs->xf4e_ = pace;
    work->x30c_ = kStepFind;
    work->mLookColor = 3;
    fn_7F16DD8C(work);
}

void fn_7F14AB7C(WatcherWork* work) {
    fn_7F14AA44(work);
    work->x30c_ = kStepTurnAgain;
}

void fn_7F14ABB0(WatcherWork* work) {
    fn_7F14AA44(work);
    work->x30c_ = kStepFollowAlone;
}
