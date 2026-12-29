#include "Game/Watcher.h"

#include "Engine/GameState.h"
#include "Engine/Vector.h"
#include "Game/Control.h"
#include "Game/Effects.h"
#include "Game/Ground.h"
#include "Game/Motion.h"
#include "Game/Status.h"

/* A guard hears that something is wrong (fn_7F16A398): he reports it by radio, goes to the place, looks, and says that it was nothing.
 * What he says and why is a guess, made from the order of the steps. */

enum {                              /* bones, for a motion */
    kAllBones = 0xFFFFFF
};

enum {                              /* WatcherWork.x30c_, the step of it */
    kStepNotice = 0,
    kStepLook = 1,                  /* a motion, then his way to the place */
    kStepNear = 2,                  /* he is in the place's zone: goes to the point itself */
    kStepNothing = 3,               /* waits and says that it is over */
    kStepOver = 4,
    kStepWatch = 5,                 /* looks there for a second */
    kStepRaise = 6,                 /* a motion, then one of the last two */
    kStepSpeak = 7,                 /* by radio, for WatcherWork.x318_ frames */
    kStepThere = 8,                 /* Snake is near: ActThree */
    kStepReport = 9,                /* says that it is over */
    kStepStrike = 10,               /* Snake is near and can be hit (a guess): ActStrike */
    kStepWay = 11,                  /* to mGoal, see SetWay */
    kStepDoor = 12,                 /* to a door that is in the way */
    kStepKnock = 13,
    kStepOpen = 14
};

#define STEP(work, step) ((work)->x30c_ = (step), (work)->x314_ = 0)

static Vec4 sStrikeWay = {0.0f, -100.0f, 100.0f, 0.0f};
static Vec4 sStrikeSize = {1000.0f, 1000.0f, 1000.0f, 0.0f};

static void ActStrike(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 1);
    acts->mControl->mStep = lbl_7F493220;
    if (time == 0) {
        fn_7F125F38(acts, 0, acts->mMotion, 0, kAllBones, 40, 3);
    }
    if (time == 26) {
        fn_7F132C50(acts, 0x100000000LL, 20, &sStrikeSize, &sStrikeWay);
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

/* Three motions, one after the other. */
static void ActThree(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 1);
    if (time == 0) {
        fn_7F125F38(acts, 0, 0x3A, 0, kAllBones, 40, 3);
    }
    if (acts->mCheck(acts)) {
        return;
    }
    if (acts->mOrders != acts->xfd8_ && acts->mObey(acts)) {
        return;
    }
    if (acts->mNumbers[0] == 0x3A) {
        if (acts->mBody->mMotion->mLayers->mFlags & 1) {
            fn_7F125F38(acts, 0, 0x39, 0, kAllBones, 40, 3);
        }
    } else if (acts->mNumbers[0] == 0x39) {
        if (acts->mBody->mMotion->mLayers->mFlags & 1) {
            fn_7F125F38(acts, 0, 0x38, 0, kAllBones, 40, 3);
            fn_7F110BF4(acts->mBody->mMotion, 10.0f);
        }
    } else if (acts->mNumbers[0] == 0x38) {
        if (acts->mBody->mMotion->mLayers->mFlags & 4) {
            acts->xf4c_ = 1;
            fn_7F11599C(acts, fn_7F1263C4);
            return;
        }
    }
    if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    }
}

/* WatcherActs.mObey for all this. */
static s32 Obey(WatcherActs* acts) {
    s32 orders = acts->mOrders;

    if (orders == 0) {
        return 0;
    }
    switch (orders) {
    case 1:
        fn_7F1159D8(acts, fn_7F127290, fn_7F1261DC(acts), orders);
        break;
    case 2:
        fn_7F1159D8(acts, fn_7F1264AC, fn_7F126174(acts), orders);
        break;
    case 3:
        fn_7F1159D8(acts, fn_7F127E14, 0x15, orders);
        break;
    case 4:
        fn_7F1159D8(acts, fn_7F127094, fn_7F126174(acts), orders);
        break;
    case 5:
        fn_7F1159D8(acts, fn_7F128A98, 0x6C, orders);
        break;
    case 7:
        fn_7F1159D8(acts, fn_7F128CB4, 0x6D, orders);
        break;
    case 6:
        fn_7F1159D8(acts, fn_7F126D0C, fn_7F126204(acts), orders);
        break;
    case 8:
        fn_7F1159D8(acts, ActThree, 0x3A, orders);
        break;
    case 9:
        fn_7F1159D8(acts, ActStrike, 0x4E, orders);
        break;
    }
    return 1;
}

/* He goes to mGoal; when he is so near, or can't go on, func is called. */
static void SetWay(WatcherWork* work, void (*func)(WatcherWork* work), s32 range) {
    work->x30c_ = kStepWay;
    work->x2fc_ = func;
    if (range < 0) {
        range = 350;
    }
    work->x2ec_ = range;
    work->x2f0_ = -1;
}

static void GoWay(WatcherWork* work) {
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
                s32 yaw;

                fn_7F12981C(door, 0, &work->mActs->mGoTo, &yaw);
                work->mActs->mAimYaw = yaw;
                STEP(work, kStepDoor);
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

static void GoToDoor(WatcherWork* work) {
    if (fn_7F12D3A0(&work->mControl->mPosition, &work->mActs->mGoTo, 350)) {
        STEP(work, kStepKnock);
    } else {
        work->mActs->mWantedYaw = fn_7F17427C(&work->mControl->mPosition, &work->mActs->mGoTo);
        work->x314_++;
    }
}

static void Knock(WatcherWork* work) {
    work->mActs->mOrders = 6;
    if (work->mActs->xf4c_ != 0 || work->x314_ > 300) {
        STEP(work, kStepOpen);
    } else {
        work->mActs->mWantedYaw = work->mActs->mAimYaw;
        work->x314_++;
    }
}

static void OpenDoor(WatcherWork* work) {
    ZoneDoor* door;

    if (work->x314_ == 0) {
        door = ZoneDoorBetween(work->mState->mPlace, work->mState->x14_);
        if (door != NULL) {
            ZoneDoorAsk(door, 100, 5, 0);
        }
        work->mActs->mOrders = 7;
    }
    if (work->mActs->xf4c_ != 0) {
        work->x2fc_(work);
        work->x314_ = 0;
    } else {
        work->x314_++;
    }
}

/* What he does when he sees Snake near by. */
#define CHOOSE_BY_SNAKE(work)                                                                                                  \
    if ((work)->x18a_ == 3 && (work)->mSnakeDistance < 2000) {                                                                 \
        if ((gSnakeStatus & 0x10000000000030LL) || SnakeStatus(0, 0x8000000000000C00LL)                                        \
            || (SnakeStance() == 15 && (gSnakeStatus & 0x800))) {                                                              \
            (work)->x30c_ = kStepStrike;                                                                                       \
        } else {                                                                                                               \
            (work)->x30c_ = kStepThere;                                                                                        \
        }                                                                                                                      \
    } else {                                                                                                                   \
        (work)->x30c_ = kStepNothing;                                                                                          \
    }

static void WhenThere(WatcherWork* work) {
    if (work->mGoal.mPlace == work->mControl->mPlace) {
        work->x30c_ = kStepNear;
    } else CHOOSE_BY_SNAKE(work)
    work->x314_ = 0;
}

static void Notice(WatcherWork* work) {
    if (work->x314_ == 0) {
        fn_7F12A928(work->mActs, 12, 0x8004);
        fn_7F16D01C(0x140, work);
    }
    if (work->mActs->xf4c_ == 1) {
        if (gState->x13e_ == 2 && (work->mActs->mTraits & 2)) {
            work->x30c_ = kStepRaise;
        } else if ((work->x32c_ & 0x20) && work->mActs->mFace->mGoggles == 1) {
            work->x30c_ = kStepLook;
        } else {
            work->x30c_ = kStepWatch;
        }
        work->x314_ = 0;
    } else {
        work->mActs->mWantedYaw = fn_7F17427C(&work->mControl->mPosition, &gSnakePosition);
        work->mActs->mOrders = 4;
        work->x314_++;
    }
}

static void Watch(WatcherWork* work) {
    s32 orders;

    if (gState->x13e_ == 2) {
        work->x334_ |= 0x400;
    }
    if (work->x314_ > 60) {
        fn_7F12D9E0(&work->mGoal, &work->mSquad->mAt, work->mSquad->mMap);
        work->mActs->mAimAt = gSnakePosition;
        work->x318_ = fn_7F16D914(0xC040027, work);
        if (work->x318_ < 0) {
            work->x318_ = 100;
        }
        STEP(work, kStepSpeak);
    } else {
        orders = 2;
        if (gState->x13e_ == 2) {
            orders = 1;
        }
        work->mActs->mOrders = orders;
        work->mActs->mWantedYaw = fn_7F17427C(&work->mControl->mPosition, &gSnakePosition);
        work->x314_++;
    }
}

/* He says how Snake looks. */
static void Speak(WatcherWork* work) {
    if (gState->x13e_ == 2) {
        work->x334_ |= 0x400;
    }
    if (work->x314_ > work->x318_) {
        if (gState->x13e_ == 2) {
            if (fn_7F170398() & 0x10) {
                fn_7F16D914(0xC040037, work);
            } else if (SnakeStance() == 0) {
                fn_7F16D914(0xC04002A, work);
            } else if (SnakeStance() != 15) {
                fn_7F16D914(0xC04002C, work);
            } else if (gSnakeStatus & 0x1000000) {
                fn_7F16D914(0xC04002E, work);
            } else {
                fn_7F16D914(0xC040030, work);
            }
        } else {
            if (fn_7F170398() & 0x10) {
                fn_7F16D914(0xC040036, work);
            } else if (SnakeStance() == 0) {
                fn_7F16D914(0xC040029, work);
            } else if (SnakeStance() != 15) {
                fn_7F16D914(0xC04002B, work);
            } else if (gSnakeStatus & 0x1000000) {
                fn_7F16D914(0xC04002D, work);
            } else {
                fn_7F16D914(0xC04002F, work);
            }
        }
        SetWay(work, WhenThere, 1300);
        work->x314_ = 0;
    } else {
        if (gState->x13e_ == 2) {
            work->mActs->mOrders = 1;
        }
        work->x314_++;
    }
}

static void Raise(WatcherWork* work) {
    if (work->x314_ == 0) {
        work->mActs->mOrders = 5;
    }
    if (work->mActs->xf4c_ != 0) {
        if ((work->x32c_ & 0x20) && work->mActs->mFace->mGoggles == 1) {
            work->x30c_ = kStepLook;
        } else {
            work->x30c_ = kStepWatch;
        }
        work->x314_ = 0;
    } else {
        work->x314_++;
    }
}

static void Look(WatcherWork* work) {
    if (work->x314_ == 0) {
        work->mActs->mOrders = 3;
    }
    if (work->mActs->xf4c_ != 0) {
        SetWay(work, WhenThere, 1300);
        work->x314_ = 0;
    } else {
        work->x314_++;
    }
}

static void Near(WatcherWork* work) {
    if (gState->x13e_ == 2) {
        work->x334_ |= 0x400;
    }
    if (fn_7F12D2EC(&work->mGoal, &work->mControl->mPosition, 1300) < 0) {
        CHOOSE_BY_SNAKE(work)
        work->x314_ = 0;
    } else {
        work->mActs->mWantedYaw = work->mGoal.x10_;
        work->x314_++;
    }
}

static void Nothing(WatcherWork* work) {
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
        work->x254_ &= ~0x400000;
        STEP(work, kStepOver);
    } else {
        if (gState->x13e_ == 2) {
            work->mActs->mOrders = 1;
        }
        work->x314_++;
    }
}

static void There(WatcherWork* work) {
    if (work->x314_ == 0) {
        work->mActs->mOrders = 8;
    }
    if (work->mActs->xf4c_ == 1) {
        STEP(work, kStepReport);
    } else {
        work->mActs->mWantedYaw = work->x184_;
        work->x314_++;
    }
}

static void Strike(WatcherWork* work) {
    if (work->x314_ == 0) {
        work->mActs->mOrders = 9;
    }
    if (work->mActs->xf4c_ != 0) {
        STEP(work, kStepReport);
    } else {
        work->x314_++;
    }
}

static void Report(WatcherWork* work) {
    if (work->x314_ == 0) {
        fn_7F12A928(work->mActs, 12, 0x8005);
        if (gState->x13e_ != 2) {
            fn_7F16D01C(0x144, work);
        }
    }
    if (work->x314_ == 120) {
        work->x254_ &= ~0x400000;
        STEP(work, kStepOver);
    } else {
        work->x314_++;
    }
}

static void Over(WatcherWork* work) {
    work->x314_++;
}

/* The goal goes along with Snake while he sees him. */
static void FollowSnake(WatcherWork* work) {
    if (work->x18a_ >= 2) {
        fn_7F12D90C(work->mState, &work->mGoal, work->mSquad);
        work->mActs->mAimAt = gSnakePosition;
    } else {
        if (work->x32c_ & 0x20000) {
            fn_7F12D90C(work->mState, &work->mGoal, work->mSquad);
            work->mActs->mAimAt = gSnakePosition;
        }
        work->mActs->xf4e_ = kGoesRunning;
    }
    if (gSnakeStatus & 0x200000000000000LL) {
        work->mActs->xf4e_ = kGoesRunning;
    }
    work->x334_ |= 0x300;
}

/* Snake is farther from the place than he can see. */
static void CheckFar(WatcherWork* work) {
    if (fn_7F1742F8(&work->x2dc_, &gSnakePosition) > work->mLookLength) {
        work->mAlarm = 2;
    }
}

void fn_7F16A280(WatcherWork* work) {
    switch (work->x30c_) {
    case kStepNotice:
        Notice(work);
        CheckFar(work);
        break;
    case kStepWatch:
        Watch(work);
        CheckFar(work);
        break;
    case kStepSpeak:
        Speak(work);
        CheckFar(work);
        break;
    case kStepRaise:
        Raise(work);
        CheckFar(work);
        break;
    case kStepLook:
        Look(work);
        CheckFar(work);
        break;
    case kStepWay:
        FollowSnake(work);
        GoWay(work);
        CheckFar(work);
        break;
    case kStepDoor:
        GoToDoor(work);
        CheckFar(work);
        break;
    case kStepKnock:
        Knock(work);
        CheckFar(work);
        break;
    case kStepOpen:
        OpenDoor(work);
        CheckFar(work);
        break;
    case kStepNear:
        Near(work);
        CheckFar(work);
        break;
    case kStepNothing:
        Nothing(work);
        break;
    case kStepThere:
        There(work);
        break;
    case kStepStrike:
        Strike(work);
        break;
    case kStepReport:
        Report(work);
        break;
    case kStepOver:
        Over(work);
        break;
    }
}

void fn_7F16A398(WatcherWork* work) {
    s32 goes;

    work->mActs->mObey = Obey;
    work->mActs->mWantedYaw = -1;
    work->mActs->mOrders = 0;
    work->mActs->xfd8_ = -1;
    fn_7F1292D0(work);
    work->x254_ |= 0x400000;
    fn_7F12D9E0(&work->mGoal, &work->mSquad->mAt, work->mSquad->mMap);
    work->x2dc_ = work->mGoal.mAt;
    work->x30c_ = kStepNotice;
    work->x318_ = 0;
    work->x314_ = 0;
    work->mActs->mAimAt = gSnakePosition;
    if (ZoneWayLength(work->mControl->mPlace, work->mGoal.mPlace) > 48) {
        goes = kGoesRunning;
        if (gState->x13e_ == 2) {
            goes = 8;
        }
        work->mActs->xf4e_ = goes;
    } else {
        goes = kGoesWalking;
        if (gState->x13e_ == 2) {
            goes = kGoesAiming;
        }
        work->mActs->xf4e_ = goes;
    }
    work->mLookColor = 3;
    fn_7F16DD8C(work);
}
