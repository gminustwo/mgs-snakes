#include "Game/Watcher.h"

#include "Engine/GameState.h"
#include "Game/Control.h"
#include "Game/Ground.h"
#include "Game/SoundPlace.h"

/* A guard who goes to his place first (WatcherWork.mStartPatrol, read into mWay2) and stands at its points, or keeps near to where the squad
 * goes. What makes him leave that (WatcherWork.mNoticed) begins one of the states of other files, and when that is over he comes back. Near
 * to Game/WatcherPartner.c, with other numbers for the same states. What the bits and most of the states are is unknown. */

enum {                              /* bones, for a motion */
    kAllBones = 0xFFFFFF
};

enum {                              /* WatcherActs.mOrders here: what he shows while he stands */
    kOrderStand = 1,
    kOrderLook = 2                  /* he looks round as well */
};

enum {                              /* WatcherWork.x308_, what he is about; 4 to 15: something he noticed */
    kStateWay = 0,
    kStateDone = 1,                 /* he fights or raises the alarm (a guess) */
    kStateFollow = 2,               /* goes to where the squad goes, */
    kStateNear = 3,                 /* and is near enough */
    kStateHurt = 13
};

enum {                              /* WatcherWork.x30c_, the step of it */
    kStepCome = 0,                  /* to the first point */
    kStepGo = 1,                    /* to the next point */
    kStepStay = 2,                  /* at that point */
    kStepFar = 3,
    kStepClose = 4,
    kStepNear = 5,
    kStepWait = 6,
    kStepStagger = 7                /* waits, each guard for another time */
};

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
    } else if (work->x186_ == 3) {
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
    if (work->x186_ != 2 && (work->mNoticed & 1)) {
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

/* Has a motion and looks to both sides, over and over. */
static void ActLook(WatcherActs* acts, s32 time) {
    s32 step;

    acts->mBody->mFlags |= 1;
    acts->mControl->mStep = lbl_7F493220;
    fn_7F115CE4(acts, 1);
    if (time == 0) {
        fn_7F125F38(acts, 0, acts->mMotion, 0, kAllBones, 40, 3);
    }
    if (acts->mCheck(acts)) {
        return;
    }
    if (acts->mOrders != acts->xfd8_) {
        if (!acts->mObey(acts)) {
            fn_7F11599C(acts, fn_7F1263C4);
        }
        return;
    }
    if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    }
    step = time % 270;
    if (step == 0) {
        acts->mAimYaw = acts->mControl->mTurn.y;
    } else if (step == 90) {
        acts->mAimYaw = acts->mControl->mTurn.y + 0x200;
    } else if (step == 180) {
        acts->mAimYaw = acts->mControl->mTurn.y - 0x200;
    }
    if (step == 269) {
        acts->xf4c_ = 1;
    }
}

/* WatcherActs.mObey for all this. */
static s32 Obey(WatcherActs* acts) {
    s32 orders = acts->mOrders;

    switch (orders) {
    case kOrderStand:
        fn_7F1159D8(acts, fn_7F128EBC, fn_7F126174(acts), orders);
        break;
    case kOrderLook:
        fn_7F1159D8(acts, ActLook, fn_7F126174(acts), orders);
        break;
    }
    return 0;
}

static s32 StayIsOver(WatcherWork* work) {
    if (work->mWay2->xc02_ <= 0) {
        return 1;
    }
    work->mWay2->xc02_--;
    return 0;
}

/* Is he to go to another place now? */
static s32 TakesPatrol(WatcherWork* work) {
    WatcherWay* way = work->mWay2;

    if (work->mStartPatrol == way->mPatrol) {
        return 0;
    }
    fn_7F129744(work, work->mStartPatrol);
    if (way->xc12_ < 0) {
        fn_7F12D940(work->mWay2, (s32)work->mState, &work->mGoal, &work->mControl->mPosition);
    } else {
        way->mNow = way->xc12_;
        fn_7F12D7D4(way, &work->mGoal);
    }
    work->x308_ = kStateWay;
    STEP(work, kStepCome);
    return 1;
}

static void Stagger(WatcherWork* work) {
    if (work->x314_ >= work->mNumber * 30) {
        STEP(work, kStepCome);
    } else {
        work->mActs->mOrders = kOrderStand;
        work->x314_++;
    }
}

static void WayWait(WatcherWork* work) {
    if (work->x314_ > 60) {
        STEP(work, kStepCome);
    }
    work->x314_++;
}

static void WayCome(WatcherWork* work) {
    if (fn_7F12D1BC(work->mState, &work->mGoal, work->mControl, work->x314_)) {
        STEP(work, kStepGo);
        work->mActs->xf4e_ = kGoesWalking;
    }
    work->mActs->mWantedYaw = work->mGoal.x10_;
    work->x314_++;
}

static void WayGo(WatcherWork* work) {
    if (fn_7F12D2EC(&work->mGoal, &work->mControl->mPosition, 350) < 0) {
        if (TakesPatrol(work)) {
            return;
        }
        work->mActs->mWantedYaw = work->mWay2->mYaws[work->mWay2->mNow];
        work->mWay2->xc02_ = work->mWay2->x980_[work->mWay2->mNow];
        STEP(work, kStepStay);
    } else {
        work->mActs->mWantedYaw = work->mGoal.x10_;
        work->x314_++;
    }
}

static void WayStay(WatcherWork* work) {
    if (work->mStartPatrol == work->mWay->mPatrol) {
        work->mActs->mOrders = kOrderStand;
    }
    if (StayIsOver(work)) {
        if (TakesPatrol(work)) {
            return;
        }
        if (work->mWay2->mCount > 1) {
            fn_7F12D748(work->mWay2, &work->mGoal);
            work->x30c_ = kStepGo;
        }
        work->x314_ = 0;
    } else {
        work->x314_++;
    }
}

/* After the squad: the higher his number, the nearer to Snake he goes. */
static void FollowFar(WatcherWork* work) {
    fn_7F12D90C(work->mState, &work->mGoal, work->mSquad);
    if (fn_7F12D1BC(work->mState, &work->mGoal, work->mControl, work->x314_)) {
        work->mActs->mWantedYaw = work->mGoal.x10_;
        STEP(work, kStepClose);
    } else if (work->mSnakeDistance < 9000 - work->mNumber * 700) {
        work->x308_ = kStateNear;
        STEP(work, kStepNear);
    } else {
        work->mActs->mWantedYaw = work->mGoal.x10_;
        work->x314_++;
    }
}

static void FollowClose(WatcherWork* work) {
    fn_7F12D90C(work->mState, &work->mGoal, work->mSquad);
    if (fn_7F12D2EC(&work->mGoal, &work->mControl->mPosition, 9000 - work->mNumber * 700) < 0) {
        work->x308_ = kStateNear;
        STEP(work, kStepNear);
        return;
    }
    if (work->x314_ & 0x20) {
        work->mState->mPlace = fn_7F1025F8(work->mControl->mMap, &work->mState->mAt, -1);
    }
    work->mState->mPlace = fn_7F1025F8(work->mControl->mMap, &work->mState->mAt, work->mState->mPlace);
    if (fn_7F1027E8(work->mState->mPlace, work->mGoal.mPlace) > 1) {
        STEP(work, kStepFar);
        return;
    }
    work->mActs->mWantedYaw = work->mGoal.x10_;
    work->x314_++;
}

static void NearStay(WatcherWork* work) {
    if (work->mSnakeDistance > 10000 - work->mNumber * 700) {
        work->x308_ = kStateFollow;
        STEP(work, kStepFar);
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
    case kStepStagger:
        Stagger(work);
        break;
    }
}

static void Follow(WatcherWork* work) {
    switch (work->x30c_) {
    case kStepFar:
        FollowFar(work);
        break;
    case kStepClose:
        FollowClose(work);
        break;
    }
}

static void Near(WatcherWork* work) {
    switch (work->x30c_) {
    case kStepNear:
        NearStay(work);
        break;
    }
}

static void AfterOwn(WatcherWork* work) {
    Notice(work);
}

/* After a frame of each of the other states: back to his way if the state is over, then what he noticed. */
static void After4(WatcherWork* work) {
    if (!(work->x254_ & 0x40000)) {
        fn_7F152AEC(work);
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
        fn_7F152AEC(work);
    }
    Notice5(work);
}

static void After6(WatcherWork* work) {
    if (!(work->x254_ & 0x40)) {
        fn_7F152AEC(work);
    }
    Notice6(work);
}

static void After14(WatcherWork* work) {
    if (!(work->x254_ & 0x200)) {
        fn_7F152AEC(work);
    }
    Notice14(work);
}

static void AfterDone(WatcherWork* work) {
}

static void After8(WatcherWork* work) {
    if (!(work->x254_ & 1)) {
        fn_7F152AEC(work);
    }
    Notice8(work);
}

static void After9(WatcherWork* work) {
    if (!(work->x254_ & 0x8000)) {
        fn_7F152AEC(work);
    }
    Notice9(work);
}

static void After10(WatcherWork* work) {
    if (!(work->x254_ & 0x10000)) {
        fn_7F1298AC(work);
        fn_7F152AEC(work);
    }
    Notice10(work);
}

static void After13(WatcherWork* work) {
    if (!(work->x254_ & 0x20)) {
        fn_7F152AEC(work);
    }
    Notice13(work);
}

static void After11(WatcherWork* work) {
    if (!(work->x254_ & 0x400)) {
        fn_7F152AEC(work);
    }
    Notice11(work);
}

static void After12(WatcherWork* work) {
    if (!(work->x254_ & 0x10)) {
        fn_7F152AEC(work);
    }
    Notice12(work);
}

static void After7(WatcherWork* work) {
    if (!(work->x254_ & 0x200000)) {
        fn_7F152AEC(work);
    }
    Notice7(work);
}

void fn_7F1529B4(WatcherWork* work) {
    switch (work->x308_) {
    case kStateWay:
        OnWay(work);
        AfterOwn(work);
        break;
    case kStateFollow:
        Follow(work);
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
    case kStateHurt:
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

/* Back to his place, or he is there already. */
void fn_7F152AEC(WatcherWork* work) {
    WatcherActs* acts;

    fn_7F1292D0(work);
    work->x254_ = 0;
    work->mLookColor = 1;
    if (work->mActs->mFlags & 0x100000000000LL) {
        fn_7F129BF4(work);
    }
    work->mActs->mObey = Obey;
    work->mActs->mWantedYaw = -1;
    work->mActs->mOrders = 0;
    work->mActs->xfd8_ = -1;
    work->x324_ &= ~0x80;
    if (work->mActs->xf0e_ & 0xF) {     /* an arm or a leg is hurt */
        work->x304_ = 3;
        work->x308_ = kStateHurt;
        work->x254_ = 0;
        fn_7F13AD7C(work);
        return;
    }
    fn_7F12FE0C(work->mWay2, work->mStartPatrol);
    work->mWay2->mPatrol = work->mStartPatrol;
    work->mWay2->mNow = 0;
    fn_7F12D940(work->mWay2, (s32)work->mState, &work->mGoal, &work->mControl->mPosition);
    work->x304_ = 3;
    work->x308_ = kStateWay;
    if ((work->mActs->mFlags & 0x100000000000LL) && work->mStartPatrol == work->mWay->mPatrol) {
        work->mActs->mOrders = kOrderStand;
        work->mActs->mWantedYaw = work->mWay2->mYaws[work->mWay2->mNow];
        work->mWay2->xc02_ = work->mWay2->x980_[work->mWay2->mNow];
        work->x30c_ = kStepStay;
        acts = work->mActs;
        fn_7F1159D8(work->mActs, fn_7F128EBC, fn_7F126174(acts), acts->mOrders);
    } else {
        work->x30c_ = kStepCome;
    }
    work->x314_ = 0;
    work->mActs->xf4e_ = kGoesRunning;
}

/* He comes to himself (a guess). */
void fn_7F152CD8(WatcherWork* work) {
    work->x304_ = 3;
    if (work->x258_ == 1 || work->x258_ == 2) {
        work->x308_ = 7;
        fn_7F148690(work);
    } else if (work->x324_ & 1) {
        work->x308_ = kStateDone;
        fn_7F13DB28(work);
    } else {
        work->x308_ = kStateHurt;
        work->x254_ = 0;
        fn_7F13ACF8(work);
    }
}

void fn_7F152D50(WatcherWork* work) {
    fn_7F152AEC(work);
    if (work->x308_ != kStateHurt) {
        work->x30c_ = kStepWait;
    }
}

/* He is at his place at once. */
void fn_7F152D90(WatcherWork* work) {
    WatcherActs* acts;
    Vec4 at;

    fn_7F152AEC(work);
    if (work->mStartPatrol == work->mWay->mPatrol) {
        work->mActs->mOrders = kOrderStand;
        work->mActs->mWantedYaw = work->mWay2->mYaws[work->mWay2->mNow];
        work->mWay2->xc02_ = work->mWay2->x980_[work->mWay2->mNow];
        STEP(work, kStepStay);
        acts = work->mActs;
        fn_7F1159D8(work->mActs, fn_7F128EBC, fn_7F126174(acts), acts->mOrders);
    } else {
        work->mWay2->mNow = 0;
        fn_7F12D7D4(work->mWay2, &work->mGoal);
        at.x = work->mGoal.mAt.x;
        at.y = 1000.0f + work->mGoal.mAt.y;
        at.z = work->mGoal.mAt.z;
        fn_7F129CB0(work, &at, work->mGoal.mMap);
    }
}
