#include "Game/Watcher.h"

#include "Game/Status.h"

/* A guard who reports by radio what he found (WatcherWork.x254_ has 0x8000000) or runs to his goal when the radio doesn't work, and is
 * well again after that. What starts it: fn_7F1689B4 and fn_7F168AFC. What the steps show is partly a guess. */

enum {                              /* WatcherActs.mOrders here */
    kOrderStand = 1,
    kOrderRadioOut = 2,
    kOrderRadioAway = 3,
    kOrderAlarm = 4,
    kOrderCall = 5,
    kOrderNod = 6
};

enum {                              /* WatcherWork.x30c_ */
    kStepCall = 0,
    kStepRadioOut = 1,
    kStepAlarm = 2,                 /* he can't reach anybody */
    kStepRun = 3,
    kStepNear = 4,
    kStepRest = 5,
    kStepDone = 7
};

enum { kReports = 0x8000000 };      /* WatcherWork.x254_ */

#define STEP(work, step) ((work)->x30c_ = (step), (work)->x314_ = 0)

static s32 Obey(WatcherActs* acts) {
    s32 orders = acts->mOrders;

    if (orders == 0) {
        return 0;
    }
    switch (orders) {
    case kOrderStand:
        fn_7F1159D8(acts, fn_7F127290, fn_7F1261DC(acts), orders);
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
    }
    return 1;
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
        work->x318_ = fn_7F16D914(0xC000012, work);
        if (work->x318_ < 0) {
            work->x318_ = 240;
        }
        fn_7F129438(work, &work->mControl->mPosition, work->mControl->mMap);
    }
    if (fn_7F129460(work->mActs)) {
        work->mActs->mOrders = kOrderCall;
        if (work->x314_ > work->x318_) {
            work->mActs->mOrders = kOrderRadioAway;
            work->x254_ &= ~kReports;
            STEP(work, kStepDone);
            return;
        }
    } else {
        if (work->x314_ == work->x318_) {
            work->mActs->mOrders = kOrderRadioAway;
        }
        if (work->x314_ < work->x318_ && ((work->mFace.xac_ & 0x10000) || (gGameStatus & 0x10))) {
            fn_7F16DC0C(work);
            STEP(work, kStepAlarm);
            return;
        }
        if (work->mActs->xf4c_ == 1) {
            work->x254_ &= ~kReports;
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
        STEP(work, kStepRest);
    } else {
        work->mActs->mWantedYaw = work->mGoal.x10_;
        work->x314_++;
    }
}

static void StepNear(WatcherWork* work) {
    if (fn_7F12D2EC(&work->mGoal, &work->mControl->mPosition, 250) < 0) {
        STEP(work, kStepRest);
    } else {
        work->mActs->mWantedYaw = work->mGoal.x10_;
        work->x314_++;
    }
}

static void StepRest(WatcherWork* work) {
    if (work->x314_ == 0) {
        work->mFace.xac_ &= ~0x10000;
        fn_7F12C0EC(work->mActs);
    }
    if (work->x314_ > 120) {
        work->x254_ &= ~kReports;
        work->x324_ = 0;
        STEP(work, kStepDone);
    } else {
        work->x314_++;
    }
}

void fn_7F148018(WatcherWork* work) {
    switch (work->x30c_) {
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
    case kStepNear:
        StepNear(work);
        break;
    case kStepRest:
        StepRest(work);
        break;
    case kStepDone:
        WatcherStepDone(work);
        break;
    }
}

void fn_7F14808C(WatcherWork* work) {
    work->mActs->mObey = Obey;
    work->mActs->mWantedYaw = -1;
    work->mActs->mOrders = 0;
    work->mActs->xfd8_ = -1;
    fn_7F1292D0(work);
    work->x254_ = kReports;
    work->x30c_ = kStepRadioOut;
    work->x318_ = 0;
    work->x314_ = 0;
    work->mActs->xf4e_ = kGoesWalking;
}
