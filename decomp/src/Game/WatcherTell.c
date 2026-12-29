#include "Game/Watcher.h"

#include "Engine/GameState.h"
#include "Game/Effects.h"
#include "Game/Status.h"
#include "Game/WatcherList.h"

/* A guard sees one who lies on the ground (WatcherWork.x278_) or another one to whom something was done (x2d8_), and reports it from where he
 * is (WatcherWork.x254_ 0x2000000). */

enum {                              /* WatcherActs.mOrders here */
    kOrderStand = 1,                /* he waits */
    kOrderTurn = 2,
    kOrderRadioTake = 3,
    kOrderRadioAway = 4,
    kOrderRadioBroken = 5,
    kOrderRadioShort = 6,           /* talks without taking it into his hand */
    kOrder7 = 7
};

enum {                              /* WatcherWork.x30c_ here, the step */
    kStepLiesTurn = 0,              /* turns to one who lies there, */
    kStepLiesReport = 1,            /* and reports him */
    kStepOtherTurn = 2,             /* the same with another guard */
    kStepOtherReport = 3,
    kStepDone = 4,
    kStepRadioTake = 5,
    kStepRadioBroken = 6,
    kStepRadioTalk = 7,
    kStepAlarmGo = 8,
    kStepAlarmGoNear = 9,
    kStepAlarmReport = 10,
    kStepWithoutRadio = 11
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
    case kOrderTurn:
        fn_7F1159D8(acts, fn_7F127094, fn_7F126174(acts), orders);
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
    case kOrder7:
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

static void LiesTurn(WatcherWork* work) {
    if (work->x314_ == 0) {
        fn_7F12A928(work->mActs, 12, 0x8004);
    }
    if (work->mActs->xf4c_ != 0) {
        STEP(work, kStepLiesReport);
        return;
    }
    work->mActs->mWantedYaw = fn_7F17427C(&work->mControl->mPosition, &work->mGoal.mAt);
    work->mActs->mOrders = kOrderTurn;
    work->x314_++;
}

static void LiesReport(WatcherWork* work) {
    if (work->x314_ == 0) {
        work->mActs->mWantedYaw = fn_7F17427C(&work->mControl->mPosition, &work->mGoal.mAt);
    }
    if (work->x314_ > 60) {
        WatcherLies* lies;

        Report(work, 0x1C000032, 0x2000000);
        work->x314_ = 0;
        lies = WatcherLiesFind(work->x278_);
        if (lies != NULL) {
            lies->mFlags |= kLiesIsFound;
        }
        fn_7F16E4C0(work->x278_, &work->mGoal.mAt, work->mGoal.mMap, 600, 4);
        return;
    }
    if (gState->x13e_ == 2) {
        work->mActs->mOrders = kOrderStand;
    }
    work->x314_++;
}

static void OtherTurn(WatcherWork* work) {
    if (work->x314_ == 0) {
        fn_7F12A928(work->mActs, 12, 0x8004);
    }
    if (work->mActs->xf4c_ != 0) {
        STEP(work, kStepOtherReport);
        return;
    }
    work->mActs->mWantedYaw = fn_7F17427C(&work->mControl->mPosition, &work->mGoal.mAt);
    work->mActs->mOrders = kOrderTurn;
    work->x314_++;
}

static void OtherReport(WatcherWork* work) {
    if (work->x314_ == 0) {
        work->mActs->mWantedYaw = fn_7F17427C(&work->mControl->mPosition, &work->mGoal.mAt);
    }
    if (work->x314_ > 60) {
        Report(work, 0x1C000032, 0x2000000);
        work->x314_ = 0;
        fn_7F16E4C0(work->x2d8_->x138_, &work->mGoal.mAt, work->mGoal.mMap, 600, 4);
        return;
    }
    if (gState->x13e_ == 2) {
        work->mActs->mOrders = kOrderStand;
    }
    work->x314_++;
}

/* A frame of it. */
void fn_7F1363D8(WatcherWork* work) {
    switch (work->x30c_) {
    case kStepLiesTurn:
        LiesTurn(work);
        break;
    case kStepLiesReport:
        LiesReport(work);
        break;
    case kStepOtherTurn:
        OtherTurn(work);
        break;
    case kStepOtherReport:
        OtherReport(work);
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
    case kStepDone:
        WatcherStepDone(work);
        break;
    }
}

static void LiesBegin(WatcherWork* work) {
    WatcherLies* lies;

    work->x30c_ = kStepLiesTurn;
    work->mActs->mObey = Obey;
    work->mActs->mWantedYaw = -1;
    work->mActs->mOrders = 0;
    work->mActs->xfd8_ = -1;
    work->x254_ |= 0x2000000;
    lies = WatcherLiesFind(work->x278_);
    work->x2dc_ = lies->mControl->mPosition;
    lies->mFlags |= 4;
    fn_7F12D9E0(&work->mGoal, &work->x2dc_, lies->mControl->mMap);
    work->x318_ = 0;
    work->x314_ = 0;
    work->mActs->mAimAt = work->mGoal.mAt;
    work->mActs->xf4e_ = gState->x13e_ == 2 ? kGoesAiming : kGoesWalking;
    work->mLookColor = 2;
}

static void OtherBegin(WatcherWork* work) {
    work->x30c_ = kStepOtherTurn;
    work->mActs->mObey = Obey;
    work->mActs->mWantedYaw = -1;
    work->mActs->mOrders = 0;
    work->mActs->xfd8_ = -1;
    work->x254_ |= 0x2000000;
    fn_7F12D9E0(&work->mGoal, &work->x2d8_->mControl->mPosition, work->x2d8_->mControl->mMap);
    work->x2d8_->x324_ |= 0x4000;
    work->x318_ = 0;
    work->x314_ = 0;
    work->mActs->mAimAt = work->mGoal.mAt;
    work->mActs->xf4e_ = gState->x13e_ == 2 ? kGoesAiming : kGoesWalking;
    work->mLookColor = 2;
}

void fn_7F136674(WatcherWork* work) {
    if (work->mNoticed & 0x80) {
        work->mNoticed &= ~0x80;
        LiesBegin(work);
    } else {
        OtherBegin(work);
    }
}
