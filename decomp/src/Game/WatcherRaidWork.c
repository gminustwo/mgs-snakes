#include "Game/WatcherRaid.h"

#include "Engine/GameState.h"
#include "Engine/Vector.h"
#include "Game/BodyTie.h"
#include "Game/Effects.h"
#include "Game/Ground.h"
#include "Game/GuardTools.h"
#include "Game/Situation.h"
#include "Game/Status.h"

/* What a guard does in a raid (Game/WatcherRaid.h): he goes to the first point of his route, then from point to point, and has at each what
 * the route says there. Where it says 30000 or more he waits until the others are as far. When the raid is over he searches. What the
 * bits of WatcherWork.mNoticed and most of the states are is unknown; the states 11 to 17 are of other files. */

enum {                              /* WatcherWork.x308_, what he is about; 0 as well: he fights or raises the alarm (a guess) */
    kStateFight = 0,
    kStateWanted = 1,               /* goes where all search */
    kStateRoute = 3,                /* takes up the route */
    kStateHold = 4,
    kStateRaid = 8,                 /* goes along it */
    kStateSearch = 9,               /* the raid is over */
    kStateWay = 10,                 /* back on his own way */
    kStateCalled = 13,              /* one of them noticed something */
    kStateHurt = 17
};

enum {                              /* WatcherWork.x30c_, the step of it */
    kStepGo = 0,
    kStepStay = 1,                  /* at a point of the route */
    kStepWait = 2,
    kStepFar = 4,
    kStepNear = 5,
    kStepLook = 6,
    kStepHold = 7,
    kStepBack = 8,
    kStepBackFar = 9,
    kStepBackNear = 10,
    kStepSeek = 11,
    kStepSpeak = 12,
    kStepSign = 13,
    kStepAlone = 14,                /* somebody of the group is out of action (a guess) */
    kStepZones = 15,
    kStepHeard = 16,
    kStepStagger = 17               /* waits, each for another time */
};

enum {                              /* WatcherWay.xc08_: flags of a point */
    kPointAims = 0x2,
    kPointQuiet = 0x10,
    kPointSeeks = 0x20
};

enum { kCommands = 29 };            /* from there on the numbers in sCommands say how he goes instead */

#define STEP(work, step) ((work)->x30c_ = (step), (work)->x314_ = 0)

static s32 sCommands[32] = {        /* WatcherWay.mCommands to WatcherActs.mOrders */
    4, 4, 7, 29, 30, 31, 32, 33, 34, 35, 8, 9, 10, 11, 36, 37, 38, 39, 12, 13, 14, 15, 16, 40, 18, 22, 23, 24, 25, 26, 27, 28
};

static void BeginAgain(WatcherWork* work);
static void BeginEnd(WatcherWork* work);

/* Is that guard out of action? */
static s32 IsOut(WatcherWork* work) {
    if (work->mActs->mFlagsBefore & 0x800000000LL) {
        return 1;
    }
    return (work->mActs->mTouchFlags & 0x800LL) != 0;
}

/* Is the raid over? Then he searches. */
static s32 EndsRaid(WatcherWork* work) {
    Vec4 at;
    s32 map;

    if (gWatcherRaid->mFlags & kRaidEnds) {
        fn_7F170180(&at, &map);
        fn_7F379370(work, &at, map);
        work->x324_ &= ~0x400;
        return 1;
    }
    return 0;
}

static s32 HasNewRoute(WatcherWork* work) {
    s32 route = fn_7F16EFEC(work->mNumber);
    s32 point = fn_7F16F004(work->mNumber);

    if (work->mWay2->mPatrol != route) {
        return 1;
    }
    return point > work->mWay2->mNow;
}

static void TakeRoute(WatcherWork* work) {
    s32 route = fn_7F16EFEC(work->mNumber);
    s32 point = fn_7F16F004(work->mNumber);

    if (work->mWay2->mPatrol != route) {
        fn_7F12FCE8(work->mWay2, fn_7F16E47C(work, kGroupRoutes), route);
        work->mWay2->mNow = point - 1;
    } else if (point > work->mWay2->mNow) {
        work->mWay2->mNow = point - 1;
    }
}

static s32 CommandOrders(s32 command) {
    return command < kCommands ? command : 4;
}

static void GoAiming(WatcherWork* work) {
    work->mActs->xf4e_ = kGoesAiming;
}

/* How he goes to the next point. */
static void GoAs(WatcherWork* work, s32 command) {
    if (command < kCommands) {
        work->mActs->xf4e_ = kGoesAiming;
        return;
    }
    switch (command) {
    case 29:
        work->mActs->xf4e_ = kGoesWalking;
        break;
    case 30:
        work->mActs->xf4e_ = kGoesRunning;
        break;
    case 31:
        work->mActs->xf4e_ = kGoesAiming;
        break;
    case 32:
        work->mActs->xf4e_ = kGoesCarefully;
        break;
    case 33:
        work->mActs->xf4e_ = kGoesLeft;
        break;
    case 34:
        work->mActs->xf4e_ = kGoesRight;
        break;
    case 35:
    case 40:
        work->mActs->xf4e_ = kGoesBack;
        break;
    case 36:
        work->mActs->xf4e_ = 11;
        break;
    case 37:
        work->mActs->xf4e_ = 12;
        break;
    case 38:
        work->mActs->xf4e_ = 13;
        break;
    case 39:
        work->mActs->xf4e_ = 14;
        break;
    }
}

static s32 NextFlags(WatcherWay* way) {
    s32 next = way->mNow + 1;

    if (next >= way->mCount) {
        return -1;
    }
    return way->xa80_[next];
}

/* He looks round: the orders of one point. */
static void LookRound(WatcherWork* work) {
    s32 time;

    work->x334_ |= 0x800;
    time = work->x314_ % 270;
    if (time == 90) {
        work->mActs->mAimYaw = work->mControl->mTurn.y + 0x200;
    } else if (time == 180) {
        work->mActs->mAimYaw = work->mControl->mTurn.y - 0x200;
    } else if (time == 1) {
        work->mActs->mAimYaw = work->mControl->mTurn.y;
    }
}

static void Mark6(WatcherWork* work) {
    if (work->x314_ == 10) {
        fn_7F12A928(work->mActs, 12, 0x8006);
    }
}

static void Mark4(WatcherWork* work) {
    if (work->x314_ == 10) {
        switch (work->mActs->mOrders) {
        case 27:
            fn_7F12A928(work->mActs, 12, 0x8004);
            break;
        }
    }
}

/* The same while he goes. */
static void LookRoundWalking(WatcherWork* work) {
    s32 yaw;
    s32 time;

    work->x334_ |= 0x800;
    yaw = work->mControl->mTurn.y & 0xFFF;
    time = work->x314_ % 270;
    if (time == 60) {
        work->mActs->mAimYaw = yaw + 0x200;
    } else if (time == 120) {
        work->mActs->mAimYaw = yaw - 0x200;
    } else if (work->x314_ % 180 == 2) {
        work->mActs->mAimYaw = yaw;
    }
}

/* The door in front of him opens. */
static void OpenDoor(WatcherWork* work) {
    ZoneDoor* door;
    s32 next;

    if (work->x30c_ == kStepStay && work->x314_ == 0) {
        next = fn_7F129F98(work->mControl->mPlace, work->mControl->mRotation.y);
        door = ZoneDoorBetween(work->mControl->mPlace, next);
        if (door != NULL) {
            ZoneDoorAsk(door, 100, 5, 0);
        }
    }
}

/* Is his time at a point over? 1: yes, 2: not, and somebody of the group is out of action. */
static s32 StayIsOver(WatcherWork* work) {
    if (work->mWay2->xc02_ >= 29000) {
        work->mRaidStep = work->mWay2->xc02_;
        if (fn_7F16E47C(work, kGroupLeast) >= work->mRaidStep) {
            return 1;
        }
        if (work->x314_ >= 180 && fn_7F1724E0(work->mSquad, work->x130_, work->x132_, 0x100080006004LL)) {
            return 2;
        }
        return 0;
    }
    switch (work->mWay2->xc02_) {
    case -4:                        /* until he has spoken, see Speak */
        break;
    case -1:                        /* until the motion is over */
        if (work->mActs->xf4c_) {
            return 1;
        }
        break;
    default:
        if (work->mWay2->xc02_ <= 0) {
            return 1;
        }
        work->mWay2->xc02_--;
        break;
    }
    return 0;
}

static void Speak(WatcherWork* work) {
    s32 time;

    if (work->x314_ == 0) {
        time = fn_7F16D604(0, work->mWay2->mPatrol, work->mWay2->mNow, 0x4041000, work);
        if (work->mWay2->xc02_ == -4) {
            work->mWay2->xc02_ = time;
        }
    }
}

static void ObeyPoint(WatcherWork* work) {
    work->mActs->mOrders = work->mWay2->xc00_;
    switch (work->mActs->mOrders) {
    case 11:
        LookRound(work);
        break;
    case 18:
        Mark6(work);
        break;
    case 16:
        OpenDoor(work);
        break;
    case 27:
        Mark4(work);
        break;
    }
}

static void ObeyWalking(WatcherWork* work) {
    switch (sCommands[work->mWay2->mCommands[work->mWay2->mNow]]) {
    case 40:
        LookRoundWalking(work);
        break;
    }
}

static void Sound(WatcherWork* work) {
    if (work->mWay2->xc08_ & kPointQuiet) {
        return;
    }
    switch (work->mActs->mOrders) {
    case 12:
        if (work->x314_ == 20) {
            fn_7F16D01C(0x130, work);
        }
        break;
    case 7:
        if (work->x314_ == 20) {
            fn_7F16D01C(0x15C, work);
        }
        break;
    case 14:
        if (work->x314_ == 20) {
            fn_7F16D01C(0x160, work);
        }
        break;
    case 13:
        if (work->x314_ == 20) {
            fn_7F16D01C(0x15C, work);
        }
        break;
    }
}

static void TurnAsPoint(WatcherWork* work) {
    s32 yaw = work->mWay2->xc04_;

    if (yaw == -2) {
        yaw = fn_7F17427C(&work->mControl->mPosition, &work->mActs->mAimAt);
    }
    if (work->mControl->mTurn.y != yaw) {
        work->mActs->mWantedYaw = yaw;
    }
}

static void ReadPoint(WatcherWork* work) {
    WatcherWay* way = work->mWay2;
    s32 now = way->mNow;

    way->xc00_ = CommandOrders(sCommands[way->mCommands[now]]);
    way->xc02_ = way->x980_[now];
    way->xc04_ = way->mYaws[now];
    way->xc06_ = way->xa80_[now];
    way->xc08_ = way->xa80_[now];
    work->mActs->mAimAt = way->mPoints2[now];
}

/* The first point where he waits for the others counts as reached. */
static void SkipWait(WatcherWork* work) {
    s32 i;

    for (i = 0; i < work->mWay2->mCount; i++) {
        if (work->mWay2->x980_[i] == 30000) {
            return;
        }
        if (work->mWay2->x980_[i] > 30000) {
            work->mRaidStep = 30000;
            return;
        }
    }
}

/* The steps of taking up the route. */
static void Stagger(WatcherWork* work) {
    if (work->x314_ > work->mNumber * 15) {
        STEP(work, kStepFar);
    } else {
        work->x314_++;
    }
}

static void RouteFar(WatcherWork* work) {
    s32 route;

    if (work->x314_ == 0) {
        route = fn_7F16EFEC(work->mNumber);
        fn_7F12FCE8(work->mWay2, fn_7F16E47C(work, kGroupRoutes), route);
        work->mWay2->mPatrol = route;
        work->mWay2->mNow = fn_7F16F004(work->mNumber);
        ReadPoint(work);
        fn_7F12D7D4(work->mWay2, &work->mGoal);
    }
    if (fn_7F12D3A0(&work->mControl->mPosition, &work->mGoal.mAt, 350)) {
        SkipWait(work);
        work->x308_ = kStateRaid;
        STEP(work, kStepGo);
    } else if (fn_7F12D1BC(work->mState, &work->mGoal, work->mControl, work->x314_)) {
        work->mActs->mWantedYaw = work->mGoal.x10_;
        STEP(work, kStepNear);
    } else {
        work->mActs->mWantedYaw = work->mGoal.x10_;
        work->x314_++;
    }
}

static void RouteNear(WatcherWork* work) {
    if (fn_7F12D2EC(&work->mGoal, &work->mControl->mPosition, 350) < 0) {
        SkipWait(work);
        work->x308_ = kStateRaid;
        STEP(work, kStepGo);
    } else {
        work->mActs->mWantedYaw = work->mGoal.x10_;
        work->x314_++;
    }
}

static void RouteWait(WatcherWork* work) {
    if (work->x314_ == 0) {
        work->mActs->mWantedYaw = work->mWay2->xc04_;
    } else if (work->mWay2->xc06_ != 1) {
        work->mActs->mOrders = work->mWay2->xc00_;
    }
    if (work->mWay2->xc08_ & kPointAims) {
        work->x334_ |= 0x400;
    } else if (work->mWay->xc08_ & 5) {
        work->x334_ |= 0x300;
    }
    if (fn_7F16E47C(work, kGroupLeast) == 2) {
        work->x308_ = 5;
        work->x30c_ = kStepLook;
        work->x314_ = 0;
        if (NextFlags(work->mWay2) == 1) {
            fn_7F12D6DC(work->mWay2);
            ReadPoint(work);
        }
    } else {
        work->x314_++;
    }
}

/* The steps of the raid. */
static void RaidBackFar(WatcherWork* work) {
    if (fn_7F12D1BC(work->mState, &work->mGoal, work->mControl, work->x314_)) {
        work->mActs->mWantedYaw = work->mGoal.x10_;
        STEP(work, kStepBackNear);
    } else {
        work->mActs->mWantedYaw = work->mGoal.x10_;
        work->x314_++;
    }
}

static void RaidBackNear(WatcherWork* work) {
    if (fn_7F12D2EC(&work->mGoal, &work->mControl->mPosition, 350) < 0) {
        ReadPoint(work);
        work->x308_ = kStateRaid;
        STEP(work, kStepGo);
    } else {
        work->mActs->mWantedYaw = work->mGoal.x10_;
        work->x314_++;
    }
}

static void RaidGo(WatcherWork* work) {
    WatcherWay* way;

    if (work->mWay2->xc08_ & kPointAims) {
        work->x334_ |= 0x400;
    } else if (work->mWay->xc08_ & 5) {
        work->x334_ |= 0x300;
    }
    if (fn_7F12D2EC(&work->mGoal, &work->mControl->mPosition, work->x314_ == 0 ? 400 : 350) < 0) {
        way = work->mWay2;
        if (way->xc08_ & kPointSeeks) {
            STEP(work, kStepSeek);
            return;
        }
        fn_7F16F1B8(fn_7F16E47C(work, kGroupRoutes), way->mPatrol, way->mNow);
        TurnAsPoint(work);
        if (work->mWay2->xc02_ == 0) {
            if (HasNewRoute(work)) {
                TakeRoute(work);
            }
            if (EndsRaid(work)) {
                return;
            }
            fn_7F12D748(work->mWay2, &work->mGoal);
            ReadPoint(work);
            GoAs(work, sCommands[work->mWay2->mCommands[work->mWay2->mNow]]);
            work->mActs->mWantedYaw = -1;
        } else {
            GoAiming(work);
            ObeyPoint(work);
            work->x30c_ = kStepStay;
        }
        work->x314_ = 0;
    } else {
        ObeyWalking(work);
        work->mActs->mWantedYaw = work->mGoal.x10_;
        work->x314_++;
    }
}

/* He goes exactly to the point (WatcherActs.mGoTo). */
static void RaidSeek(WatcherWork* work) {
    if (work->mWay2->xc08_ & kPointAims) {
        work->x334_ |= 0x400;
    } else if (work->mWay->xc08_ & 5) {
        work->x334_ |= 0x300;
    }
    if (work->x314_ == 0) {
        work->mActs->mGoTo = work->mGoal.mAt;
    }
    TurnAsPoint(work);
    work->mActs->mOrders = 17;
    if (work->mActs->xf4c_) {
        fn_7F16F1B8(fn_7F16E47C(work, kGroupRoutes), fn_7F16EFEC(work->mNumber), work->mWay2->mNow);
        TurnAsPoint(work);
        if (work->mWay2->xc02_ == 0) {
            if (HasNewRoute(work)) {
                TakeRoute(work);
            }
            if (EndsRaid(work)) {
                return;
            }
            fn_7F12D748(work->mWay2, &work->mGoal);
            ReadPoint(work);
            GoAs(work, sCommands[work->mWay2->mCommands[work->mWay2->mNow]]);
            work->x30c_ = kStepGo;
            work->mActs->mWantedYaw = -1;
        } else {
            GoAiming(work);
            ObeyPoint(work);
            work->x30c_ = kStepStay;
        }
        work->x314_ = 0;
    } else {
        work->x314_++;
    }
}

static void RaidStay(WatcherWork* work) {
    s32 over;

    if (work->mWay2->xc08_ & kPointAims) {
        work->x334_ |= 0x400;
    } else if (work->mWay->xc08_ & 5) {
        work->x334_ |= 0x300;
    }
    over = StayIsOver(work);
    if (over == 2) {
        STEP(work, kStepAlone);
        return;
    }
    if (over == 1) {
        if (work->mWay2->mNow + 1 < work->mWay2->mCount) {
            if (HasNewRoute(work)) {
                TakeRoute(work);
            }
            if (EndsRaid(work)) {
                return;
            }
            fn_7F12D748(work->mWay2, &work->mGoal);
            ReadPoint(work);
            GoAs(work, sCommands[work->mWay2->mCommands[work->mWay2->mNow]]);
            work->x30c_ = kStepGo;
        } else {
            if (HasNewRoute(work)) {
                TakeRoute(work);
                return;
            }
            if (EndsRaid(work)) {
                return;
            }
            work->x25e_ = 0;
            fn_7F12D940(work->mWay, (s32)work->mState, &work->mGoal, &work->mControl->mPosition);
            work->mRaidStep = 30200;
            work->x308_ = kStateWay;
            work->x30c_ = kStepBack;
            work->mActs->xf4e_ = kGoesRunning;
        }
        work->x314_ = 0;
        return;
    }
    Speak(work);
    ObeyPoint(work);
    if (work->x314_ == 0) {
        TurnAsPoint(work);
    }
    Sound(work);
    work->x314_++;
}

static void WayBack(WatcherWork* work) {
    if (fn_7F12D1BC(work->mState, &work->mGoal, work->mControl, work->x314_)) {
        STEP(work, kStepWait);
    }
    work->mActs->mWantedYaw = work->mGoal.x10_;
    work->x314_++;
}

/* Every second he aims into another zone next to his; after four the raid is over. */
static void RaidAlone(WatcherWork* work) {
    s32 zone;
    s32 turn;

    if (work->x314_ == 0) {
        fn_7F12A928(work->mActs, 12, 0x8005);
        fn_7F16D01C(0x140, work);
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
    }
    if (EndsRaid(work)) {
        return;
    }
    if (work->x314_ >= 240) {
        fn_7F14BA2C();
    }
    work->x314_++;
}

/* The steps when the raid is over. */
static void SearchSign(WatcherWork* work) {
    if (work->x314_ == 0) {
        work->mActs->mOrders = 12;
    }
    if (work->x314_ == 20) {
        fn_7F16D01C(0x130, work);
    }
    if (work->mActs->xf4c_ == 1) {
        STEP(work, kStepLook);
    } else {
        work->x314_++;
    }
}

static void SearchSpeak(WatcherWork* work) {
    work->x320_ |= 8;
    if (work->x314_ == 0) {
        work->x318_ = work->x314_ + fn_7F16D914(0xC000011, work);
        if (work->x318_ < 0) {
            work->x318_ = work->x314_ + 240;
        }
    }
    if (work->x314_ == work->x318_) {
        work->x25e_ = 0;
        STEP(work, kStepWait);
    } else {
        work->mActs->mOrders = 21;
        work->x314_++;
    }
}

static void SearchLook(WatcherWork* work) {
    work->x25e_ = 0;
    if (!EndsRaid(work)) {
        if (work->mSquad->mSearch == 0) {
            STEP(work, kStepZones);
        } else {
            work->x314_++;
        }
    }
}

static void SearchZones(WatcherWork* work) {
    s32 zone;
    s32 turn;

    if (EndsRaid(work)) {
        return;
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
        work->x334_ |= 0x400;
    }
    if (work->x314_ > 320) {
        work->x314_ = 0;
        return;
    }
    if (gState->x13e_ == 2) {
        work->mActs->mOrders = 4;
    }
    work->x314_++;
}

static void SearchWait(WatcherWork* work) {
    if (EndsRaid(work)) {
        return;
    }
    work->x314_++;
}

/* The steps to where all search. */
static void WantedFar(WatcherWork* work) {
    if (fn_7F12D1BC(work->mState, &work->mGoal, work->mControl, work->x314_)) {
        work->mActs->mWantedYaw = work->mGoal.x10_;
        STEP(work, kStepNear);
    } else if (fn_7F174404(&work->mControl->mPosition, &work->mGoal.mAt) < work->mNumber * 500 + 350) {
        work->x30c_ = kStepWait;
        work->x314_ = 0;
        work->mRaidStep = 1;
    } else {
        work->mActs->mWantedYaw = work->mGoal.x10_;
        work->x314_++;
    }
}

static void WantedNear(WatcherWork* work) {
    if (fn_7F12D2EC(&work->mGoal, &work->mControl->mPosition, work->mNumber * 500 + 350) < 0) {
        work->x30c_ = kStepWait;
        work->x314_ = 0;
        work->mRaidStep = 1;
    } else {
        work->mActs->mWantedYaw = work->mGoal.x10_;
        work->x314_++;
    }
}

static void WantedWait(WatcherWork* work) {
    work->mActs->mOrders = 4;
    if (fn_7F16E47C(work, kGroupLeast) == 2) {
        work->x308_ = kStateHold;
        work->x30c_ = kStepHold;
        work->x314_ = 0;
    } else {
        work->x314_++;
    }
}

static void HoldWait(WatcherWork* work) {
    if (work->x314_ > 150) {
        work->mRaidStep = 11;
        work->x25e_ = 0;
    }
    work->x314_++;
}

/* He was called: he turns to where it was, and to a noise that he hears then. */
static void CalledWait(WatcherWork* work) {
    work->mActs->mOrders = 4;
    work->x320_ |= 0x20;
    if (work->x314_ == 30 && fn_7F1742F8(&work->mControl->mPosition, &gWatcherRaid->mNoticedAt) < 6000) {
        work->mActs->mWantedYaw = fn_7F17427C(&work->mControl->mPosition, &gWatcherRaid->mNoticedAt);
    }
    if (work->x314_ >= 180 && fn_7F1724E0(work->mSquad, work->x130_, work->x132_, 0x100080006004LL)) {
        work->x308_ = kStateRaid;
        work->x30c_ = kStepAlone;
        work->x314_ = 0;
    } else if (work->mNoticed & 1) {
        work->mActs->mWantedYaw = fn_7F17427C(&work->mControl->mPosition, &gNoisePlace);
        STEP(work, kStepHeard);
    } else {
        work->x314_++;
    }
}

static void CalledHeard(WatcherWork* work) {
    work->mActs->mOrders = 4;
    work->x320_ |= 0x20;
    if (work->x314_ == 0) {
        fn_7F12A928(work->mActs, 12, 0x8004);
    }
    if (work->x314_ >= 120) {
        STEP(work, kStepWait);
    } else {
        work->x314_++;
    }
}

static void OnRoute(WatcherWork* work) {
    switch (work->x30c_) {
    case kStepStagger:
        Stagger(work);
        break;
    case kStepFar:
        RouteFar(work);
        break;
    case kStepNear:
        RouteNear(work);
        break;
    case kStepWait:
        RouteWait(work);
        break;
    case 3:
        break;
    }
}

static void InRaid(WatcherWork* work) {
    switch (work->x30c_) {
    case kStepGo:
        RaidGo(work);
        break;
    case kStepSeek:
        RaidSeek(work);
        break;
    case kStepStay:
        RaidStay(work);
        break;
    case kStepBackFar:
        RaidBackFar(work);
        break;
    case kStepBackNear:
        RaidBackNear(work);
        break;
    case kStepAlone:
        RaidAlone(work);
        break;
    }
}

static void InSearch(WatcherWork* work) {
    switch (work->x30c_) {
    case kStepSign:
        SearchSign(work);
        break;
    case kStepSpeak:
        SearchSpeak(work);
        break;
    case kStepLook:
        SearchLook(work);
        break;
    case kStepZones:
        SearchZones(work);
        break;
    case kStepWait:
        SearchWait(work);
        break;
    }
}

static void ToWanted(WatcherWork* work) {
    switch (work->x30c_) {
    case kStepFar:
        WantedFar(work);
        break;
    case kStepNear:
        WantedNear(work);
        break;
    case kStepWait:
        WantedWait(work);
        break;
    }
}

static void OnHold(WatcherWork* work) {
    switch (work->x30c_) {
    case kStepHold:
        HoldWait(work);
        break;
    case kStepWait:
        break;
    }
}

static void WhenCalled(WatcherWork* work) {
    switch (work->x30c_) {
    case kStepWait:
        CalledWait(work);
        break;
    case kStepHeard:
        CalledHeard(work);
        break;
    }
}

static void OnWay(WatcherWork* work) {
    switch (work->x30c_) {
    case kStepBack:
        WayBack(work);
        break;
    case kStepWait:
        break;
    }
}

/* Snake can't be seen when it begins (a guess). */
#define HIDE(work)               \
    if (fn_7F1293F0()) {         \
        (work)->x324_ |= 0x40;   \
    }

/* What he does about what he noticed, for each state: as in Game/WatcherPartner.c later ones overrule the earlier ones. */
static void NoticeOnRoute(WatcherWork* work) {
    if (work->mNoticed & 0x40) {
        if (IsOut(work->x2d8_)) {
            work->x308_ = kStateFight;
            fn_7F13DB28(work);
            HIDE(work);
        } else if (fn_7F16E304(work, work->x2d8_)) {
            work->x308_ = 16;
            fn_7F13FB78(work);
        }
    }
    if (work->mNoticed & 0x1000) {
        work->x308_ = kStateFight;
        fn_7F13DA00(work);
    }
    if (work->mNoticed & 0x4000000) {
        work->x308_ = kStateFight;
        fn_7F13DB28(work);
    }
    if (work->mNoticed & 0x10) {
        work->x308_ = kStateFight;
        fn_7F13DB28(work);
    }
    if (work->mNoticed & 0x6000) {
        work->x308_ = kStateFight;
        fn_7F13DB28(work);
    }
    if (work->mNoticed & 0x400000) {
        work->x308_ = kStateFight;
        fn_7F13DB28(work);
    }
    if (work->mNoticed & 0x200) {
        work->x308_ = kStateFight;
        fn_7F13DB28(work);
    }
    if (work->mNoticed & 0x800) {
        work->x308_ = kStateFight;
        fn_7F13DB28(work);
        HIDE(work);
    }
    if (work->mAlarm >= 2) {
        work->x308_ = kStateFight;
        fn_7F13DB28(work);
    }
    if (work->x186_ == 3) {
        work->x308_ = kStateFight;
        fn_7F13DB28(work);
    }
}

static void NoticeInRaid(WatcherWork* work) {
    if (work->mNoticed & 0x10000) {
        work->x308_ = 14;
        if (gWatcherRaid->mFlags & 1) {
            fn_7F14ABB0(work);
        } else {
            fn_7F14AB7C(work);
            gWatcherRaid->mFlags |= 1;
        }
    }
    if ((work->mNoticed & 0x10) && fn_7F16E38C(&gSnakePosition)) {
        work->x308_ = 15;
        fn_7F1384C0(work);
    }
    if (work->mNoticed & 0x20000) {
        work->x308_ = 15;
        fn_7F1384F4(work);
    }
    if (work->mNoticed & 0x1) {
        if (gWatcherRaid->mNoticedTimes > 1) {
            work->x308_ = kStateFight;
            fn_7F13DB28(work);
            HIDE(work);
        } else {
            work->x308_ = 11;
            fn_7F146B8C(work);
            return;
        }
    }
    if (work->mNoticed & 0x40) {
        if (IsOut(work->x2d8_)) {
            work->x308_ = kStateFight;
            fn_7F13DB28(work);
            HIDE(work);
        } else if (fn_7F16E304(work, work->x2d8_)) {
            work->x308_ = 16;
            fn_7F13FB78(work);
        }
    }
    if (work->mNoticed & 0x1000) {
        work->x308_ = kStateFight;
        fn_7F13DA00(work);
    }
    if (work->mNoticed & 0x4200000) {
        work->x308_ = kStateFight;
        fn_7F13DC20(work);
        HIDE(work);
    }
    if (work->mAlarm > 0 || (work->mNoticed & 0x6000)) {
        work->x308_ = kStateFight;
        fn_7F13DB28(work);
        HIDE(work);
        return;
    }
    if (work->mNoticed & 0x400000) {
        work->x308_ = kStateFight;
        fn_7F13DB28(work);
        HIDE(work);
    }
    if (work->mNoticed & 0x200) {
        work->x308_ = kStateFight;
        fn_7F13DB28(work);
        HIDE(work);
    }
    if (work->mAlarm >= 2) {
        work->x308_ = kStateFight;
        fn_7F13DB28(work);
        HIDE(work);
    }
    if (work->mNoticed & 0x800) {
        work->x308_ = kStateFight;
        fn_7F13DB28(work);
        HIDE(work);
    }
    if (work->x186_ == 3) {
        work->x308_ = kStateFight;
        fn_7F13DB28(work);
    }
}

static void NoticeInSearch(WatcherWork* work) {
    if (work->mNoticed & 0x1) {
        work->x25e_ = 0;
        work->x324_ &= ~0x80;
        work->x308_ = 11;
        fn_7F146B8C(work);
    }
    if ((work->mNoticed & 0x40) && IsOut(work->x2d8_)) {
        work->x308_ = kStateFight;
        fn_7F13DB28(work);
        HIDE(work);
    }
    if (work->mNoticed & 0x1000) {
        work->x308_ = kStateFight;
        fn_7F13DA00(work);
    }
    if (work->mNoticed & 0x4200000) {
        work->x308_ = kStateFight;
        fn_7F13DC20(work);
        HIDE(work);
    }
    if (work->mAlarm > 0 || (work->mNoticed & 0x6000)) {
        work->x308_ = kStateFight;
        fn_7F13DB28(work);
        HIDE(work);
        return;
    }
    if ((work->mNoticed & 0x10) && (gSnakeStatus & 0x80000000000LL)) {
        work->x308_ = kStateFight;
        fn_7F13DB28(work);
    }
    if (work->mAlarm > 0 || (work->mNoticed & 0x6000)) {
        work->x308_ = kStateFight;
        fn_7F13DB28(work);
        HIDE(work);
    }
    if (work->mNoticed & 0x400000) {
        work->x308_ = kStateFight;
        fn_7F13DB28(work);
    }
    if (work->mNoticed & 0x200) {
        work->x308_ = kStateFight;
        fn_7F13DB28(work);
        HIDE(work);
    }
    if (work->mAlarm >= 2) {
        work->x308_ = kStateFight;
        fn_7F13DB28(work);
        HIDE(work);
    }
    if (work->mNoticed & 0x800) {
        work->x308_ = kStateFight;
        fn_7F13DB28(work);
        HIDE(work);
    }
    if (work->x186_ == 3) {
        work->x308_ = kStateFight;
        fn_7F13DB28(work);
    }
}

static void Notice11(WatcherWork* work) {
    if (work->mNoticed & 0x20000) {
        work->x308_ = 15;
        fn_7F1384F4(work);
    }
    if (work->mNoticed & 0x40) {
        if (IsOut(work->x2d8_)) {
            work->x308_ = kStateFight;
            fn_7F13DB28(work);
            HIDE(work);
        } else if (fn_7F16E304(work, work->x2d8_)) {
            work->x308_ = 16;
            fn_7F13FB78(work);
        }
    }
    if ((work->mNoticed & 0x10) && (gSnakeStatus & 0x80000000000LL)) {
        work->x308_ = kStateFight;
        fn_7F13DB28(work);
    }
    if (work->mNoticed & 0x4200000) {
        work->x308_ = kStateFight;
        fn_7F13DC20(work);
        HIDE(work);
    }
    if (work->mAlarm > 0 || (work->mNoticed & 0x6000)) {
        work->x308_ = kStateFight;
        fn_7F13DB28(work);
        HIDE(work);
        return;
    }
    if (work->mNoticed & 0x800) {
        work->x308_ = kStateFight;
        fn_7F13DB28(work);
        HIDE(work);
    }
    if (work->mNoticed & 0x1000) {
        work->x308_ = kStateFight;
        fn_7F13DA00(work);
    }
    if (work->mNoticed & 0x400000) {
        work->x308_ = kStateFight;
        fn_7F13DB28(work);
    }
    if (work->mNoticed & 0x200) {
        work->x308_ = kStateFight;
        fn_7F13DB28(work);
        HIDE(work);
    }
    if (work->mAlarm > 8) {
        work->x308_ = kStateFight;
        fn_7F13DB28(work);
        HIDE(work);
    }
    if (work->x186_ == 3) {
        work->x308_ = kStateFight;
        fn_7F13DB28(work);
    }
}

static void Notice14(WatcherWork* work) {
    if (work->mNoticed & 0x20000) {
        work->x308_ = 15;
        fn_7F1384F4(work);
    }
    if (work->mNoticed & 0x1) {
        if (gWatcherRaid->mNoticedTimes > 1) {
            work->x308_ = kStateFight;
            fn_7F13DB28(work);
            HIDE(work);
        } else if (work->mNoticed & 1) {
            ZoneDoor* door = ZoneDoorAt(fn_7F1025F8(gNoiseMap, &gNoisePlace, -1));
    
            if (door != NULL && (door->mFlags & 0x41) == 0x41 && !(door->mFlags & 0x88)) {
                fn_7F1298AC(work);
                work->x308_ = 11;
                fn_7F146B8C(work);
            }
        }
    }
    if (work->mNoticed & 0x40) {
        if (IsOut(work->x2d8_)) {
            work->x308_ = kStateFight;
            fn_7F13DB28(work);
            HIDE(work);
        } else if (fn_7F16E304(work, work->x2d8_)) {
            work->x308_ = 16;
            fn_7F13FB78(work);
        }
    }
    if ((work->mNoticed & 0x10) && (gSnakeStatus & 0x80000000000LL)) {
        work->x308_ = kStateFight;
        fn_7F13DB28(work);
    }
    if (work->mNoticed & 0x4200000) {
        fn_7F1298AC(work);
        work->x308_ = kStateFight;
        fn_7F13DC20(work);
        HIDE(work);
    }
    if (work->mAlarm > 0 || (work->mNoticed & 0x6000)) {
        work->x308_ = kStateFight;
        fn_7F13DB28(work);
        HIDE(work);
        return;
    }
    if (work->mNoticed & 0x800) {
        work->x308_ = kStateFight;
        fn_7F13DB28(work);
        HIDE(work);
    }
    if (work->mNoticed & 0x1000) {
        work->x308_ = kStateFight;
        fn_7F13DA00(work);
    }
    if (work->mNoticed & 0x400000) {
        work->x308_ = kStateFight;
        fn_7F13DB28(work);
    }
    if (work->mNoticed & 0x200) {
        fn_7F1298AC(work);
        work->x308_ = kStateFight;
        fn_7F13DB28(work);
        HIDE(work);
    }
    if (work->x186_ == 3) {
        fn_7F1298AC(work);
        work->x308_ = kStateFight;
        fn_7F13DB28(work);
    }
}

static void Notice15(WatcherWork* work) {
    if ((work->mNoticed & 0x40) && IsOut(work->x2d8_)) {
        work->x308_ = kStateFight;
        fn_7F13DB28(work);
        HIDE(work);
    }
    if (work->mNoticed & 0x4200000) {
        fn_7F1298AC(work);
        work->x308_ = kStateFight;
        fn_7F13DC20(work);
        HIDE(work);
    }
    if (work->mNoticed & 0x800) {
        work->x308_ = kStateFight;
        fn_7F13DB28(work);
        HIDE(work);
    }
    if (work->mNoticed & 0x1000) {
        work->x308_ = kStateFight;
        fn_7F13DA00(work);
    }
    if (work->mNoticed & 0x400000) {
        work->x308_ = kStateFight;
        fn_7F13DB28(work);
    }
    if (work->mNoticed & 0x200) {
        work->x308_ = kStateFight;
        fn_7F13DB28(work);
    }
    if (work->mAlarm >= 2) {
        work->x308_ = kStateFight;
        fn_7F13DB28(work);
    }
    if (work->x186_ == 3) {
        work->x308_ = kStateFight;
        fn_7F13DB28(work);
    }
}

static void NoticeWhenCalled(WatcherWork* work) {
    if (work->mNoticed & 0x40) {
        if (IsOut(work->x2d8_)) {
            work->x308_ = kStateFight;
            fn_7F13DB28(work);
            HIDE(work);
        } else if (fn_7F16E304(work, work->x2d8_)) {
            work->x308_ = 16;
            fn_7F13FB78(work);
        }
    }
    if ((work->mNoticed & 0x10) && (gSnakeStatus & 0x80000000000LL)) {
        work->x308_ = kStateFight;
        fn_7F13DB28(work);
    }
    if (work->mNoticed & 0x4200000) {
        work->x308_ = kStateFight;
        fn_7F13DC20(work);
        HIDE(work);
    }
    if (work->mAlarm > 0 || (work->mNoticed & 0x6000)) {
        work->x308_ = kStateFight;
        fn_7F13DB28(work);
        HIDE(work);
        return;
    }
    if (work->mNoticed & 0x800) {
        work->x308_ = kStateFight;
        fn_7F13DB28(work);
        HIDE(work);
    }
    if (work->mNoticed & 0x1000) {
        work->x308_ = kStateFight;
        fn_7F13DA00(work);
    }
    if (work->mNoticed & 0x400000) {
        work->x308_ = kStateFight;
        fn_7F13DB28(work);
    }
    if (work->mNoticed & 0x200) {
        work->x308_ = kStateFight;
        fn_7F13DB28(work);
        HIDE(work);
    }
    if (work->x186_ == 3) {
        work->x308_ = kStateFight;
        fn_7F13DB28(work);
    }
}

static void Notice16(WatcherWork* work) {
    if (work->mNoticed & 0x20000) {
        work->x308_ = 15;
        fn_7F1384F4(work);
    }
    if (work->mNoticed & 0x1000) {
        work->x308_ = kStateFight;
        fn_7F13DA00(work);
    }
    if (work->mNoticed & 0x4200000) {
        work->x308_ = kStateFight;
        fn_7F13DC20(work);
        HIDE(work);
    }
    if (work->mAlarm > 0 || (work->mNoticed & 0x6000)) {
        work->x308_ = kStateFight;
        fn_7F13DB28(work);
        HIDE(work);
        return;
    }
    if (work->mNoticed & 0x200) {
        work->x308_ = kStateFight;
        fn_7F13DB28(work);
        HIDE(work);
    }
    if (work->mNoticed & 0x800) {
        work->x308_ = kStateFight;
        fn_7F13DB28(work);
        HIDE(work);
    }
    if (work->mAlarm >= 2) {
        work->x308_ = kStateFight;
        fn_7F13DB28(work);
    }
    if (work->x186_ == 3) {
        work->x308_ = kStateFight;
        fn_7F13DB28(work);
    }
}

static void Notice17(WatcherWork* work) {
    if (work->mNoticed & 0x1000) {
        work->x308_ = kStateFight;
        fn_7F13DA00(work);
    }
    if ((work->mNoticed & 0x40) && IsOut(work->x2d8_)) {
        work->x308_ = kStateFight;
        fn_7F13DB28(work);
        HIDE(work);
    }
    if (work->mNoticed & 0x4200000) {
        work->x308_ = kStateFight;
        fn_7F13DC20(work);
        HIDE(work);
    }
    if (work->mAlarm > 0 || (work->mNoticed & 0x6000)) {
        work->x308_ = kStateFight;
        fn_7F13DB28(work);
        HIDE(work);
        return;
    }
    if (work->mNoticed & 0x800) {
        work->x308_ = kStateFight;
        fn_7F13DB28(work);
        HIDE(work);
    }
    if (work->mNoticed & 0x400000) {
        work->x308_ = kStateFight;
        fn_7F13DB28(work);
        HIDE(work);
    }
    if (work->mNoticed & 0x200) {
        work->x308_ = kStateFight;
        fn_7F13DB28(work);
    }
    if (work->x186_ == 3) {
        work->x308_ = kStateFight;
        fn_7F13DB28(work);
    }
}

static void AfterRoute(WatcherWork* work) {
    NoticeOnRoute(work);
}

/* After a frame of each state: what goes on if it is over, then what he noticed. */
static void AfterRaid(WatcherWork* work) {
    if (gWatcherRaid->x34_ == 10) {
        work->x308_ = kStateSearch;
        STEP(work, kStepLook);
    }
    if (gWatcherRaid->mFlags & 4) {
        BeginEnd(work);
        work->x314_ = 0;
    } else if (gWatcherRaid->mNoticed & 0x10051) {
        work->x308_ = kStateCalled;
        STEP(work, kStepWait);
    } else {
        NoticeInRaid(work);
    }
}

static void AfterSearch(WatcherWork* work) {
    NoticeInSearch(work);
}

static void After11(WatcherWork* work) {
    if (!(work->x254_ & 1)) {
        fn_7F150980(work);
    }
    Notice11(work);
}

static void After14(WatcherWork* work) {
    if (!(work->x254_ & 0x10000)) {
        fn_7F1298AC(work);
        fn_7F150980(work);
    }
    Notice14(work);
}

static void After15(WatcherWork* work) {
    if (!(work->x254_ & 0x10)) {
        if (work->x254_ & 0x10001) {
            work->x324_ &= ~0x80;
        }
        fn_7F150980(work);
    }
    Notice15(work);
}

static void AfterCalled(WatcherWork* work) {
    if (gWatcherRaid->mNoticed == 0) {
        if (gWatcherRaid->x34_ == 10) {
            work->x308_ = kStateSearch;
            STEP(work, kStepLook);
        } else {
            work->x308_ = kStateRaid;
            STEP(work, kStepGo);
        }
    }
    if (!EndsRaid(work)) {
        NoticeWhenCalled(work);
    }
}

static void After16(WatcherWork* work) {
    if (!(work->x254_ & 0x40)) {
        if (work->mRaidStep >= 30000) {
            BeginEnd(work);
        } else {
            BeginAgain(work);
        }
    }
    Notice16(work);
}

static void After17(WatcherWork* work) {
    if (!(work->x254_ & 0x20)) {
        if (work->mRaidStep >= 30000) {
            BeginEnd(work);
        } else {
            BeginAgain(work);
        }
    }
    Notice17(work);
}

static void AfterFight(WatcherWork* work) {
}

void fn_7F150620(WatcherWork* work) {
    work->x334_ = 0;
    work->x320_ |= 0x4000;
    switch (work->x308_) {
    case kStateRoute:
        OnRoute(work);
        AfterRoute(work);
        break;
    case kStateRaid:
        InRaid(work);
        AfterRaid(work);
        break;
    case kStateSearch:
        InSearch(work);
        AfterSearch(work);
        break;
    case kStateCalled:
        WhenCalled(work);
        AfterCalled(work);
        break;
    case 14:
        fn_7F14A928(work);
        After14(work);
        break;
    case 11:
        fn_7F14693C(work);
        After11(work);
        break;
    case 15:
        fn_7F138248(work);
        After15(work);
        break;
    case 16:
        fn_7F13F9A4(work);
        After16(work);
        break;
    case kStateHurt:
        fn_7F13AC14(work);
        After17(work);
        break;
    case kStateWanted:
        ToWanted(work);
        AfterRaid(work);
        break;
    case kStateHold:
        OnHold(work);
        AfterRaid(work);
        break;
    case kStateFight:
        fn_7F13D678(work);
        AfterFight(work);
        break;
    case kStateWay:
        OnWay(work);
        break;
    }
}

static Vec4 sTie = {100.0f, -40.0f, -90.0f, 0.0f};

/* He begins with the raid: on his route, or on the way to where all search. */
void fn_7F150744(WatcherWork* work) {
    Vec4 at;
    s32 map;
    s32 place;

    work->mActs->mObey = fn_7F14CF0C;
    work->mActs->mWantedYaw = -1;
    work->mActs->mOrders = 0;
    work->mActs->xfd8_ = -1;
    work->x25e_ = 0x400;
    work->x254_ = 0;
    work->x324_ |= 0x80;
    work->x304_ = 2;
    if (fn_7F16E47C(work, kGroupState) == 0) {
        work->x308_ = kStateRoute;
        STEP(work, kStepFar);
        work->mWay2->mPatrol = fn_7F16EFEC(work->mNumber);
        work->mWay2->mNow = fn_7F16F004(work->mNumber);
        fn_7F12DBB8(&work->mGoal, fn_7F16EFEC(work->mNumber), fn_7F16E47C(work, kGroupRoutes));
        work->mRaidStep = 0;
        work->mActs->xf4e_ = kGoesCarefully;
        work->x324_ |= 0x400;
        if (work->mActs->xf0e_ & 0xF) {     /* an arm or a leg is hurt */
            work->x308_ = kStateHurt;
            work->x254_ = 0;
            fn_7F13AD7C(work);
            return;
        }
    } else {
        work->x308_ = kStateWanted;
        STEP(work, kStepFar);
        fn_7F170180(&at, &map);
        fn_7F12D9E0(&work->mGoal, &at, map);
        work->mRaidStep = 0;
        work->mActs->xf4e_ = kGoesRunning;
        work->x324_ &= ~0x400;
    }
    if (work->x3a4_ == NULL) {
        work->x3a4_ = NewBodyTie(work->mActs->mBody, 10, work->x1c4_->mActs->mBody, 7, &sTie);
    } else {
        BodyTieSet(work->x3a4_, NULL, -1, &sTie);
    }
    place = work->mControl->mPlace;
    fn_7F129D18(work->mActs->mBody, work->mControl, work->mGoal.mPlace, 8);
    if (place != work->mControl->mPlace) {
        work->x30c_ = kStepStagger;
    } else if (fn_7F1742F8(&work->mControl->mPosition,
                           &fn_7F16F908(work->x130_, work->x132_, work->mNumber)->mControl->mPosition) < 300) {
        work->x30c_ = kStepStagger;
    }
}

/* He takes up what he was about before he noticed something. */
void fn_7F150980(WatcherWork* work) {
    work->mActs->mObey = fn_7F14CF0C;
    work->mActs->mWantedYaw = -1;
    work->mActs->xfd8_ = -1;
    work->mActs->mOrders = 0;
    work->x254_ = 0;
    work->x304_ = 2;
    if (work->mActs->xf0e_ & 0xF) {
        work->x308_ = kStateHurt;
        work->x254_ = 0;
        fn_7F13AD7C(work);
        return;
    }
    if (gWatcherRaid->x34_ == 10 || work->x25e_ == 0) {
        gWatcherRaid->x34_ = 10;
        work->x308_ = kStateSearch;
        work->x30c_ = kStepLook;
    } else if (work->x324_ & 0x80) {
        work->x308_ = kStateRaid;
        work->x30c_ = kStepBackFar;
        fn_7F12D7D4(work->mWay2, &work->mGoal);
        work->mActs->xf4e_ = kGoesAiming;
    } else {
        work->x324_ |= 0x80;
        gWatcherRaid->x34_ = 10;
        work->x308_ = kStateSearch;
        work->x30c_ = kStepSign;
    }
    work->x314_ = 0;
    work->x25e_ = 0x400;
    if (EndsRaid(work)) {
        return;
    }
}

static void BeginAgain(WatcherWork* work) {
    if (!(work->x324_ & 0x400)) {
        fn_7F150744(work);
    } else {
        work->mActs->mObey = fn_7F14CF0C;
        work->mActs->mWantedYaw = -1;
        work->mActs->mOrders = 0;
        work->mActs->xfd8_ = -1;
        work->x25e_ = 0x400;
        work->x254_ = 0;
        work->x324_ |= 0x80;
        work->x304_ = 2;
        work->x308_ = kStateRoute;
        STEP(work, kStepFar);
        work->mActs->xf4e_ = kGoesCarefully;
        if (work->mActs->xf0e_ & 0xF) {
            work->x308_ = kStateHurt;
            work->x254_ = 0;
            fn_7F13AD7C(work);
        }
    }
}

/* He comes to himself (a guess). */
void fn_7F150B80(WatcherWork* work) {
    work->x304_ = 2;
    if (fn_7F12AAE8(work)) {
        work->x308_ = kStateFight;
        fn_7F13DB28(work);
    } else if (work->x258_ == 1 || work->x258_ == 2 || work->x258_ == 8) {
        if (work->mRaidStep >= 30000) {
            fn_7F150980(work);
        } else {
            BeginAgain(work);
        }
    } else if (work->x324_ & 0x20000) {
        work->x308_ = kStateFight;
        fn_7F13DB28(work);
    } else {
        work->x308_ = kStateHurt;
        work->x254_ = 0;
        fn_7F13ACF8(work);
    }
}

/* The raid is over for all. */
static void BeginEnd(WatcherWork* work) {
    work->mActs->mObey = fn_7F14CF0C;
    work->mActs->mWantedYaw = -1;
    work->mActs->xfd8_ = -1;
    work->mActs->mOrders = 0;
    work->x254_ = 0;
    work->x304_ = 2;
    if (!(gWatcherRaid->mFlags & kRaidEnds)) {
        fn_7F14BA2C();
    }
    EndsRaid(work);
}
