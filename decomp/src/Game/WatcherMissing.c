#include "Game/Watcher.h"

#include "Engine/GameState.h"
#include "Engine/Vector.h"
#include "Game/Effects.h"
#include "Game/Status.h"
#include "Game/ZoneDoor.h"

/* What a guard does (WatcherWork.x308_ 10) when another one is reported, one who doesn't answer (a guess): he goes to the place, looks round
 * there and reports by radio, or finds him on the way. WatcherWork.x280_ is the other's name. */

enum {                              /* WatcherActs.mOrders here; what the unnamed ones show is unknown */
    kOrderStand = 1,                /* he waits */
    kOrderSign = 2,
    kOrderGoggles = 3,              /* he puts them down */
    kOrderTurn = 4,
    kOrder5 = 5,                    /* to his own patrol again (a guess) */
    kOrderDoorStand = 6,            /* goes to the place before a door */
    kOrderDoorOpen = 7,
    kOrderRadioTake = 8,
    kOrderRadioAway = 9,
    kOrderRadioBroken = 10,
    kOrderRadioShort = 11,          /* talks without taking it into his hand */
    kOrder12 = 12
};

enum {                              /* WatcherWork.x30c_ here, the step */
    kStepNotice = 0,
    kStepGoggles = 1,               /* puts his goggles down and sets off */
    kStepLook = 2,                  /* he is there: looks round, and reports */
    kStepSetOff = 3,
    kStepDone = 4,
    kStepGiveUp = 6,                /* steps 6 to 8: he is found (a guess) */
    kStepGiveUpReport = 7,
    kStepFound = 8,
    kStepWalk = 9,
    kStepWalkStraight = 10,
    kStepDoor = 11,
    kStepDoorStand = 12,
    kStepDoorOpen = 13,
    kStepRadioTake = 14,
    kStepRadioBroken = 15,
    kStepRadioTalk = 16,
    kStepAlarmGo = 17,
    kStepAlarmGoNear = 18,
    kStepAlarmReport = 19,
    kStepWithoutRadio = 20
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
    case kOrderSign:
        fn_7F1159D8(acts, fn_7F127434, 19, orders);
        break;
    case kOrderGoggles:
        fn_7F1159D8(acts, fn_7F127E14, 21, orders);
        break;
    case kOrderTurn:
        fn_7F1159D8(acts, fn_7F127094, fn_7F126174(acts), orders);
        break;
    case kOrder5:
        fn_7F1159D8(acts, fn_7F128A98, 108, orders);
        break;
    case kOrderDoorOpen:
        fn_7F1159D8(acts, fn_7F128CB4, 109, orders);
        break;
    case kOrderDoorStand:
        fn_7F1159D8(acts, fn_7F126D0C, fn_7F126204(acts), orders);
        break;
    case kOrderRadioTake:
        fn_7F1159D8(acts, fn_7F127518, 95, orders);
        break;
    case kOrderRadioBroken:
        fn_7F1159D8(acts, fn_7F127940, 10, orders);
        break;
    case kOrderRadioAway:
        acts->mMotion = 25;
        acts->xfd8_ = acts->mOrders;
        acts->mTime = 600;
        return 0;
    case kOrderRadioShort:
        fn_7F1159D8(acts, fn_7F127290, 93, orders);
        break;
    case kOrder12:
        fn_7F1159D8(acts, fn_7F128EBC, fn_7F126174(acts), orders);
        break;
    }
    return 1;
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

static void Arrive(WatcherWork* work) {
    STEP(work, kStepLook);
}

/* Each guard waits for another time before he sets off. */
static void Notice(WatcherWork* work) {
    work->mActs->mOrders = kOrderStand;
    if (work->x314_ == 0) {
        fn_7F12A928(work->mActs, 12, 0x8004);
    }
    if (work->x314_ == work->mNumber * 30) {
        if ((work->x32c_ & 0x20) && work->mActs->mFace->mGoggles == 1) {
            work->x30c_ = kStepGoggles;
        } else {
            work->x30c_ = kStepSetOff;
        }
        work->x314_ = 0;
        return;
    }
    work->x314_++;
}

static void SetOff(WatcherWork* work) {
    if (work->x314_ > 60) {
        WalkToZone(work, Arrive, work->mNumber * 1000 + 500, kStepWalkStraight);
        work->x314_ = 0;
        return;
    }
    work->mActs->mOrders = kOrderStand;
    work->x314_++;
}

static void PutGoggles(WatcherWork* work) {
    if (work->x314_ == 0) {
        work->mActs->mOrders = kOrderGoggles;
    }
    if (work->mActs->xf4c_ != 0) {
        WalkToZone(work, Arrive, work->mNumber * 1000 + 500, kStepWalkStraight);
        work->x314_ = 0;
        return;
    }
    work->x314_++;
}

/* Every second he looks into another zone next to his, then he reports. */
static void Look(WatcherWork* work) {
    s32 zone;
    s32 turn;

    if (work->x314_ == 200) {
        fn_7F12A928(work->mActs, 12, 0x8005);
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
        if (fn_7F16E8AC(work->x280_) & 0x48) {
            Report(work, 0xC000012, 0x40000);
        } else {
            Report(work, 0xC000010, 0x40000);
        }
        fn_7F16E678(work->x280_);
        work->x314_ = 0;
        return;
    }
    if (gState->x13e_ == 2) {
        work->mActs->mOrders = kOrderStand;
    }
    work->x314_++;
}

static void GiveUp(WatcherWork* work) {
    if (work->x314_ > 60) {
        work->x254_ &= ~0x40000;
        STEP(work, kStepDone);
        return;
    }
    work->x314_++;
}

/* The other one is well. */
static void Found(WatcherWork* work) {
    if (work->x314_ == 0) {
        fn_7F12A928(work->mActs, 12, 0x8004);
        work->mActs->mWantedYaw = fn_7F17427C(&work->mControl->mPosition, &work->mGoal.mAt);
        fn_7F16D01C(0x14C, work);
    }
    if (work->x314_ > 60) {
        fn_7F16E678(work->x280_);
        if (gState->x13e_ == 0) {
            work->x30c_ = kStepGiveUpReport;
        } else {
            work->x30c_ = kStepGiveUp;
        }
        work->x314_ = 0;
        return;
    }
    work->x314_++;
}

static void GiveUpReport(WatcherWork* work) {
    work->mActs->mOrders = kOrderRadioShort;
    if (work->x314_ == 0) {
        work->x318_ = fn_7F16D914(0xC000012, work);
        if (work->x318_ < 0) {
            work->x318_ = 60;
        }
    }
    if (work->x314_ > work->x318_) {
        work->x254_ &= ~0x40000;
        STEP(work, kStepDone);
        return;
    }
    work->x314_++;
}

/* Does he see the other one on his feet? */
static void LookForHim(WatcherWork* work) {
    if (fn_7F129510(work, work->x280_, -1LL, 0x401CLL)) {
        Control* control = fn_7F16E968(work->x280_)->mControl;

        fn_7F12D9E0(&work->mGoal, &control->mPosition, control->mMap);
        STEP(work, kStepFound);
    }
}

void fn_7F135698(WatcherWork* work) {
    switch (work->x30c_) {
    case kStepNotice:
        Notice(work);
        break;
    case kStepSetOff:
        SetOff(work);
        break;
    case kStepGoggles:
        PutGoggles(work);
        break;
    case kStepWalk:
        Walk(work);
        LookForHim(work);
        break;
    case kStepWalkStraight:
        WalkStraight(work);
        LookForHim(work);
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
    case kStepLook:
        Look(work);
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
    case kStepGiveUp:
        GiveUp(work);
        break;
    case kStepGiveUpReport:
        GiveUpReport(work);
        break;
    case kStepFound:
        Found(work);
        break;
    case kStepDone:
        WatcherStepDone(work);
        break;
    }
}

void fn_7F135790(WatcherWork* work) {
    Vec4* at;

    if (work->mActs->mFlags & 0x100000000000LL) {
        fn_7F129BF4(work);
    }
    work->mActs->mObey = Obey;
    work->mActs->mWantedYaw = -1;
    work->mActs->mOrders = 0;
    work->mActs->xfd8_ = -1;
    work->x254_ |= 0x40000;
    fn_7F1292D0(work);
    work->x280_ = fn_7F16E7C4();
    at = fn_7F16E814(work->x280_);
    fn_7F12D9E0(&work->mGoal, at, fn_7F16E860(work->x280_));
    work->x318_ = 0;
    work->x30c_ = kStepNotice;
    work->x314_ = 0;
    work->mActs->xf4e_ = kGoesCarefully;
    work->mLookColor = 2;
}
