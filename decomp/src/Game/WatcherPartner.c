#include "Game/Watcher.h"

#include "Engine/GameState.h"
#include "Engine/Vector.h"
#include "Game/Control.h"
#include "Game/Effects.h"
#include "Game/Ground.h"
#include "Game/SoundPlace.h"

/* A guard who goes with a partner (WatcherWork.mPartner): he stays near him, stops and turns when he does, goes along his patrol instead
 * when the partner is out of action, and searches the zones around. What makes him leave that (WatcherWork.mNoticed) begins one of the
 * states of other files, and when that is over he comes back to his partner. What the bits and most of the states are is unknown. */

enum {                              /* bones, for a motion */
    kAllBones = 0xFFFFFF
};

enum {                              /* WatcherActs.mTraits: kinds of guards that move in their own way */
    kTraitA = 0x8,
    kTraitC = 0x4000
};

enum {                              /* WatcherActs.mOrders here: what he shows while he stands; most are guesses */
    kOrderSign = 1,
    kOrder2 = 2,
    kOrderWait = 3,
    kOrder4 = 4,
    kOrderTurnLeft = 5,
    kOrderTurnRight = 6,
    kOrderFaced = 7,                /* the partner is in front of him */
    kOrderStand = 8
};

enum {                              /* WatcherWork.x308_, what he is about; 3 to 14: something he noticed */
    kStateWay = 0,                  /* goes along his own way */
    kStatePartner = 1,              /* goes with his partner */
    kStateAlone = 2,                /* the partner is out of action or out of sight */
    kStateDone = 15                 /* he fights or raises the alarm (a guess) */
};

enum {                              /* WatcherWork.x30c_, the step of it */
    kStepGo = 1,                    /* to the next point of his way */
    kStepStay = 2,                  /* at that point */
    kStepLook = 5,                  /* looks into the zones around */
    kStepNear = 8,                  /* stands beside his partner */
    kStepCome = 9,                  /* goes to him, or to the goal */
    kStepClose = 10,                /* goes close to him */
    kStepChoose = 13,               /* chooses zones to search */
    kStepZone = 14,                 /* goes to one */
    kStepSearch = 15,               /* looks round in it */
    kStepTurn = 16,                 /* turns to his partner */
    kStepWait = 17,
    kStepTurnAlike = 18,            /* turns the way his partner looks */
    kStepStagger = 19               /* waits, each guard for another time */
};

#define STEP(work, step) ((work)->x30c_ = (step), (work)->x314_ = 0)

/* Has a motion once, then stands. */
static void ActSign(WatcherActs* acts, s32 time) {
    if (time == 0) {
        fn_7F125F38(acts, 0, fn_7F126314(acts), 0, kAllBones, 40, 3);
        fn_7F12A928(acts, 12, 0x8000);
    }
    if (acts->mCheck(acts)) {
        return;
    }
    if (acts->mObey(acts)) {
        return;
    }
    if (acts->mBody->mMotion->mLayers->mFlags & 1) {
        acts->xf4c_ = 1;
        fn_7F11599C(acts, fn_7F1263C4);
    } else if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    }
}

static void ActTurn(WatcherActs* acts, s32 time) {
    if (time == 0) {
        fn_7F125F38(acts, 0, acts->mMotion, 0, kAllBones, 40, 3);
    }
    if (acts->mCheck(acts)) {
        return;
    }
    if (acts->mObey(acts)) {
        return;
    }
    if (acts->mBody->mMotion->mLayers->mFlags & 1) {
        acts->xf4c_ = 1;
        fn_7F11599C(acts, fn_7F1263C4);
    } else if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    }
}

/* fn_7F127290, but he isn't kept in his place. */
static void ActWait(WatcherActs* acts, s32 time) {
    if (time == 0) {
        if (acts->mMotion == 0x5E) {
            if (acts->mTraits & kTraitA) {
                fn_7F125EA8(acts, 0, 0xF0, 0, kAllBones, 40, 3, acts->xfdc_);
            } else if (acts->mTraits & kTraitC) {
                fn_7F125EA8(acts, 0, 0x169, 0, kAllBones, 40, 3, acts->xfdc_);
            } else {
                fn_7F125EA8(acts, 0, acts->mMotion, 0, kAllBones, 40, 3, acts->xfdc_);
            }
        } else {
            fn_7F125EA8(acts, 0, acts->mMotion, 0, kAllBones, 40, 3, acts->xfdc_);
        }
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
}

/* WatcherActs.mObey for all this. */
static s32 Obey(WatcherActs* acts) {
    s32 orders = acts->mOrders;

    if (orders == 0) {
        return 0;
    }
    switch (orders) {
    case kOrderSign:
        fn_7F1159D8(acts, ActSign, fn_7F126314(acts), orders);
        break;
    case kOrder4:
        fn_7F1159D8(acts, fn_7F127C68, 0x5F, orders);
        break;
    case kOrder2:
        fn_7F1159D8(acts, fn_7F127290, fn_7F126274(acts), orders);
        break;
    case kOrderWait:
        fn_7F1159D8(acts, ActWait, fn_7F1261DC(acts), orders);
        break;
    case kOrderTurnLeft:
        fn_7F1159D8(acts, ActTurn, fn_7F126394(acts), orders);
        break;
    case kOrderTurnRight:
        fn_7F1159D8(acts, ActTurn, fn_7F1263AC(acts), orders);
        break;
    case kOrderFaced:
        fn_7F1159D8(acts, fn_7F127290, fn_7F12632C(acts), orders);
        break;
    case kOrderStand:
        fn_7F1159D8(acts, fn_7F128EBC, fn_7F126174(acts), orders);
        break;
    }
    return 1;
}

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
        work->x308_ = 10;
        fn_7F135790(work);
    }
    if (work->mNoticed & 0x4200000) {
        work->x308_ = 9;
        fn_7F148690(work);
    }
    if (work->mNoticed & 0x1) {
        work->x308_ = 3;
        fn_7F146A0C(work);
    }
    if (work->mNoticed & 0x8000) {
        if (work->x304_ == 2) {
            fn_7F141994(work);
        } else {
            work->x308_ = 4;
            fn_7F141894(work);
        }
    }
    if (work->mNoticed & 0x10000) {
        work->x308_ = 5;
        fn_7F14AA44(work);
    }
    if (work->mAlarm > 0 || (work->mNoticed & 0x6000)) {
        work->x308_ = 7;
        fn_7F147958(work);
    }
    if (work->mNoticed & 0x400000) {
        work->x308_ = 11;
        fn_7F16A398(work);
    }
    if (work->mNoticed & 0x80) {
        work->x308_ = 12;
        fn_7F13994C(work);
    }
    if (work->mNoticed & 0x40) {
        work->x308_ = 13;
        fn_7F13FB78(work);
    }
    if ((work->mNoticed & 0x10) && fn_7F16E38C(&gSnakePosition)) {
        work->x308_ = 8;
        fn_7F1383C8(work);
    }
    if (work->mNoticed & 0x20000) {
        work->x308_ = 8;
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
    if (work->mNoticed & 0x400000) {
        work->x308_ = 11;
        fn_7F16A398(work);
    }
    if (work->mNoticed & 0x80) {
        if (work->x278_ == work->x280_) {
            fn_7F16E6E4(work->x280_);
        }
        work->x308_ = 12;
        fn_7F13994C(work);
    }
    if (work->mNoticed & 0x40) {
        if (work->x2d8_->x138_ == work->x280_) {
            fn_7F16E6E4(work->x280_);
        }
        work->x308_ = 13;
        fn_7F13FB78(work);
    }
    if (work->mNoticed & 0x20000) {
        work->x308_ = 8;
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
    if (work->mNoticed & 0x1) {
        work->x308_ = 3;
        fn_7F146A0C(work);
    }
    if (work->mNoticed & 0x8000) {
        if (work->x304_ == 2) {
            fn_7F141994(work);
        } else {
            work->x308_ = 4;
            fn_7F141894(work);
        }
    }
    if (work->mNoticed & 0x10000) {
        work->x308_ = 5;
        fn_7F14AA44(work);
    }
    if (work->mAlarm > 0 || (work->mNoticed & 0x6000)) {
        work->x308_ = 7;
        fn_7F147958(work);
    }
    if (work->mNoticed & 0x400000) {
        work->x308_ = 11;
        fn_7F16A398(work);
    }
    if (work->mNoticed & 0x80) {
        work->x308_ = 12;
        fn_7F13994C(work);
    }
    if (work->mNoticed & 0x40) {
        work->x308_ = 13;
        fn_7F13FB78(work);
    }
    if ((work->mNoticed & 0x10) && fn_7F16E38C(&gSnakePosition)) {
        work->x308_ = 8;
        fn_7F1383C8(work);
    }
    if (work->mNoticed & 0x20000) {
        work->x308_ = 8;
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

static void Notice3(WatcherWork* work) {
    if (work->mNoticed & 0x4200000) {
        work->x308_ = 9;
        fn_7F148690(work);
    }
    if (work->mNoticed & 0x8000) {
        work->x308_ = 4;
        fn_7F141894(work);
    }
    if (work->mNoticed & 0x10000) {
        work->x308_ = 5;
        fn_7F14AA44(work);
    }
    if (work->mAlarm > 0 || (work->mNoticed & 0x6000)) {
        work->x308_ = 7;
        fn_7F147958(work);
    }
    if (work->mNoticed & 0x400000) {
        work->x308_ = 11;
        fn_7F16A398(work);
    }
    if (work->mNoticed & 0x80) {
        work->x308_ = 12;
        fn_7F13994C(work);
    }
    if (work->mNoticed & 0x40) {
        work->x308_ = 13;
        fn_7F13FB78(work);
    }
    if ((work->mNoticed & 0x10) && fn_7F16E38C(&gSnakePosition)) {
        work->x308_ = 8;
        fn_7F1383C8(work);
    }
    if (work->mNoticed & 0x20000) {
        work->x308_ = 8;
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
    if (work->mNoticed & 0x4200000) {
        work->x308_ = 9;
        fn_7F148690(work);
    }
    if (work->mNoticed & 0x1) {
        work->x308_ = 3;
        fn_7F146A0C(work);
    }
    if (work->mNoticed & 0x10000) {
        work->x308_ = 5;
        fn_7F14AA44(work);
    }
    if (work->mAlarm > 0 || (work->mNoticed & 0x6000)) {
        work->x308_ = 7;
        fn_7F147958(work);
    }
    if (work->mNoticed & 0x400000) {
        work->x308_ = 11;
        fn_7F16A398(work);
    }
    if (work->mNoticed & 0x80) {
        work->x308_ = 12;
        fn_7F13994C(work);
    }
    if (work->mNoticed & 0x40) {
        work->x308_ = 13;
        fn_7F13FB78(work);
    }
    if ((work->mNoticed & 0x10) && fn_7F16E38C(&gSnakePosition)) {
        work->x308_ = 8;
        fn_7F1383C8(work);
    }
    if (work->mNoticed & 0x20000) {
        work->x308_ = 8;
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

static void Notice5(WatcherWork* work) {
    if (work->mNoticed & 0x4200000) {
        fn_7F1298AC(work);
        work->x308_ = 9;
        fn_7F148690(work);
    }
    if (work->mNoticed & 0x1) {
        fn_7F1298AC(work);
        work->x308_ = 3;
        fn_7F146A0C(work);
    }
    if ((work->mNoticed & 0x8000) && work->x304_ == 2) {
        fn_7F141994(work);
    }
    if (work->mAlarm > 0 || (work->mNoticed & 0x6000)) {
        fn_7F1298AC(work);
        work->x308_ = 7;
        fn_7F147958(work);
    }
    if (work->mNoticed & 0x400000) {
        fn_7F1298AC(work);
        work->x308_ = 11;
        fn_7F16A398(work);
    }
    if (work->mNoticed & 0x80) {
        fn_7F1298AC(work);
        work->x308_ = 12;
        fn_7F13994C(work);
    }
    if (work->mNoticed & 0x40) {
        fn_7F1298AC(work);
        work->x308_ = 13;
        fn_7F13FB78(work);
    }
    if ((work->mNoticed & 0x10) && fn_7F16E38C(&gSnakePosition)) {
        work->x308_ = 8;
        fn_7F1383C8(work);
    }
    if (work->mNoticed & 0x20000) {
        work->x308_ = 8;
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
    if (work->mNoticed & 0x4200000) {
        work->x308_ = 9;
        fn_7F148690(work);
    }
    if (work->x186_ != 2 && (work->mNoticed & 1)) {
        work->x308_ = 3;
        fn_7F146A0C(work);
    }
    if ((work->mNoticed & 0x8000) && work->x304_ == 2) {
        fn_7F141994(work);
    }
    if (work->mNoticed & 0x400000) {
        work->x308_ = 11;
        fn_7F16A398(work);
    }
    if (work->mNoticed & 0x80) {
        work->x308_ = 12;
        fn_7F13994C(work);
    }
    if (work->mNoticed & 0x40) {
        work->x308_ = 13;
        fn_7F13FB78(work);
    }
    if ((work->mNoticed & 0x10) && fn_7F16E38C(&gSnakePosition)) {
        work->x308_ = 8;
        fn_7F1383C8(work);
    }
    if (work->mNoticed & 0x20000) {
        work->x308_ = 8;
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
        work->x308_ = 9;
        fn_7F148690(work);
    }
    if (work->mNoticed & 0x80) {
        work->x308_ = 12;
        fn_7F13994C(work);
    }
    if (work->mNoticed & 0x40) {
        work->x308_ = 13;
        fn_7F13FB78(work);
    }
    if (work->mNoticed & 0x20010) {
        work->x308_ = 8;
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

static void Notice12(WatcherWork* work) {
    if ((work->mNoticed & 0x8000) && work->x304_ == 2) {
        fn_7F141994(work);
    }
    if (work->mNoticed & 0x40) {
        work->x308_ = 13;
        fn_7F13FB78(work);
    }
    if ((work->mNoticed & 0x10) && fn_7F16E38C(&gSnakePosition)) {
        work->x308_ = 8;
        fn_7F1383C8(work);
    }
    if (work->mNoticed & 0x20000) {
        work->x308_ = 8;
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

static void Notice13(WatcherWork* work) {
    if ((work->mNoticed & 0x8000) && work->x304_ == 2) {
        fn_7F141994(work);
    }
    if ((work->mNoticed & 0x10) && fn_7F16E38C(&gSnakePosition)) {
        work->x308_ = 8;
        fn_7F1383C8(work);
    }
    if (work->mNoticed & 0x20000) {
        work->x308_ = 8;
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

static void Notice6(WatcherWork* work) {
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

/* Is the partner near and in front of him? */
static s32 PartnerIsFaced(WatcherWork* work) {
    s32 way = AngleWay(work->mControl->mRotation.y, work->mPartnerSeen.x18_);

    if (way > 0x100 || way < -0x100) {
        return 0;
    }
    return work->mPartnerSeen.mDistance <= 2500;
}

/* Does the partner look another way, so that he has to turn? */
static s32 PartnerLooksAway(WatcherWork* work) {
    s32 way;

    if (work->mPartner->mActs->mFlags & 2) {
        return 0;
    }
    way = AngleWay(work->mControl->mRotation.y, work->mPartner->mControl->mRotation.y);
    if (way < 0x600 && way > -0x600) {
        return 0;
    }
    way = AngleWay(work->mControl->mRotation.y, fn_7F17427C(&work->mControl->mPosition, &work->mPartner->mControl->mPosition));
    if (way > 0x200 && way < -0x200) {  /* never; || was meant */
        return 0;
    }
    return 1;
}

static s32 PartnerIsLeft(WatcherWork* work) {
    return AngleWay(work->mControl->mRotation.y, work->mPartnerSeen.x18_) <= 0;
}

/* Does the partner move, and is he near? */
static s32 PartnerPasses(WatcherWork* work) {
    if ((work->mPartner->mActs->mFlags & 2) == 0) {
        return 0;
    }
    return work->mPartnerSeen.mDistance < 1500;
}

/* Is he dead, asleep or the like? */
static s32 PartnerIsOut(WatcherWork* work) {
    return (work->mPartner->mActs->mFlags & 0x80004000) != 0;
}

/* The next point of the partner's patrol is the goal. */
static void NextPoint(WatcherWork* work) {
    work->x31c_ = fn_7F12D878(work->mPartner->mWay, &work->mGoal, work->x31c_);
    work->x314_ = 0;
}

static void ObeyFromNow(WatcherWork* work) {
    work->mActs->mObey = Obey;
    work->mActs->mWantedYaw = -1;
    work->mActs->mOrders = 0;
    work->mActs->xfd8_ = -1;
}

static void Stagger(WatcherWork* work) {
    if (work->x314_ >= work->mNumber * 30) {
        STEP(work, kStepCome);
    } else {
        work->mActs->mOrders = kOrderStand;
        work->x314_++;
    }
}

/* The steps with his partner. */
static void PartnerCome(WatcherWork* work) {
    fn_7F12DB14(&work->mPartnerSeen, &work->mGoal);
    if (fn_7F12D1BC(work->mState, &work->mGoal, work->mControl, work->x314_)) {
        work->mActs->mWantedYaw = work->mPartnerSeen.x18_;
        STEP(work, kStepClose);
        return;
    }
    if (work->mPartnerSeen.mDistance < 2000) {
        STEP(work, kStepNear);
        return;
    }
    if (PartnerIsOut(work)) {
        work->x31c_ = work->mPartner->mWay->mNow;
        work->mActs->mWantedYaw = work->mGoal.x10_;
        work->x308_ = kStateAlone;
        STEP(work, kStepCome);
        return;
    }
    if (work->mPartnerSeen.mDistance < 4000) {
        work->mActs->xf4e_ = kGoesSlowly;
    } else {
        work->mActs->xf4e_ = kGoesRunning;
    }
    work->mActs->mWantedYaw = work->mGoal.x10_;
    work->x314_++;
}

static void PartnerClose(WatcherWork* work) {
    fn_7F12DB14(&work->mPartnerSeen, &work->mGoal);
    if (fn_7F12D2EC(&work->mGoal, &work->mControl->mPosition, 2000) < 0) {
        STEP(work, kStepNear);
        return;
    }
    if (work->x314_ & 0x20) {
        work->mState->mPlace = fn_7F1025F8(work->mControl->mMap, &work->mState->mAt, -1);
    }
    if (work->mPartnerSeen.mSeen != 3) {
        STEP(work, kStepCome);
        return;
    }
    if (PartnerIsOut(work)) {
        work->x31c_ = work->mPartner->mWay->mNow;
        work->mActs->mWantedYaw = work->mGoal.x10_;
        work->x308_ = kStateAlone;
        STEP(work, kStepClose);
        return;
    }
    if (work->mPartnerSeen.mDistance < 4000) {
        work->mActs->xf4e_ = kGoesSlowly;
    } else {
        work->mActs->xf4e_ = kGoesRunning;
    }
    work->mActs->mWantedYaw = work->mPartnerSeen.x18_;
    work->x314_++;
}

static void PartnerNear(WatcherWork* work) {
    if (PartnerIsFaced(work)) {
        work->mActs->mOrders = kOrderFaced;
    } else {
        work->mActs->mOrders = kOrderWait;
    }
    if (PartnerLooksAway(work)) {
        STEP(work, kStepTurnAlike);
        return;
    }
    if (work->x314_ > 60 && PartnerPasses(work)) {
        STEP(work, kStepTurn);
        return;
    }
    if (work->mPartnerSeen.mDistance > 3000) {
        STEP(work, kStepClose);
        return;
    }
    if (PartnerIsOut(work)) {
        work->x31c_ = work->mPartner->mWay->mNow;
        work->mActs->mWantedYaw = work->mGoal.x10_;
        work->x308_ = kStateAlone;
        STEP(work, kStepNear);
        return;
    }
    work->x314_++;
}

static void PartnerTurn(WatcherWork* work) {
    if (work->x314_ == 0) {
        if (PartnerIsLeft(work)) {
            work->mActs->mOrders = kOrderTurnRight;
        } else {
            work->mActs->mOrders = kOrderTurnLeft;
        }
    }
    if (work->x314_ > 60) {
        work->mActs->mOrders = kOrderWait;
        STEP(work, kStepNear);
    } else {
        work->x314_++;
    }
}

static void PartnerTurnAlike(WatcherWork* work) {
    if (work->x314_ == 1) {
        work->mActs->mWantedYaw = work->mPartner->mControl->mRotation.y;
    }
    if (work->x314_ > 4) {
        work->mActs->mOrders = kOrderWait;
        STEP(work, kStepNear);
    } else {
        work->x314_++;
    }
}

/* The steps alone. */
static void AloneCome(WatcherWork* work) {
    if (fn_7F12D1BC(work->mState, &work->mGoal, work->mControl, work->x314_)) {
        STEP(work, kStepClose);
    } else if (work->mPartnerSeen.mDistance < 2000) {
        STEP(work, kStepLook);
    } else {
        work->mActs->mWantedYaw = work->mGoal.x10_;
        work->x314_++;
    }
}

static void AloneClose(WatcherWork* work) {
    if (fn_7F12D2EC(&work->mGoal, &work->mControl->mPosition, 2000) < 0) {
        STEP(work, kStepLook);
    } else {
        work->mActs->mWantedYaw = work->mGoal.x10_;
        work->x314_++;
    }
}

static void AloneNear(WatcherWork* work) {
    work->mActs->mOrders = kOrderWait;
    if (work->x314_ > 600) {
        STEP(work, kStepCome);
    } else {
        work->x314_++;
    }
}

/* Every two seconds he aims into another zone next to his. */
static void AloneLook(WatcherWork* work) {
    s32 zone;
    s32 turn;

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
    if (work->x314_ > 320) {
        STEP(work, kStepChoose);
    } else {
        work->mActs->mOrders = kOrderWait;
        work->x314_++;
    }
}

static void AloneChoose(WatcherWork* work) {
    work->mActs->mOrders = kOrderWait;
    if (work->x314_ > 4) {
        work->x2a8_ = fn_7F12A548(work);
        if (work->x2a8_ > 0) {
            fn_7F12DC24(&work->mGoal, work->x2ae_[0], work->x2b8_);
            work->x30c_ = kStepZone;
        } else {
            NextPoint(work);
            work->x30c_ = kStepCome;
        }
        work->x314_ = 0;
        return;
    }
    work->x314_++;
}

static void AloneZone(WatcherWork* work) {
    s32 way = fn_7F12A748(work);

    if (way <= 1) {
        work->x334_ |= 0x400;
        work->mActs->mAimAt = work->mGoal.mAt;
        if (way < 1) {
            work->mActs->mAimAt.y += 1000.0f;
        }
        work->mActs->xf4e_ = kGoesAiming;
    } else {
        work->mActs->xf4e_ = kGoesWalking;
    }
    if (fn_7F12D240(work->mState, &work->mGoal, work->mControl, work->x314_)) {
        work->mActs->xf4e_ = kGoesWalking;
        STEP(work, kStepSearch);
        return;
    }
    work->mActs->mWantedYaw = work->mGoal.x10_;
    work->x314_++;
}

/* Aims into the zones around, but not into the one that he came from; then to the next zone or back to the patrol. */
static void AloneSearch(WatcherWork* work) {
    s32 zone;
    s16 number;

    work->x320_ |= 2;
    if (work->x314_ == 0) {
        work->mActs->mAimYaw = work->mControl->mRotation.y;
    } else if (work->x314_ % 60 == 0) {
        zone = fn_7F12A774(work->mControl->mPlace & 0xFF, work->x314_ / 60 - 1, work->mControl->mMap);
        if (PlaceMap(work->mControl->mPlace) == PlaceMap(work->mPlaces[1]) && zone == PlaceZone(work->mPlaces[1])) {
            work->x314_ += 59;
        } else if (zone != 0xFF) {
            work->mActs->mAimYaw = fn_7F12A818(&work->mControl->mPosition, zone, work->mControl->mMap);
        } else {
            work->x314_ = 300;
        }
    }
    if (work->x314_ >= 300) {
        number = work->x2ac_ + 1;
        work->x2ac_ = number;
        if (work->x2a8_ > number) {
            fn_7F12DC24(&work->mGoal, work->x2ae_[number], work->x2b8_);
            work->x30c_ = kStepZone;
        } else {
            NextPoint(work);
            work->x30c_ = kStepCome;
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

/* The steps along his own way, as in Game/WatcherWay.c. */
static void WayWait(WatcherWork* work) {
    if (work->x314_ > 60) {
        STEP(work, kStepCome);
    } else {
        work->x314_++;
    }
}

static void WayCome(WatcherWork* work) {
    if (fn_7F12D1BC(work->mState, &work->mGoal, work->mControl, work->x314_)) {
        STEP(work, kStepGo);
        fn_7F12D748(work->mWay, &work->mGoal);
        work->mActs->xf4e_ = kGoesSlowly;
    } else {
        work->mActs->mWantedYaw = work->mGoal.x10_;
        work->x314_++;
    }
}

static void WayGo(WatcherWork* work) {
    if (fn_7F12D2EC(&work->mGoal, &work->mControl->mPosition, 350) < 0) {
        work->mActs->mWantedYaw = work->mWay->mYaws[work->mWay->mNow];
        work->mWay->xc02_ = work->mWay->x980_[work->mWay->mNow];
        STEP(work, kStepStay);
    } else {
        work->mActs->mWantedYaw = work->mGoal.x10_;
        work->x314_++;
    }
}

static void WayStay(WatcherWork* work) {
    if (work->mWay->xc02_ <= 0) {
        fn_7F12D748(work->mWay, &work->mGoal);
        STEP(work, kStepGo);
    } else {
        work->mWay->xc02_--;
        work->x314_++;
    }
}

static void OnWay(WatcherWork* work) {
    switch (work->x30c_) {
    case kStepWait:
        WayWait(work);
        break;
    case kStepCome:
        WayCome(work);
        break;
    case kStepGo:
        WayGo(work);
        break;
    case kStepStay:
        WayStay(work);
        break;
    }
}

static void WithPartner(WatcherWork* work) {
    switch (work->x30c_) {
    case kStepWait:
        WayWait(work);
        break;
    case kStepCome:
        PartnerCome(work);
        break;
    case kStepClose:
        PartnerClose(work);
        break;
    case kStepNear:
        PartnerNear(work);
        break;
    case kStepTurn:
        PartnerTurn(work);
        break;
    case kStepTurnAlike:
        PartnerTurnAlike(work);
        break;
    case kStepStagger:
        Stagger(work);
        break;
    }
}

static void Alone(WatcherWork* work) {
    switch (work->x30c_) {
    case kStepWait:
        WayWait(work);
        break;
    case kStepCome:
        AloneCome(work);
        break;
    case kStepClose:
        AloneClose(work);
        break;
    case kStepNear:
        AloneNear(work);
        break;
    case kStepLook:
        AloneLook(work);
        break;
    case kStepChoose:
        AloneChoose(work);
        break;
    case kStepZone:
        AloneZone(work);
        break;
    case kStepSearch:
        AloneSearch(work);
        break;
    case kStepStagger:
        Stagger(work);
        break;
    }
    if (!PartnerIsOut(work) && work->mPartnerSeen.mSeen == 3) {
        work->x308_ = kStatePartner;
        STEP(work, kStepCome);
    }
}

static void AfterOwn(WatcherWork* work) {
    Notice(work);
}

/* After a frame of each of the other states: back to his partner if the state is over, then what he noticed. */
static void After10(WatcherWork* work) {
    if (!(work->x254_ & 0x40000)) {
        fn_7F121318(work);
    }
    Notice10(work);
}

static void After11(WatcherWork* work) {
    if (!(work->x254_ & 0x400000)) {
        fn_7F121318(work);
    }
    Notice11(work);
}

static void After12(WatcherWork* work) {
    if (!(work->x254_ & 0x80)) {
        fn_7F121318(work);
    }
    Notice12(work);
}

static void After13(WatcherWork* work) {
    if (!(work->x254_ & 0x40)) {
        fn_7F121318(work);
    }
    Notice13(work);
}

static void After14(WatcherWork* work) {
    if (!(work->x254_ & 0x200)) {
        fn_7F121318(work);
    }
    Notice14(work);
}

static void After3(WatcherWork* work) {
    if (!(work->x254_ & 1)) {
        fn_7F121318(work);
    }
    Notice3(work);
}

static void After4(WatcherWork* work) {
    if (!(work->x254_ & 0x8000)) {
        fn_7F121318(work);
    }
    Notice4(work);
}

static void After5(WatcherWork* work) {
    if (!(work->x254_ & 0x10000)) {
        fn_7F1298AC(work);
        fn_7F121318(work);
    }
    Notice5(work);
}

static void After6(WatcherWork* work) {
    if (!(work->x254_ & 0x20)) {
        fn_7F121318(work);
    }
    Notice6(work);
}

static void After7(WatcherWork* work) {
    if (!(work->x254_ & 0x400)) {
        fn_7F121318(work);
    }
    Notice7(work);
}

static void After8(WatcherWork* work) {
    if (!(work->x254_ & 0x10)) {
        fn_7F121318(work);
    }
    Notice8(work);
}

static void After9(WatcherWork* work) {
    if (!(work->x254_ & 0x200000)) {
        fn_7F121318(work);
    }
    Notice9(work);
}

static void AfterDone(WatcherWork* work) {
}

void fn_7F1211C4(WatcherWork* work) {
    switch (work->x308_) {
    case kStateWay:
        OnWay(work);
        AfterOwn(work);
        break;
    case kStatePartner:
        WithPartner(work);
        AfterOwn(work);
        break;
    case kStateAlone:
        Alone(work);
        AfterOwn(work);
        break;
    case 3:
        fn_7F14693C(work);
        After3(work);
        break;
    case 4:
        fn_7F1417B0(work);
        After4(work);
        break;
    case 5:
        fn_7F14A928(work);
        After5(work);
        break;
    case 6:
        fn_7F13AC14(work);
        After6(work);
        break;
    case 7:
        fn_7F1478BC(work);
        After7(work);
        break;
    case 8:
        fn_7F138248(work);
        After8(work);
        break;
    case 9:
        fn_7F1485EC(work);
        After9(work);
        break;
    case 10:
        fn_7F135698(work);
        After10(work);
        break;
    case 11:
        fn_7F16A280(work);
        After11(work);
        break;
    case 12:
        fn_7F139838(work);
        After12(work);
        break;
    case 13:
        fn_7F13F9A4(work);
        After13(work);
        break;
    case 14:
        fn_7F144218(work);
        After14(work);
        break;
    case kStateDone:
        fn_7F13D678(work);
        AfterDone(work);
        break;
    }
    work->x310_++;
}

/* Back to his partner, or to the partner's patrol if he is out of action. */
void fn_7F121318(WatcherWork* work) {
    fn_7F1292D0(work);
    work->x254_ = 0;
    ObeyFromNow(work);
    work->mLookColor = 1;
    work->mPartnerSeen.x1c_ &= ~1;
    fn_7F130060(&work->mPartnerSeen, &work->mPartner->mControl->mPosition, &work->mPartner->mControl->mPlace, 0,
                &work->mPartner->mControl->mMap);
    fn_7F12DB14(&work->mPartnerSeen, &work->mGoal);
    if (work->mActs->xf0e_ & 0xF) {     /* an arm or a leg is hurt */
        work->x304_ = 3;
        work->x308_ = 6;
        work->x254_ = 0;
        fn_7F13AD7C(work);
        return;
    }
    work->x304_ = 3;
    if (PartnerIsOut(work)) {
        work->x31c_ = work->mPartner->mWay->mNow;
        fn_7F12D7D4(work->mPartner->mWay, &work->mGoal);
        work->x308_ = kStateAlone;
        work->x30c_ = kStepCome;
    } else {
        work->x308_ = kStatePartner;
        work->x30c_ = kStepCome;
    }
    work->x310_ = 0;
    work->x314_ = 0;
}

void fn_7F121430(WatcherWork* work) {
    if (work->x258_ == 1 || work->x258_ == 2) {
        work->x308_ = 9;
        fn_7F148690(work);
    } else if (work->x324_ & 1) {
        work->x308_ = kStateDone;
        fn_7F13DB28(work);
    } else {
        work->x308_ = 6;
        work->x254_ = 0;
        fn_7F13ACF8(work);
    }
}

void fn_7F1214A0(WatcherWork* work) {
    fn_7F121318(work);
    work->x30c_ = kStepWait;
}

void fn_7F1214D4(WatcherWork* work) {
    Vec4 at;

    fn_7F121318(work);
    if (PartnerIsOut(work)) {
        at.x = work->mGoal.mAt.x;
        at.y = 1000.0f + work->mGoal.mAt.y;
        at.z = work->mGoal.mAt.z;
        fn_7F129CB0(work, &at, work->mGoal.mMap);
    } else {
        fn_7F129D8C(work->mControl, work->mGoal.mPlace, 8);
    }
}
