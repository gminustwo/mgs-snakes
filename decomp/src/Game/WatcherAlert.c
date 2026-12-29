#include "Game/Watcher.h"

#include "Engine/GameState.h"
#include "Game/Effects.h"
#include "Game/Ground.h"
#include "Game/Status.h"

/* A guard who was alarmed a little, or was told of something (WatcherWork.x308_ is 7): he goes to where that was, speaks by radio on the
 * way, and looks round there. Near to WatcherNoise.c. What the steps show is partly a guess. */

enum { kAllBones = 0xFFFFFF };

enum {                              /* WatcherActs.mTraits: kinds of guards that move in their own way */
    kTraitA = 0x8,
    kTraitC = 0x4000,
    kTraitStays = 0x200000          /* a guess: has one place to go to */
};

enum {                              /* WatcherActs.mOrders here */
    kOrderStand = 1,
    kOrderGoggles = 2,              /* his goggles go down */
    kOrderTurn = 3,
    kOrderShrug = 4,
    kOrderGo = 5,
    kOrderDoor = 6,                 /* opens a door */
    kOrderSign = 7
};

enum {                              /* WatcherWork.x30c_ */
    kStepTurn = 0,
    kStepGoggles = 1,
    kStepNear = 2,                  /* the last bit of the way */
    kStepLook = 3,
    kStepDone = 4,
    kStepReport = 5,
    kStepShrug = 6,
    kStepSign = 7,
    kStepGo = 8,
    kStepToDoor = 9,
    kStepAtDoor = 10,
    kStepOpen = 11
};

#define STEP(work, step) ((work)->x30c_ = (step), (work)->x314_ = 0)

/* Has a motion once, then stands. */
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

/* The same for two seconds. */
static void ActTwoSeconds(WatcherActs* acts, s32 time) {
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
    if (time > 120) {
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
    case kOrderGoggles:
        fn_7F1159D8(acts, fn_7F127E14, 0x15, orders);
        break;
    case kOrderTurn:
        fn_7F1159D8(acts, fn_7F127094, fn_7F126174(acts), orders);
        break;
    case kOrderShrug:
        fn_7F1159D8(acts, fn_7F128A98, 0x6C, orders);
        break;
    case kOrderDoor:
        fn_7F1159D8(acts, fn_7F128CB4, 0x6D, orders);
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
            fn_7F1159D8(acts, ActTwoSeconds, 0x5C, orders);
        }
        break;
    }
    return 1;
}

/* He goes to his goal; then "there" is called. range: how near is enough, below 0: the usual. */
static void GoThen(WatcherWork* work, void (*there)(WatcherWork* work), s32 range) {
    work->x30c_ = kStepGo;
    work->x2fc_ = there;
    if (range < 0) {
        range = 350;
    }
    work->x2ec_ = range;
    work->x2f0_ = -1;
}

static void StepGo(WatcherWork* work) {
    s32 way;
    ZoneDoor* door;
    s32 yaw;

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
                STEP(work, kStepToDoor);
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
        door = ZoneDoorBetween(work->mState->mPlace, work->mState->x14_);
        if (door != NULL) {
            ZoneDoorAsk(door, 100, 5, 0);
        }
        work->mActs->mOrders = kOrderDoor;
    }
    if (work->mActs->xf4c_ != 0) {
        work->x2fc_(work);
        work->x314_ = 0;
    } else {
        work->x314_++;
    }
}

/* He is there. */
static void Reached(WatcherWork* work) {
    if (work->mGoal.mPlace == work->mControl->mPlace) {
        work->x30c_ = kStepNear;
    } else if ((gSnakeStatus & 0x20) && work->mSnakeDistance < 3000) {
        work->x30c_ = kStepSign;
    } else {
        work->x30c_ = kStepLook;
    }
    work->x314_ = 0;
}

static void StepTurn(WatcherWork* work) {
    if (work->x314_ == 0) {
        fn_7F12A928(work->mActs, 12, 0x8004);
        if (!(work->x330_ & 0x400)) {
            fn_7F16D01C(0x140, work);
        }
    }
    if (work->mActs->xf4c_ != 0) {
        if (gState->x13e_ == 2 && (work->mActs->mTraits & 2)) {
            work->x30c_ = kStepShrug;
        } else if ((work->x32c_ & 0x20) && work->mActs->mFace->mGoggles == 1) {
            work->x30c_ = kStepGoggles;
        } else {
            work->x30c_ = kStepReport;
        }
        work->x314_ = 0;
    } else {
        work->mActs->mWantedYaw = fn_7F17427C(&work->mControl->mPosition, &work->mGoal.mAt);
        work->mActs->mOrders = kOrderTurn;
        work->x314_++;
    }
}

static void StepReport(WatcherWork* work) {
    if (work->x314_ > 60) {
        if (gState->x13e_ == 2) {
            fn_7F16D914(0xC04001E, work);
        } else {
            fn_7F16D914(0xC04001D, work);
        }
        GoThen(work, Reached, -1);
        work->x314_ = 0;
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
    if (work->mActs->xf4c_ != 0) {
        if ((work->x32c_ & 0x20) && work->mActs->mFace->mGoggles == 1) {
            work->x30c_ = kStepGoggles;
        } else {
            work->x30c_ = kStepReport;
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
        GoThen(work, Reached, -1);
        work->x314_ = 0;
    } else {
        work->x314_++;
    }
}

static void StepNear(WatcherWork* work) {
    if (gState->x13e_ == 2) {
        work->x334_ |= 0x400;
    }
    if (fn_7F12D2EC(&work->mGoal, &work->mControl->mPosition, 500) < 0) {
        if ((gSnakeStatus & 0x20) && work->mSnakeDistance < 3000) {
            work->x30c_ = kStepSign;
        } else {
            work->x30c_ = kStepLook;
        }
        work->x314_ = 0;
    } else {
        work->mActs->mWantedYaw = work->mGoal.x10_;
        work->x314_++;
    }
}

static void StepSign(WatcherWork* work) {
    if (work->mActs->xf4c_ != 0) {
        STEP(work, kStepLook);
    } else {
        work->mActs->mOrders = kOrderSign;
        work->x314_++;
    }
}

static void StepLook(WatcherWork* work) {
    if (gState->x13e_ == 2) {
        work->x334_ |= 0x400;
    }
    if (work->x314_ == 120) {
        fn_7F12A928(work->mActs, 12, 0x8005);
        if (gState->x13e_ != 2) {
            fn_7F16D01C(0x144, work);
        }
    }
    if (work->x314_ == 150) {
        work->x254_ &= ~0x400;
        STEP(work, kStepDone);
    } else {
        if (gState->x13e_ == 2) {
            work->mActs->mOrders = kOrderStand;
        }
        work->x314_++;
    }
}

void fn_7F1478BC(WatcherWork* work) {
    switch (work->x30c_) {
    case kStepTurn:
        StepTurn(work);
        break;
    case kStepReport:
        StepReport(work);
        break;
    case kStepShrug:
        StepShrug(work);
        break;
    case kStepGoggles:
        StepGoggles(work);
        break;
    case kStepGo:
        StepGo(work);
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
    case kStepNear:
        StepNear(work);
        break;
    case kStepSign:
        StepSign(work);
        break;
    case kStepLook:
        StepLook(work);
        break;
    case kStepDone:
        WatcherStepDone(work);
        break;
    }
}

void fn_7F147958(WatcherWork* work) {
    s32 pace;

    work->mActs->mObey = Obey;
    work->mActs->mWantedYaw = -1;
    work->mActs->mOrders = 0;
    work->mActs->xfd8_ = -1;
    fn_7F1292D0(work);
    work->x254_ |= 0x400;
    if (work->mNoticed & 0x2000) {
        fn_7F12D90C(work->mState, &work->mGoal, work->mSquad);
    } else if ((work->mActs->mTraits & kTraitStays) && gSnakePosition.y < -17100.0f) {
        fn_7F12D9E0(&work->mGoal, &gSnakePosition, gSnakeControl->mMap);
    } else {
        fn_7F12D9E0(&work->mGoal, &work->mSquad->mAt, work->mSquad->mMap);
    }
    work->x30c_ = kStepTurn;
    work->x318_ = 0;
    work->x31c_ = 0;
    work->x314_ = 0;
    work->mActs->mAimAt = lbl_80580A90;
    if (ZoneWayLength(work->mControl->mPlace, work->mGoal.mPlace) > 48) {
        pace = 7;
        if (gState->x13e_ == 2) {
            pace = 8;
        }
        work->mActs->xf4e_ = pace;
    } else {
        pace = 0;
        if (gState->x13e_ == 2) {
            pace = 5;
        }
        work->mActs->xf4e_ = pace;
    }
    work->mLookColor = 3;
    fn_7F16DD8C(work);
}
