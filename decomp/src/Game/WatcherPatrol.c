#include "Game/Watcher.h"

#include "Engine/GameState.h"
#include "Game/Ground.h"
#include "Game/SoundPlace.h"

/* A guard who goes along his patrol, or with Snake's trail when he is to follow him (guesses). What makes him leave that
 * (WatcherWork.mNoticed) begins one of the states of other files, and when that is over he comes back. Near to Game/WatcherPartner.c, with
 * other numbers for the same states. */

enum {                              /* WatcherActs.mOrders here: what he shows while he stands (guesses) */
    kOrderStand = 1,
    kOrderWait = 2
};

enum {                              /* WatcherWork.x308_, what he is about; 4 to 15: something he noticed */
    kStateWay = 0,                  /* goes along his way */
    kStateDone = 1,                 /* he fights or raises the alarm (a guess) */
    kStateFollow = 2,               /* goes after Snake, */
    kStateNear = 3                  /* but not too near */
};

enum {                              /* WatcherWork.x30c_, the step of it */
    kStepCome = 0,                  /* to the first point */
    kStepGo = 1,                    /* to the next one */
    kStepStay = 2,                  /* at that point */
    kStepFollow = 3,
    kStepFollowClose = 4,
    kStepLetGo = 5,                 /* lets him get away a little */
    kStepWait = 6
};

/* How near the guards come, each with his number, to Snake. */
#define NEAR(work) (9000 - (work)->mNumber * 700)

#define STEP(work, step) ((work)->x30c_ = (step), (work)->x314_ = 0)

/* What comes before everything else. */
static void NoticeAlarm(WatcherWork* work) {
    if (work->mNoticed & 0x1800) {
        work->x308_ = kStateDone;
        fn_7F13DA00(work);
        if ((work->mNoticed & 0x800) && fn_7F1293F0()) {
            work->x324_ |= 0x40;
        }
    }
    if (work->mAlarm >= 2) {
        work->x308_ = kStateDone;
        fn_7F13DB28(work);
    } else if (work->mSnake.mSeen == 3) {
        work->x308_ = kStateDone;
        fn_7F13DB28(work);
    }
}

/* What he does about what he noticed: the first ones that hold are overruled by later ones. This one is for the time before he does
 * anything about something else; those after it are for each of the other states and leave out what is less than that. */
static void Notice(WatcherWork* work) {
    if ((work->mNoticed & 0x40000) && work->x304_ != 2) {
        work->x308_ = 4;
        fn_7F135790(work);
    }
    if (work->mNoticed & 0x4200000) {
        work->x308_ = 7;
        fn_7F148690(work);
    }
    if (work->mNoticed & 0x1) {
        work->x308_ = 8;
        fn_7F146A0C(work);
    }
    if (work->mNoticed & 0x8000) {
        if (work->x304_ == 2) {
            fn_7F141994(work);
        } else {
            work->x308_ = 9;
            fn_7F141894(work);
        }
    }
    if (work->mNoticed & 0x10000) {
        work->x308_ = 10;
        fn_7F14AA44(work);
    }
    if (work->mAlarm > 0 || (work->mNoticed & 0x6000)) {
        work->x308_ = 11;
        fn_7F147958(work);
    }
    if (work->mNoticed & 0x400000) {
        work->x308_ = 15;
        fn_7F16A398(work);
    }
    if (work->mNoticed & 0x80) {
        work->x308_ = 5;
        fn_7F13994C(work);
    }
    if (work->mNoticed & 0x40) {
        work->x308_ = 6;
        fn_7F13FB78(work);
    }
    if ((work->mNoticed & 0x10) && fn_7F16E38C(&gSnakePosition)) {
        work->x308_ = 12;
        fn_7F1383C8(work);
    }
    if (work->mNoticed & 0x20000) {
        work->x308_ = 12;
        fn_7F1384F4(work);
    }
    if (work->mNoticed & 0x200) {
        if (gState->x13e_ == 2) {
            SoundPlayAt(0x50, &work->mActs->mControl->mPosition, 1);
            work->x308_ = kStateDone;
            fn_7F13DB28(work);
            if (fn_7F1293F0()) {
                work->x324_ |= 0x40;
            }
        } else {
            work->x308_ = 14;
            fn_7F144464(work);
        }
    }
    NoticeAlarm(work);
}

static void Notice4(WatcherWork* work) {
    if (work->mNoticed & 0x400000) {
        work->x308_ = 15;
        fn_7F16A398(work);
    }
    if (work->mNoticed & 0x80) {
        if (work->x278_ == work->x280_) {
            fn_7F16E6E4(work->x280_);
        }
        work->x308_ = 5;
        fn_7F13994C(work);
    }
    if (work->mNoticed & 0x40) {
        if (work->x2d8_->x138_ == work->x280_) {
            fn_7F16E6E4(work->x280_);
        }
        work->x308_ = 6;
        fn_7F13FB78(work);
    }
    if (work->mNoticed & 0x20000) {
        work->x308_ = 12;
        fn_7F1384F4(work);
    }
    if (work->mNoticed & 0x200) {
        if (gState->x13e_ == 2) {
            SoundPlayAt(0x50, &work->mActs->mControl->mPosition, 1);
            work->x308_ = kStateDone;
            fn_7F13DB28(work);
            if (fn_7F1293F0()) {
                work->x324_ |= 0x40;
            }
        } else {
            work->x308_ = 14;
            fn_7F144464(work);
        }
    }
    NoticeAlarm(work);
}

static void Notice7(WatcherWork* work) {
    if (work->mNoticed & 0x1) {
        work->x308_ = 8;
        fn_7F146A0C(work);
    }
    if (work->mNoticed & 0x8000) {
        if (work->x304_ == 2) {
            fn_7F141994(work);
        } else {
            work->x308_ = 9;
            fn_7F141894(work);
        }
    }
    if (work->mNoticed & 0x10000) {
        work->x308_ = 10;
        fn_7F14AA44(work);
    }
    if (work->mAlarm > 0 || (work->mNoticed & 0x6000)) {
        work->x308_ = 11;
        fn_7F147958(work);
    }
    if (work->mNoticed & 0x400000) {
        work->x308_ = 15;
        fn_7F16A398(work);
    }
    if (work->mNoticed & 0x80) {
        work->x308_ = 5;
        fn_7F13994C(work);
    }
    if (work->mNoticed & 0x40) {
        work->x308_ = 6;
        fn_7F13FB78(work);
    }
    if ((work->mNoticed & 0x10) && fn_7F16E38C(&gSnakePosition)) {
        work->x308_ = 12;
        fn_7F1383C8(work);
    }
    if (work->mNoticed & 0x20000) {
        work->x308_ = 12;
        fn_7F1384F4(work);
    }
    if (work->mNoticed & 0x200) {
        if (gState->x13e_ == 2) {
            SoundPlayAt(0x50, &work->mActs->mControl->mPosition, 1);
            work->x308_ = kStateDone;
            fn_7F13DB28(work);
            if (fn_7F1293F0()) {
                work->x324_ |= 0x40;
            }
        } else {
            work->x308_ = 14;
            fn_7F144464(work);
        }
    }
    NoticeAlarm(work);
}

static void Notice8(WatcherWork* work) {
    if (work->mNoticed & 0x4200000) {
        work->x308_ = 7;
        fn_7F148690(work);
    }
    if (work->mNoticed & 0x8000) {
        work->x308_ = 9;
        fn_7F141894(work);
    }
    if (work->mNoticed & 0x10000) {
        work->x308_ = 10;
        fn_7F14AA44(work);
    }
    if (work->mAlarm > 0 || (work->mNoticed & 0x6000)) {
        work->x308_ = 11;
        fn_7F147958(work);
    }
    if (work->mNoticed & 0x400000) {
        work->x308_ = 15;
        fn_7F16A398(work);
    }
    if (work->mNoticed & 0x80) {
        work->x308_ = 5;
        fn_7F13994C(work);
    }
    if (work->mNoticed & 0x40) {
        work->x308_ = 6;
        fn_7F13FB78(work);
    }
    if ((work->mNoticed & 0x10) && fn_7F16E38C(&gSnakePosition)) {
        work->x308_ = 12;
        fn_7F1383C8(work);
    }
    if (work->mNoticed & 0x20000) {
        work->x308_ = 12;
        fn_7F1384F4(work);
    }
    if (work->mNoticed & 0x200) {
        if (gState->x13e_ == 2) {
            SoundPlayAt(0x50, &work->mActs->mControl->mPosition, 1);
            work->x308_ = kStateDone;
            fn_7F13DB28(work);
            if (fn_7F1293F0()) {
                work->x324_ |= 0x40;
            }
        } else {
            work->x308_ = 14;
            fn_7F144464(work);
        }
    }
    NoticeAlarm(work);
}

static void Notice9(WatcherWork* work) {
    if (work->mNoticed & 0x4200000) {
        work->x308_ = 7;
        fn_7F148690(work);
    }
    if (work->mNoticed & 0x1) {
        work->x308_ = 8;
        fn_7F146A0C(work);
    }
    if (work->mNoticed & 0x10000) {
        work->x308_ = 10;
        fn_7F14AA44(work);
    }
    if (work->mAlarm > 0 || (work->mNoticed & 0x6000)) {
        work->x308_ = 11;
        fn_7F147958(work);
    }
    if (work->mNoticed & 0x400000) {
        work->x308_ = 15;
        fn_7F16A398(work);
    }
    if (work->mNoticed & 0x80) {
        work->x308_ = 5;
        fn_7F13994C(work);
    }
    if (work->mNoticed & 0x40) {
        work->x308_ = 6;
        fn_7F13FB78(work);
    }
    if ((work->mNoticed & 0x10) && fn_7F16E38C(&gSnakePosition)) {
        work->x308_ = 12;
        fn_7F1383C8(work);
    }
    if (work->mNoticed & 0x20000) {
        work->x308_ = 12;
        fn_7F1384F4(work);
    }
    if (work->mNoticed & 0x200) {
        if (gState->x13e_ == 2) {
            SoundPlayAt(0x50, &work->mActs->mControl->mPosition, 1);
            work->x308_ = kStateDone;
            fn_7F13DB28(work);
            if (fn_7F1293F0()) {
                work->x324_ |= 0x40;
            }
        } else {
            work->x308_ = 14;
            fn_7F144464(work);
        }
    }
    NoticeAlarm(work);
}

static void Notice10(WatcherWork* work) {
    if (work->mNoticed & 0x4200000) {
        fn_7F1298AC(work);
        work->x308_ = 7;
        fn_7F148690(work);
    }
    if (work->mNoticed & 0x1) {
        fn_7F1298AC(work);
        work->x308_ = 8;
        fn_7F146A0C(work);
    }
    if ((work->mNoticed & 0x8000) && work->x304_ == 2) {
        fn_7F141994(work);
    }
    if (work->mAlarm > 0 || (work->mNoticed & 0x6000)) {
        fn_7F1298AC(work);
        work->x308_ = 11;
        fn_7F147958(work);
    }
    if (work->mNoticed & 0x400000) {
        fn_7F1298AC(work);
        work->x308_ = 15;
        fn_7F16A398(work);
    }
    if (work->mNoticed & 0x80) {
        fn_7F1298AC(work);
        work->x308_ = 5;
        fn_7F13994C(work);
    }
    if (work->mNoticed & 0x40) {
        fn_7F1298AC(work);
        work->x308_ = 6;
        fn_7F13FB78(work);
    }
    if ((work->mNoticed & 0x10) && fn_7F16E38C(&gSnakePosition)) {
        work->x308_ = 12;
        fn_7F1383C8(work);
    }
    if (work->mNoticed & 0x20000) {
        work->x308_ = 12;
        fn_7F1384F4(work);
    }
    if (work->mNoticed & 0x200) {
        if (gState->x13e_ == 2) {
            SoundPlayAt(0x50, &work->mActs->mControl->mPosition, 1);
            work->x308_ = kStateDone;
            fn_7F13DB28(work);
            if (fn_7F1293F0()) {
                work->x324_ |= 0x40;
            }
        } else {
            work->x308_ = 14;
            fn_7F144464(work);
        }
    }
    NoticeAlarm(work);
}

static void Notice11(WatcherWork* work) {
    if (work->mNoticed & 0x4200000) {
        work->x308_ = 7;
        fn_7F148690(work);
    }
    if (work->mSnake.mSeen != 2 && (work->mNoticed & 1)) {
        work->x308_ = 8;
        fn_7F146A0C(work);
    }
    if ((work->mNoticed & 0x8000) && work->x304_ == 2) {
        fn_7F141994(work);
    }
    if (work->mNoticed & 0x400000) {
        work->x308_ = 15;
        fn_7F16A398(work);
    }
    if (work->mNoticed & 0x80) {
        work->x308_ = 5;
        fn_7F13994C(work);
    }
    if (work->mNoticed & 0x40) {
        work->x308_ = 6;
        fn_7F13FB78(work);
    }
    if ((work->mNoticed & 0x10) && fn_7F16E38C(&gSnakePosition)) {
        work->x308_ = 12;
        fn_7F1383C8(work);
    }
    if (work->mNoticed & 0x20000) {
        work->x308_ = 12;
        fn_7F1384F4(work);
    }
    if (work->mNoticed & 0x200) {
        if (gState->x13e_ == 2) {
            SoundPlayAt(0x50, &work->mActs->mControl->mPosition, 1);
            work->x308_ = kStateDone;
            fn_7F13DB28(work);
            if (fn_7F1293F0()) {
                work->x324_ |= 0x40;
            }
        } else {
            work->x308_ = 14;
            fn_7F144464(work);
        }
    }
    NoticeAlarm(work);
}

static void Notice15(WatcherWork* work) {
    if (work->mNoticed & 0x4200000) {
        work->x308_ = 7;
        fn_7F148690(work);
    }
    if (work->mNoticed & 0x80) {
        work->x308_ = 5;
        fn_7F13994C(work);
    }
    if (work->mNoticed & 0x40) {
        work->x308_ = 6;
        fn_7F13FB78(work);
    }
    if (work->mNoticed & 0x20010) {
        work->x308_ = 12;
        fn_7F1383C8(work);
    }
    if (work->mNoticed & 0x200) {
        if (gState->x13e_ == 2) {
            SoundPlayAt(0x50, &work->mActs->mControl->mPosition, 1);
            work->x308_ = kStateDone;
            fn_7F13DB28(work);
            if (fn_7F1293F0()) {
                work->x324_ |= 0x40;
            }
        } else {
            work->x308_ = 14;
            fn_7F144464(work);
        }
    }
    NoticeAlarm(work);
}

static void Notice5(WatcherWork* work) {
    if ((work->mNoticed & 0x8000) && work->x304_ == 2) {
        fn_7F141994(work);
    }
    if (work->mNoticed & 0x40) {
        work->x308_ = 6;
        fn_7F13FB78(work);
    }
    if ((work->mNoticed & 0x10) && fn_7F16E38C(&gSnakePosition)) {
        work->x308_ = 12;
        fn_7F1383C8(work);
    }
    if (work->mNoticed & 0x20000) {
        work->x308_ = 12;
        fn_7F1384F4(work);
    }
    if (work->mNoticed & 0x200) {
        if (gState->x13e_ == 2) {
            SoundPlayAt(0x50, &work->mActs->mControl->mPosition, 1);
            work->x308_ = kStateDone;
            fn_7F13DB28(work);
            if (fn_7F1293F0()) {
                work->x324_ |= 0x40;
            }
        } else {
            work->x308_ = 14;
            fn_7F144464(work);
        }
    }
    NoticeAlarm(work);
}

static void Notice6(WatcherWork* work) {
    if ((work->mNoticed & 0x8000) && work->x304_ == 2) {
        fn_7F141994(work);
    }
    if ((work->mNoticed & 0x10) && fn_7F16E38C(&gSnakePosition)) {
        work->x308_ = 12;
        fn_7F1383C8(work);
    }
    if (work->mNoticed & 0x20000) {
        work->x308_ = 12;
        fn_7F1384F4(work);
    }
    if (work->mNoticed & 0x200) {
        if (gState->x13e_ == 2) {
            SoundPlayAt(0x50, &work->mActs->mControl->mPosition, 1);
            work->x308_ = kStateDone;
            fn_7F13DB28(work);
            if (fn_7F1293F0()) {
                work->x324_ |= 0x40;
            }
        } else {
            work->x308_ = 14;
            fn_7F144464(work);
        }
    }
    NoticeAlarm(work);
}

static void Notice12(WatcherWork* work) {
    if ((work->mNoticed & 0x8000) && work->x304_ == 2) {
        fn_7F141994(work);
    }
    if (work->mNoticed & 0x200) {
        if (gState->x13e_ == 2) {
            SoundPlayAt(0x50, &work->mActs->mControl->mPosition, 1);
            work->x308_ = kStateDone;
            fn_7F13DB28(work);
            if (fn_7F1293F0()) {
                work->x324_ |= 0x40;
            }
        } else {
            work->x308_ = 14;
            fn_7F144464(work);
        }
    }
    NoticeAlarm(work);
}

static void Notice14(WatcherWork* work) {
    NoticeAlarm(work);
}

static void Notice13(WatcherWork* work) {
    if ((work->mNoticed & 0x8000) && work->x304_ == 2) {
        fn_7F141994(work);
    }
    if (work->mNoticed & 0x200) {
        if (gState->x13e_ == 2) {
            SoundPlayAt(0x50, &work->mActs->mControl->mPosition, 1);
            work->x308_ = kStateDone;
            fn_7F13DB28(work);
            if (fn_7F1293F0()) {
                work->x324_ |= 0x40;
            }
        } else {
            work->x308_ = 14;
            fn_7F144464(work);
        }
    }
    NoticeAlarm(work);
}

/* WatcherActs.mObey for all this. */
static s32 Obey(WatcherActs* acts) {
    s32 orders = acts->mOrders;

    if (orders == 0) {
        return 0;
    }
    switch (orders) {
    case kOrderStand:
        fn_7F1159D8(acts, fn_7F128EBC, fn_7F126174(acts), orders);
        break;
    case kOrderWait:
        fn_7F1159D8(acts, fn_7F127290, 0x5D, orders);
        break;
    }
    return 1;
}

/* A message gave him another patrol: he goes there. */
static s32 TakePatrol(WatcherWork* work) {
    if (work->mWay->mPatrolBefore == work->mWay->mPatrol) {
        return 0;
    }
    fn_7F129704(work, work->mWay->mPatrolBefore);
    fn_7F12D7D4(work->mWay, &work->mGoal);
    work->x308_ = kStateWay;
    work->x30c_ = kStepCome;
    work->x314_ = 0;
    return 1;
}

static void WayWait(WatcherWork* work) {
    work->mActs->mOrders = kOrderWait;
    if (work->x314_ > 180) {
        work->x30c_ = kStepCome;
    }
    work->x314_++;
}

static void WayCome(WatcherWork* work) {
    if (TakePatrol(work)) {
        return;
    }
    if (fn_7F12D1BC(work->mState, &work->mGoal, work->mControl, work->x314_)) {
        STEP(work, kStepGo);
        work->mActs->xf4e_ = kGoesRunning;
    }
    work->mActs->mWantedYaw = work->mGoal.x10_;
    work->x314_++;
}

static void WayGo(WatcherWork* work) {
    if (fn_7F12D2EC(&work->mGoal, &work->mControl->mPosition, 350) < 0) {
        work->mWay->xc02_ = work->mWay->x980_[work->mWay->mNow];
        if (work->x330_ & 0x4000) {
            work->x330_ &= ~0x4000;
        } else {
            STEP(work, kStepStay);
        }
    } else {
        work->mActs->mWantedYaw = work->mGoal.x10_;
        work->x314_++;
    }
}

static void WayStay(WatcherWork* work) {
    work->mActs->mOrders = kOrderStand;
    if (work->mWay->xc02_ <= 0) {
        if (work->mWay->mCount > 1) {
            fn_7F12D748(work->mWay, &work->mGoal);
            work->x30c_ = kStepGo;
        }
        work->x314_ = 0;
    } else {
        work->mWay->xc02_--;
        work->x314_++;
    }
}

static void Follow(WatcherWork* work) {
    fn_7F12D90C(work->mState, &work->mGoal, work->mSquad);
    if (fn_7F12D1BC(work->mState, &work->mGoal, work->mControl, work->x314_)) {
        work->mActs->mWantedYaw = work->mGoal.x10_;
        STEP(work, kStepFollowClose);
    } else if (work->mSnake.mDistance < NEAR(work)) {
        work->x308_ = kStateNear;
        STEP(work, kStepLetGo);
    } else {
        work->mActs->mWantedYaw = work->mGoal.x10_;
        work->x314_++;
    }
}

static void FollowClose(WatcherWork* work) {
    fn_7F12D90C(work->mState, &work->mGoal, work->mSquad);
    if (fn_7F12D2EC(&work->mGoal, &work->mControl->mPosition, NEAR(work)) < 0) {
        work->x308_ = kStateNear;
        STEP(work, kStepLetGo);
        return;
    }
    if (work->x314_ & 0x20) {
        work->mState->mPlace = fn_7F1025F8(work->mControl->mMap, &work->mState->mAt, -1);
    }
    work->mState->mPlace = fn_7F1025F8(work->mControl->mMap, &work->mState->mAt, work->mState->mPlace);
    if (fn_7F1027E8(work->mState->mPlace, work->mGoal.mPlace) > 1) {
        STEP(work, kStepFollow);
        return;
    }
    work->mActs->mWantedYaw = work->mGoal.x10_;
    work->x314_++;
}

static void LetGo(WatcherWork* work) {
    if (work->mSnake.mDistance > 10000 - work->mNumber * 700) {
        work->x308_ = kStateFollow;
        STEP(work, kStepFollow);
    } else {
        work->x314_++;
    }
}

static void OnWay(WatcherWork* work) {
    switch (work->x30c_) {
    case kStepWait:
        WayWait(work);
        break;
    case kStepCome:
        work->x320_ |= 0x200;
        WayCome(work);
        break;
    case kStepGo:
        work->x320_ |= 0x400;
        WayGo(work);
        break;
    case kStepStay:
        work->x320_ |= 0x800;
        WayStay(work);
        break;
    }
}

static void Following(WatcherWork* work) {
    switch (work->x30c_) {
    case kStepFollow:
        Follow(work);
        break;
    case kStepFollowClose:
        FollowClose(work);
        break;
    }
}

static void Near(WatcherWork* work) {
    switch (work->x30c_) {
    case kStepLetGo:
        LetGo(work);
        break;
    }
}

static void AfterWay(WatcherWork* work) {
    Notice(work);
}

/* After a frame of each of the other states: back to his way if the state is over, then what he noticed. */
static void After4(WatcherWork* work) {
    if (!(work->x254_ & 0x40000)) {
        fn_7F154A98(work);
    }
    Notice4(work);
}

static void After15(WatcherWork* work) {
    if (!(work->x254_ & 0x400000)) {
        fn_7F152AEC(work);
    }
    Notice15(work);
}

static void After5(WatcherWork* work) {
    if (!(work->x254_ & 0x80)) {
        fn_7F154A98(work);
    }
    Notice5(work);
}

static void After6(WatcherWork* work) {
    if (!(work->x254_ & 0x40)) {
        fn_7F154A98(work);
    }
    Notice6(work);
}

static void After14(WatcherWork* work) {
    if (!(work->x254_ & 0x200)) {
        fn_7F154A98(work);
    }
    Notice14(work);
}

static void AfterDone(WatcherWork* work) {
}

static void After8(WatcherWork* work) {
    if (!(work->x254_ & 1)) {
        fn_7F154A98(work);
    }
    Notice8(work);
}

static void After9(WatcherWork* work) {
    if (!(work->x254_ & 0x8000)) {
        fn_7F154A98(work);
    }
    Notice9(work);
}

static void After10(WatcherWork* work) {
    if (!(work->x254_ & 0x10000)) {
        fn_7F1298AC(work);
        fn_7F154A98(work);
    }
    Notice10(work);
}

static void After13(WatcherWork* work) {
    if (!(work->x254_ & 0x20)) {
        fn_7F154A98(work);
    }
    Notice13(work);
}

static void After11(WatcherWork* work) {
    if (!(work->x254_ & 0x400)) {
        fn_7F154A98(work);
    }
    Notice11(work);
}

static void After12(WatcherWork* work) {
    if (!(work->x254_ & 0x10)) {
        fn_7F154A98(work);
    }
    Notice12(work);
}

static void After7(WatcherWork* work) {
    if (!(work->x254_ & 0x200000)) {
        fn_7F154A98(work);
    }
    Notice7(work);
}

void fn_7F154954(WatcherWork* work) {
    switch (work->x308_) {
    case kStateWay:
        OnWay(work);
        if (!(work->x330_ & 0x4000)) {
            AfterWay(work);
        }
        break;
    case kStateFollow:
        Following(work);
        break;
    case 8:
        fn_7F14693C(work);
        After8(work);
        break;
    case 9:
        fn_7F1417B0(work);
        After9(work);
        break;
    case 10:
        fn_7F14A928(work);
        After10(work);
        break;
    case 13:
        fn_7F13AC14(work);
        After13(work);
        break;
    case 11:
        fn_7F1478BC(work);
        After11(work);
        break;
    case 12:
        fn_7F138248(work);
        After12(work);
        break;
    case 7:
        fn_7F1485EC(work);
        After7(work);
        break;
    case 4:
        fn_7F135698(work);
        After4(work);
        break;
    case 15:
        fn_7F16A280(work);
        After15(work);
        break;
    case 5:
        fn_7F139838(work);
        After5(work);
        break;
    case 6:
        fn_7F13F9A4(work);
        After6(work);
        break;
    case 14:
        fn_7F144218(work);
        After14(work);
        break;
    case kStateNear:
        Near(work);
        break;
    case kStateDone:
        fn_7F13D678(work);
        AfterDone(work);
        break;
    }
}

void fn_7F154A98(WatcherWork* work) {
    fn_7F1292D0(work);
    work->x254_ = 0;
    work->mActs->mObey = Obey;
    work->mActs->mWantedYaw = -1;
    work->mActs->mOrders = 0;
    work->mActs->xfd8_ = -1;
    work->mLookColor = 1;
    if (work->mActs->xf0e_ & 0xF) {     /* an arm or a leg is hurt */
        work->x304_ = 0;
        work->x308_ = 13;
        work->x254_ = 0;
        fn_7F13AD7C(work);
        return;
    }
    if (work->x330_ & 0x4000) {
        Vec4 at;
        PatrolPoint* point = gMaps->mWays->mPatrols[work->mStartPatrol].mPoints;

        at.x = point->x;
        at.y = point->y;
        at.z = point->z;
        fn_7F12D9E0(&work->mGoal, &at, work->mControl->mMap);
    } else {
        fn_7F12D940(work->mWay, (s32)work->mState, &work->mGoal, &work->mControl->mPosition);
    }
    work->x304_ = 0;
    work->x308_ = kStateWay;
    work->x30c_ = kStepCome;
    work->x314_ = 0;
    work->mActs->xf4e_ = kGoesRunning;
}

void fn_7F154BC0(WatcherWork* work) {
    work->x304_ = 0;
    if (work->x258_ == 1 || work->x258_ == 2) {
        work->x308_ = 7;
        fn_7F148690(work);
    } else if (work->x324_ & 1) {
        work->x308_ = kStateDone;
        fn_7F13DB28(work);
    } else {
        work->x308_ = 13;
        work->x254_ = 0;
        fn_7F13ACF8(work);
    }
}

void fn_7F154C34(WatcherWork* work) {
    fn_7F154A98(work);
    if (work->x308_ != 13) {
        work->x30c_ = kStepWait;
    }
}

void fn_7F154C74(WatcherWork* work) {
    WatcherActs* acts;

    fn_7F154A98(work);
    work->mActs->mOrders = kOrderStand;
    work->mActs->mWantedYaw = work->mWay->mYaws[work->mWay->mNow];
    work->mWay->xc02_ = work->mWay->x980_[work->mWay->mNow];
    work->x30c_ = kStepStay;
    acts = work->mActs;
    fn_7F1159D8(work->mActs, fn_7F128EBC, fn_7F126174(acts), acts->mOrders);
}
