#include "Game/Watcher.h"

#include "Engine/GameState.h"
#include "Engine/Vector.h"
#include "Game/Effects.h"
#include "Game/Status.h"
#include "Game/WatcherList.h"
#include "Game/ZoneDoor.h"
#include "Runtime/String.h"

/* What a guard does (WatcherWork.x308_ 12) when he sees another one lying on the ground (Game/WatcherList.h): he goes there, wakes him and
 * reports it. WatcherWork.x278_ is the other's name. */

enum {                              /* WatcherActs.mOrders here */
    kOrderStand = 1,                /* he waits */
    kOrderRadioTake = 2,
    kOrderRadioAway = 3,
    kOrderRadioBroken = 4,
    kOrderRadioShort = 5,           /* talks without taking it into his hand */
    kOrder6 = 6,
    kOrderGoggles = 7,              /* he puts them down */
    kOrderWake = 8,                 /* he bends down to him (a guess) */
    kOrderDoorStand = 9,            /* goes to the place before a door */
    kOrderDoorOpen = 10
};

enum {                              /* WatcherWork.x30c_ here, the step */
    kStepGoggles = 0,               /* puts his goggles down and sets off */
    kStepNotice = 1,
    kStepWake = 2,
    kStepRadioTalk = 3,
    kStepRadioTake = 4,
    kStepRadioBroken = 5,
    kStepLook = 6,                  /* another guard is near: he looks round first */
    kStepAlarmGo = 7,
    kStepAlarmGoNear = 8,
    kStepAlarmReport = 9,
    kStepWithoutRadio = 10,
    kStepWalk = 11,
    kStepWalkStraight = 12,
    kStepDoor = 13,
    kStepDoorStand = 14,
    kStepDoorOpen = 15,
    kStepDone = 16
};

#define STEP(work, step) ((work)->x30c_ = (step), (work)->x314_ = 0)

/* The bits that he reported go. */
#define FORGET(work)                                                                                                          \
    (work)->x254_ &= ~(work)->x2f0_;                                                                                          \
    if ((work)->x2f0_ & 0x220) {                                                                                              \
        (work)->x324_ &= ~0x800;                                                                                              \
    }

/* WatcherActs.mObey for all this. */
static s32 Obey(WatcherActs* acts) {
    s32 orders = acts->mOrders;

    if (orders == 0) {
        return 0;
    }
    switch (orders) {
    case kOrderStand:
        fn_7F1159D8(acts, fn_7F127290, fn_7F1261DC(acts), orders);
        break;
    case kOrderRadioTake:
        fn_7F1159D8(acts, fn_7F127518, 95, orders);
        break;
    case kOrderRadioAway:
        acts->mMotion = 25;
        acts->xfd8_ = acts->mOrders;
        acts->mTime = 600;
        return 0;
    case kOrderRadioBroken:
        fn_7F1159D8(acts, fn_7F127940, 10, orders);
        break;
    case kOrderRadioShort:
        fn_7F1159D8(acts, fn_7F127290, 93, orders);
        break;
    case kOrder6:
        fn_7F1159D8(acts, fn_7F128EBC, fn_7F126174(acts), orders);
        break;
    case kOrderGoggles:
        fn_7F1159D8(acts, fn_7F127E14, 21, orders);
        break;
    case kOrderWake:
        fn_7F1159D8(acts, fn_7F127434, 47, orders);
        break;
    case kOrderDoorOpen:
        fn_7F1159D8(acts, fn_7F128CB4, 109, orders);
        break;
    case kOrderDoorStand:
        fn_7F1159D8(acts, fn_7F126D0C, fn_7F126204(acts), orders);
        break;
    }
    return 1;
}

/* He goes to mGoal, that near (below 0: 35 cm), then "there" is called. */
static void WalkTo(WatcherWork* work, void (*there)(WatcherWork* work), s32 range) {
    work->x30c_ = kStepWalk;
    work->x2fc_ = there;
    if (range < 0) {
        range = 350;
    }
    work->x2ec_ = range;
    work->x2f0_ = -1;
}

/* The same; step: the next one in the goal's zone. */
static void WalkToZone(WatcherWork* work, void (*there)(WatcherWork* work), s32 range, s32 step) {
    WalkTo(work, there, range);
    work->x2f0_ = step;
}

static void Walk(WatcherWork* work) {
    s32 yaw;
    s32 way;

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
        ZoneDoor* door = ZoneDoorBetween(work->mState->mPlace, work->mState->x14_);

        if (door != NULL) {
            s32 flags = door->mFlags;

            if ((flags & 0x41) == 0x41 && !(flags & 0x88)) {
                fn_7F12981C(door, 0, &work->mActs->mGoTo, &yaw);
                work->mActs->mAimYaw = yaw;
                STEP(work, kStepDoor);
            } else {
                work->x2fc_(work);
                work->x314_ = 0;
            }
            return;
        }
    }
    work->mActs->mWantedYaw = work->mGoal.x10_;
    work->x314_++;
}

/* Straight to it, within its zone. */
static void WalkStraight(WatcherWork* work) {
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

/* To the place before a door, */
static void DoorGo(WatcherWork* work) {
    if (fn_7F12D3A0(&work->mControl->mPosition, &work->mActs->mGoTo, 350)) {
        STEP(work, kStepDoorStand);
        return;
    }
    work->mActs->mWantedYaw = fn_7F17427C(&work->mControl->mPosition, &work->mActs->mGoTo);
    work->x314_++;
}

/* he turns to it */
static void DoorStand(WatcherWork* work) {
    work->mActs->mOrders = kOrderDoorStand;
    if (work->mActs->xf4c_ != 0 || work->x314_ > 300) {
        STEP(work, kStepDoorOpen);
        return;
    }
    work->mActs->mWantedYaw = work->mActs->mAimYaw;
    work->x314_++;
}

/* and opens it. */
static void DoorOpen(WatcherWork* work) {
    if (work->x314_ == 0) {
        ZoneDoor* door = ZoneDoorBetween(work->mState->mPlace, work->mState->x14_);

        if (door != NULL) {
            ZoneDoorAsk(door, 100, 5, 0);
        }
        work->mActs->mOrders = kOrderDoorOpen;
    }
    if (work->mActs->xf4c_ != 0) {
        work->x2fc_(work);
        work->x314_ = 0;
        return;
    }
    work->x314_++;
}

/* He reports by radio: says that line, then those bits of x254_ go. Without a radio he goes where the alarm is given. */
static void Report(WatcherWork* work, s32 line, s32 bits) {
    work->x2ec_ = line;
    work->x2f0_ = bits;
    if (work->x330_ & 0x400) {
        STEP(work, kStepWithoutRadio);
        return;
    }
    if ((work->mActs->xf0e_ & 3) == 3 || (work->x324_ & 4)) {
        fn_7F12DA40(work, &work->mGoal);
        work->x324_ |= 0x100;
        work->x30c_ = kStepAlarmGo;
        work->mActs->xf4e_ = kGoesRunning;
        work->x314_ = 0;
        return;
    }
    if (fn_7F129390()) {
        STEP(work, kStepWithoutRadio);
        return;
    }
    if (work->mActs->mTraits & 0x200000) {
        STEP(work, kStepWithoutRadio);
        return;
    }
    if (fn_7F129460(work->mActs)) {
        STEP(work, kStepRadioTalk);
        return;
    }
    work->x320_ |= 8;
    work->x30c_ = kStepRadioTake;
}

static void RadioTake(WatcherWork* work) {
    work->x320_ |= 8;
    if (work->x314_ == 0) {
        work->mActs->mOrders = kOrderRadioTake;
    }
    if (work->mActs->xf4c_ == 3) {
        if ((work->mFace.xac_ & 0x10000) || (gGameStatus & 0x10)) {
            work->x30c_ = kStepRadioBroken;
        } else {
            work->x30c_ = kStepRadioTalk;
        }
        work->x314_ = 0;
    } else {
        work->x314_++;
    }
}

static void RadioTalk(WatcherWork* work) {
    work->x320_ |= 8;
    if (work->x314_ == 0) {
        work->x318_ = fn_7F16D914(work->x2ec_, work);
        if (work->x318_ < 0) {
            work->x318_ = 240;
        }
        fn_7F129438(work, &work->mControl->mPosition, work->mControl->mMap);
    }
    if (fn_7F129460(work->mActs)) {
        work->mActs->mOrders = kOrderRadioShort;
        if (work->x314_ > work->x318_) {
            work->mActs->mOrders = kOrderRadioAway;
            if (WatcherRaisesAlarm(work->x2f0_)) {
                fn_7F16F938(lbl_80571120);
            }
            FORGET(work);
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
            STEP(work, kStepRadioBroken);
            return;
        }
        if (work->mActs->xf4c_ == 1) {
            if (WatcherRaisesAlarm(work->x2f0_)) {
                fn_7F16F938(lbl_80571120);
            }
            FORGET(work);
            STEP(work, kStepDone);
            return;
        }
    }
    work->x314_++;
}

/* The radio doesn't work: he sees that, and goes himself. */
static void RadioBroken(WatcherWork* work) {
    if (work->x314_ == 0) {
        work->mActs->mOrders = kOrderRadioBroken;
    }
    if (work->x314_ == 115) {
        work->x324_ |= 4;
    }
    if (work->mActs->xf4c_ == 1) {
        fn_7F12DA40(work, &work->mGoal);
        work->x30c_ = kStepAlarmGo;
        work->mActs->xf4e_ = kGoesRunning;
        work->x314_ = 0;
        work->x314_ = 0;
        return;
    }
    work->x314_++;
}

/* To the place where the alarm is given: from zone to zone, */
static void AlarmGo(WatcherWork* work) {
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
            STEP(work, kStepAlarmReport);
        }
        return;
    }
    work->mActs->mWantedYaw = work->mGoal.x10_;
    work->x314_++;
}

/* straight, */
static void AlarmGoNear(WatcherWork* work) {
    if (fn_7F12D2EC(&work->mGoal, &work->mControl->mPosition, 250) < 0) {
        if (work->x2ec_ == 0) {
            work->x254_ &= ~work->x2f0_;
            work->x324_ = 0;
            if (work->x2f0_ & 0x220) {
                work->x324_ &= ~0x800;
            }
            STEP(work, kStepDone);
        } else {
            STEP(work, kStepAlarmReport);
        }
        return;
    }
    work->mActs->mWantedYaw = work->mGoal.x10_;
    work->x314_++;
}

/* and there he says it; he is well again and has a radio that works. */
static void AlarmReport(WatcherWork* work) {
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
        work->x30c_ = kStepDone;
        work->x314_ = 0;
        return;
    }
    work->x314_++;
}

/* He only shows it. */
static void WithoutRadio(WatcherWork* work) {
    if (work->x314_ == 0) {
        fn_7F12A928(work->mActs, 12, 0x8001);
    }
    if (work->x314_ > 120) {
        FORGET(work);
        STEP(work, kStepDone);
        return;
    }
    work->x314_++;
}

/* 1: another guard who is about the same one is near. */
static s32 OtherIsThere(WatcherWork* work) {
    s32 distance;
    WatcherWork* other = fn_7F16F65C(work, 0x80, &distance);

    if (other == NULL) {
        return 0;
    }
    if (work->x278_ != other->x278_) {
        return 0;
    }
    return distance <= 2000;
}

static void Arrive(WatcherWork* work) {
    if (OtherIsThere(work)) {
        if (fn_7F1294B0(work)) {
            work->x30c_ = kStepLook;
        } else if (fn_7F129460(work->mActs)) {
            Report(work, 0x1C00000A, 0x80);
        } else {
            Report(work, 0x1C000009, 0x80);
        }
    } else {
        work->x30c_ = kStepWake;
    }
    work->x314_ = 0;
}

static void Notice(WatcherWork* work) {
    if (work->x314_ == 0) {
        work->mActs->mWantedYaw = fn_7F17427C(&work->mControl->mPosition, &work->mGoal.mAt);
    }
    if (work->x314_ == 6) {
        fn_7F12A928(work->mActs, 12, 0x8000);
        if (work->x330_ & 0x400) {
            fn_7F16D090((rand() & 1) + 0x74F, work);
        } else {
            fn_7F16D01C(0x14C, work);
        }
    }
    if (work->x314_ == 120) {
        if ((work->x32c_ & 0x20) && work->mActs->mFace->mGoggles == 1) {
            work->x30c_ = kStepGoggles;
        } else {
            WalkToZone(work, Arrive, -1, kStepWalkStraight);
        }
        work->x314_ = 0;
        return;
    }
    work->x314_++;
}

static void PutGoggles(WatcherWork* work) {
    if (work->x314_ == 0) {
        work->mActs->mOrders = kOrderGoggles;
    }
    if (work->mActs->xf4c_ != 0) {
        WalkToZone(work, Arrive, -1, kStepWalkStraight);
        work->x314_ = 0;
        return;
    }
    work->x314_++;
}

static void Wake(WatcherWork* work) {
    work->x320_ |= 0x80;
    if (work->x314_ == 0) {
        WatcherLies* lies = WatcherLiesFind(work->x278_);

        if (lies != NULL) {
            lies->mTime = 0;
        }
        work->mActs->mOrders = kOrderWake;
    }
    if (work->mActs->xf4c_ != 0) {
        if (gState->x13e_ == 2) {
            work->x254_ &= ~0x80;
            work->x30c_ = kStepDone;
        } else if (fn_7F1294B0(work)) {
            work->x30c_ = kStepLook;
        } else if (fn_7F129460(work->mActs)) {
            Report(work, 0x1C00000A, 0x80);
        } else {
            Report(work, 0x1C000009, 0x80);
        }
        work->x314_ = 0;
        return;
    }
    work->x314_++;
}

/* Four seconds, every one into another zone next to his. */
static void Look(WatcherWork* work) {
    s32 zone;

    work->x320_ |= 2;
    if (work->x314_ == 0) {
        work->mActs->mAimYaw = work->mControl->mRotation.y;
    } else if (work->x314_ % 60 == 0) {
        zone = fn_7F12A774(work->mControl->mPlace & 0xFF, work->x314_ / 60 - 1, work->mControl->mMap);
        if (zone != 0xFF) {
            work->mActs->mAimYaw = fn_7F12A818(&work->mControl->mPosition, zone, work->mControl->mMap);
        }
    }
    if (work->x314_ >= 240) {
        if (fn_7F129390()) {
            work->x254_ &= ~0x80;
            work->x30c_ = kStepDone;
        } else if (fn_7F1294B0(work)) {
            work->x30c_ = kStepLook;
        } else if (fn_7F129460(work->mActs)) {
            Report(work, 0x1C00000A, 0x80);
        } else {
            Report(work, 0x1C000009, 0x80);
        }
        work->x314_ = 0;
        return;
    }
    if (AngleBetween(work->mControl->mRotation.y, work->mActs->mAimYaw) > 0x400) {
        work->mActs->mWantedYaw = work->mActs->mAimYaw;
    }
    work->x334_ |= 0x800;
    work->x314_++;
}

static void FollowHim(WatcherWork* work) {
    WatcherLies* lies = WatcherLiesFind(work->x278_);

    if (lies != NULL) {
        fn_7F12D9E0(&work->mGoal, &lies->mControl->mPosition, lies->mControl->mMap);
    }
}

/* Another one was faster. */
static void LookForOther(WatcherWork* work) {
    if (OtherIsThere(work)) {
        if (fn_7F1294B0(work)) {
            work->x30c_ = kStepLook;
        } else if (fn_7F129460(work->mActs)) {
            Report(work, 0x1C00000A, 0x80);
        } else {
            Report(work, 0x1C000009, 0x80);
        }
        work->x314_ = 0;
    }
}

void fn_7F139838(WatcherWork* work) {
    switch (work->x30c_) {
    case kStepNotice:
        Notice(work);
        break;
    case kStepGoggles:
        PutGoggles(work);
        break;
    case kStepWake:
        Wake(work);
        break;
    case kStepWalk:
        FollowHim(work);
        Walk(work);
        LookForOther(work);
        break;
    case kStepWalkStraight:
        FollowHim(work);
        WalkStraight(work);
        break;
    case kStepDoor:
        DoorGo(work);
        break;
    case kStepDoorStand:
        DoorStand(work);
        break;
    case kStepDoorOpen:
        DoorOpen(work);
        break;
    case kStepRadioTake:
        RadioTake(work);
        break;
    case kStepRadioTalk:
        RadioTalk(work);
        break;
    case kStepRadioBroken:
        RadioBroken(work);
        break;
    case kStepLook:
        Look(work);
        break;
    case kStepAlarmGo:
        AlarmGo(work);
        break;
    case kStepAlarmGoNear:
        AlarmGoNear(work);
        break;
    case kStepAlarmReport:
        AlarmReport(work);
        break;
    case kStepWithoutRadio:
        WithoutRadio(work);
        break;
    case kStepDone:
        WatcherStepDone(work);
        break;
    }
    if (work->mActs->mOrders == kOrderRadioAway) {
        WatcherWork* other = fn_7F16EA18(work->x27c_);

        if (other != NULL) {
            other->x328_ |= 1;
        }
    }
}

void fn_7F13994C(WatcherWork* work) {
    WatcherLies* lies;

    work->mActs->mObey = Obey;
    work->mActs->mWantedYaw = -1;
    work->mActs->mOrders = 0;
    work->mActs->xfd8_ = -1;
    fn_7F1292D0(work);
    work->x254_ = 0x80;
    lies = WatcherLiesFind(work->x278_);
    work->x2dc_ = lies->mControl->mPosition;
    work->x27c_ = lies->mWork->x168_;
    lies->mFlags |= 4;
    fn_7F12D9E0(&work->mGoal, &work->x2dc_, lies->mControl->mMap);
    work->x30c_ = kStepNotice;
    work->x318_ = 0;
    work->x314_ = 0;
    work->mActs->xf4e_ = kGoesWalking;
    work->mLookColor = 2;
    fn_7F16DD8C(work);
}
