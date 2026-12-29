#include "Game/Watcher.h"

#include "Game/Effects.h"

/* A guard who felt or saw something odd near him (WatcherWork.x308_ is 9): he turns to where Snake is, looks to both sides, and goes on.
 * What the steps show is partly a guess. */

enum {                              /* WatcherActs.mOrders here */
    kOrderStand = 1,
    kOrderLook = 2,
    kOrderTurn = 3,
    kOrderStare = 4
};

enum {                              /* WatcherWork.x30c_ */
    kStepFace = 0,
    kStepTurn = 1,
    kStepLook = 2,
    kStepLookLong = 3,
    kStepStare = 4,
    kStepDone = 5
};

enum { kPuzzled = 0x200000 };       /* WatcherWork.x254_ */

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
    case kOrderLook:
        fn_7F1159D8(acts, fn_7F127434, 0xF, orders);
        break;
    case kOrderTurn:
        acts->xfd8_ = orders;
        fn_7F11599C(acts, fn_7F127094);
        return 1;
    case kOrderStare:
        fn_7F1159D8(acts, fn_7F127434, 0x93, orders);
        break;
    }
    return 1;
}

static void StepFace(WatcherWork* work) {
    if (work->x314_ == 0) {
        work->mActs->mWantedYaw = fn_7F17427C(&work->mControl->mPosition, &work->mGoal.mAt);
    }
    if (work->x314_ == 30) {
        STEP(work, kStepLook);
    } else {
        work->x314_++;
    }
}

static void StepTurn(WatcherWork* work) {
    if (work->x314_ == 6) {
        fn_7F12A928(work->mActs, 12, 0x8004);
        fn_7F16DD8C(work);
    }
    if (work->x314_ > 60) {
        work->mActs->mWantedYaw = fn_7F17427C(&work->mControl->mPosition, &work->mGoal.mAt);
        if (work->mActs->xf4c_ != 0) {
            STEP(work, kStepLook);
            return;
        }
        work->mActs->mOrders = kOrderTurn;
    }
    work->x314_++;
}

/* For a second to one side, then to the other. */
static void StepLook(WatcherWork* work) {
    if (work->x314_ == 160) {
        fn_7F12A928(work->mActs, 12, 0x8005);
    }
    if (work->x314_ > 60 && work->x314_ < 120) {
        work->x334_ |= 0x800;
        work->mActs->mAimYaw = work->mControl->mTurn.y + 0x200;
    } else if (work->x314_ > 120 && work->x314_ < 180) {
        work->x334_ |= 0x800;
        work->mActs->mAimYaw = work->mControl->mTurn.y - 0x200;
    }
    if (work->x314_ == 240) {
        work->x254_ &= ~kPuzzled;
        STEP(work, kStepDone);
    } else {
        work->x314_++;
    }
}

static void StepLookLong(WatcherWork* work) {
    if (work->x314_ == 0) {
        work->mActs->mOrders = kOrderLook;
    }
    if (work->x314_ == 120) {
        fn_7F12A928(work->mActs, 12, 0x8005);
    }
    if (work->x314_ > 60 && work->x314_ < 120) {
        work->x334_ |= 0x800;
        work->mActs->mAimYaw = work->mControl->mTurn.y + 0x200;
    } else if (work->x314_ > 120 && work->x314_ < 180) {
        work->x334_ |= 0x800;
        work->mActs->mAimYaw = work->mControl->mTurn.y - 0x200;
    }
    if (work->mActs->xf4c_ != 0) {
        work->x254_ &= ~kPuzzled;
        STEP(work, kStepDone);
    } else {
        work->x314_++;
    }
}

static void StepStare(WatcherWork* work) {
    if (work->x314_ == 0) {
        work->mActs->mOrders = kOrderStare;
    }
    if (work->x314_ == 120) {
        fn_7F12A928(work->mActs, 12, 0x8005);
    }
    if (work->mActs->xf4c_ != 0) {
        work->x254_ &= ~kPuzzled;
        STEP(work, kStepDone);
    } else {
        work->x314_++;
    }
}

/* The same happens again. */
static void NoticeAgain(WatcherWork* work) {
    if (work->mNoticed & kPuzzled) {
        fn_7F12D9E0(&work->mGoal, &gSnakePosition, gSnakeControl->mMap);
        work->x30c_ = kStepTurn;
        work->x318_ = 0;
        work->x314_ = 0;
    }
}

void fn_7F1485EC(WatcherWork* work) {
    switch (work->x30c_) {
    case kStepFace:
        StepFace(work);
        break;
    case kStepTurn:
        StepTurn(work);
        break;
    case kStepLook:
        StepLook(work);
        NoticeAgain(work);
        break;
    case kStepLookLong:
        StepLookLong(work);
        NoticeAgain(work);
        break;
    case kStepStare:
        StepStare(work);
        NoticeAgain(work);
        break;
    case kStepDone:
        WatcherStepDone(work);
        break;
    }
}

void fn_7F148690(WatcherWork* work) {
    work->mActs->mObey = Obey;
    work->mActs->mWantedYaw = -1;
    work->mActs->mOrders = 0;
    work->mActs->xfd8_ = -1;
    fn_7F1292D0(work);
    work->x254_ |= kPuzzled;
    if (work->x258_ == 1) {
        work->x258_ = 0;
        work->x30c_ = kStepLookLong;
    } else if (work->x258_ == 2) {
        work->x258_ = 0;
        work->x30c_ = kStepStare;
    } else {
        fn_7F12D9E0(&work->mGoal, &gSnakePosition, gSnakeControl->mMap);
        work->x30c_ = kStepTurn;
    }
    work->x318_ = 0;
    work->x314_ = 0;
    work->mActs->xf4e_ = kGoesWalking;
    work->mLookColor = 3;
}
