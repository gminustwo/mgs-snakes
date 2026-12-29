#include "Engine/Ease.h"
#include "Engine/GameState.h"
#include "Engine/NameHash.h"
#include "Engine/Vector.h"
#include "Game/Effects.h"
#include "Game/GuardTools.h"
#include "Game/HungModel.h"
#include "Game/SquadMembers.h"
#include "Game/SquadRadio.h"
#include "Game/Status.h"
#include "Game/Watcher.h"

/* A guard on his rounds: he goes from point to point of his patrol (WatcherWay), and at each one does what its command says for as long
 * as it says. First the acts for these commands (WatcherActs.mFunc) and what chooses between them, then the steps of the patrol. What the
 * motions show is a guess where nothing says it. */

#define ALL_BONES 0xFFFFFFLL

enum {                              /* MotionLayer.mFlags */
    kMotionPlays = 1,
    kMotionEnds = 4
};

enum {                              /* WatcherActs.mTraits: kinds of guards that move in their own way */
    kTraitA = 0x8,
    kTraitC = 0x4000
};

enum {                              /* WatcherActs.mOrders and WatcherWay.xc00_ */
    kOrderNone = 0,
    kOrderTurn = 3,
    kOrderLook = 10,                /* takes out the binoculars, for the point's second place */
    kOrderGoggles = 11,             /* they go up */
    kOrderLookAround = 13,
    kOrderGo = 15,                  /* to WatcherActs.mGoTo */
    kOrderCount = 33,               /* from here on: how to go (WatcherActs.xf4e_), not what to do */
    kOrderNumber = 0xFFF,
    kOrderOnce = 0x1000,            /* the number is a motion of WatcherFiles.x14_, once */
    kOrderAgain = 0x2000,           /* the same again and again */
    kOrderFlag = 0x4000
};

enum {                              /* WatcherWay.xc08_: what the point is like */
    kPointAim1 = 1,                 /* looks at its second place, */
    kPointAim2 = 2,                 /* the same with another of the flags in x334_, */
    kPointAimThere = 4,             /* only when he is there, */
    kPointAimThere2 = 8,
    kPointGoTo = 0x20,              /* goes to the exact spot */
    kPointOnce = 0x40,
    kPointAgain = 0x80,
    kPointAim3 = 0x100,
    kPointAimThere3 = 0x200,
    kPointFlag = 0x400,
    kPointStands = 0x800,           /* with GameState.x13e_ 3 he only stands, */
    kPointSays = 0x1000,            /* or does this */
    kPointTalks = 0x4000
};

enum {                              /* WatcherWork.x30c_ */
    kStepCome = 0,
    kStepGo = 1,
    kStepStay = 2,
    kStepTurn = 6,
    kStepOnce = 7,
    kStepStayEnd = 8,
    kStepGoggles = 9,
    kStepExact = 10
};

enum {                              /* WatcherWay.xc02_: until what, if it isn't a time */
    kUntilMotion = -1,
    kUntilNever = -2,
    kUntilFlag = -3,                /* 8 in x328_ */
    kUntilSpeech = -4
};

/* What the commands of a point mean as orders. */
static s32 sOrders[32] = {0, 4, 5, 6, 10, 7, 8, 9, 13, 14, 16, 17, 18, 19, 21, 22, 23, 24, 2, 20, 33, 34, 41, 25, 27, 42, 29, 30, 31, 32, 43, 35};

/* He slows down to a stop and turns to xf54_. */
static void StopAndTurn(WatcherActs* acts, s32 time) {
    Control* control = acts->mControl;
    f32 speed;

    fn_7F115CE4(acts, 3);
    if (acts->mCheck(acts)) {
        acts->mControl->mTurn.z = 0;
        return;
    }
    if (acts->mWantedYaw < 0) {
        WatcherDo(acts, fn_7F1263C4);
        acts->mControl->mTurn.z = 0;
        return;
    }
    if (acts->mOrders != kOrderTurn) {
        if (!acts->mObey(acts)) {
            WatcherDo(acts, fn_7F1263C4);
            control->mTurn.y = acts->mWantedYaw;
            acts->mControl->mTurn.z = 0;
        }
        return;
    }
    if (time == 0) {
        fn_7F125F38(acts, 0, fn_7F126204(acts), 0, ALL_BONES, 60, 2);
        acts->mControl->x30_ = 15;
    }
    speed = 50.0f - 8.0f * time;
    if (speed < 5.0f) {
        speed = 5.0f;
    }
    control->mTurn.y = acts->xf54_;
    acts->mBody->mFlags |= 1;
    control->mStep.x = speed * fn_7F174330(acts->mWantedYaw);
    control->mStep.z = speed * fn_7F17438C(acts->mWantedYaw);
    fn_7F12A96C(acts->mControl);
    acts->mControl->mTurn.z /= 2;
    acts->mControl->mTurn.z = 0;
}

static Angles sGlassTurn = {0, 0, 0, 0};
static Vec4 sGlassPlace = {0.0f, 0.0f, 0.0f, 0.0f};

/* He takes out his binoculars ("sougan") and looks through them. */
static void LookFar(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 1);
    if (time == 0) {
        fn_7F125F38(acts, 0, 6, 0, ALL_BONES, 40, 3);
        acts->x1190_ = NULL;
    }
    if (acts->mCheck(acts)) {
        if (acts->x1190_ != NULL) {
            fn_7F173AF0(&acts->x1190_);
        }
        return;
    }
    if (acts->mOrders != acts->xfd8_) {
        if (acts->x1190_ != NULL) {
            fn_7F173AF0(&acts->x1190_);
        }
        if (!acts->mObey(acts)) {
            WatcherDo(acts, fn_7F1263C4);
        }
        return;
    }
    if (acts->mMotion == 6) {
        if (time == 18) {
            ActorLink(acts->mActor, acts->x1190_ = NewHungModel(acts->mBody, 10, &sGlassPlace, &sGlassTurn, NameHash("sougan")));
        }
        if (acts->mBody->mMotion->mLayers->mFlags & kMotionPlays) {
            fn_7F125F38(acts, 0, 7, 0, ALL_BONES, 40, 3);
            acts->mMotion = 7;
        }
    } else {
        fn_7F115CE4(acts, 0x200000000LL);
    }
    if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    }
}

/* Has mMotion once. */
static void fn_7F1642F0(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 0x1001);
    if (time == 0) {
        fn_7F125F38(acts, 0, acts->mMotion, 0, ALL_BONES, 40, 3);
    }
    if (acts->mCheck(acts)) {
        return;
    }
    if (acts->mOrders != acts->xfd8_ && acts->mObey(acts)) {
        return;
    }
    switch (acts->mOrders) {
    case 4:
        break;
    case 5:
        if (time > 0 && time < 408) {
            fn_7F115CE4(acts, 0x80000);
        }
        break;
    }
    if (acts->mBody->mMotion->mLayers->mFlags & kMotionEnds) {
        acts->xf4c_ = 1;
        fn_7F11599C(acts, fn_7F1263C4);
    } else if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    }
}

/* He stands and looks around: ahead, to one side, to the other. */
static void LookAround(WatcherActs* acts, s32 time) {
    s32 frame;

    acts->mBody->mFlags |= 1;
    acts->mControl->mStep = lbl_7F493220;
    fn_7F115CE4(acts, 1);
    if (time == 0) {
        fn_7F125F38(acts, 0, acts->mMotion, 0, ALL_BONES, 40, 3);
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
    frame = time % 270;
    if (frame == 0) {
        acts->mAimYaw = acts->mControl->mTurn.y;
    } else if (frame == 90) {
        acts->mAimYaw = acts->mControl->mTurn.y + 0x200;
    } else if (frame == 180) {
        acts->mAimYaw = acts->mControl->mTurn.y - 0x200;
    }
    if (frame == 269) {
        acts->xf4c_ = 1;
    }
}

static void fn_7F164588(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 1);
    if (time == 0) {
        fn_7F125F38(acts, 0, acts->mMotion, 0, ALL_BONES, 40, 3);
    }
    if (time > 20 && time < 249) {
        fn_7F115CE4(acts, 0x80000);
    }
    if (acts->mCheck(acts)) {
        return;
    }
    if (acts->mOrders != acts->xfd8_ && acts->mObey(acts)) {
        return;
    }
    if (acts->mBody->mMotion->mLayers->mFlags & kMotionEnds) {
        acts->xf4c_ = 1;
        fn_7F11599C(acts, fn_7F1263C4);
    } else if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    }
}

/* The motions of another file with one flag more: once, */
static void fn_7F164698(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 0x20000000000000LL);
    fn_7F127434(acts, time);
}

/* and again and again. */
static void fn_7F1646DC(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 0x20000000000000LL);
    fn_7F127290(acts, time);
}

static void fn_7F164830(WatcherActs* acts, s32 time);

/* He gets ready to speak by radio, */
static void fn_7F164720(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 0x100000000001001LL);
    if (time == 0) {
        fn_7F125F38(acts, 0, acts->mMotion, 0, ALL_BONES, 40, 3);
    }
    if (acts->mCheck(acts)) {
        return;
    }
    if (acts->mOrders != acts->xfd8_ && acts->mObey(acts)) {
        return;
    }
    if (time > 0 && time < 408) {
        fn_7F115CE4(acts, 0x80000);
    }
    if (acts->mBody->mMotion->mLayers->mFlags & kMotionEnds) {
        acts->xf4c_ = 3;
        fn_7F11599C(acts, fn_7F164830);
    } else if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    }
}

/* speaks, */
static void fn_7F164830(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 0x100000000001001LL);
    fn_7F115CE4(acts, 0x80000);
    if (time == 0) {
        fn_7F125F38(acts, 0, 234, 0, ALL_BONES, 40, 3);
        acts->mFace->xd0_ = 1;
    }
    if (acts->mCheck(acts)) {
        acts->mFace->xd0_ = 0;
        return;
    }
    if (acts->mOrders != acts->xfd8_) {
        if (!acts->mObey(acts)) {
            fn_7F11599C(acts, fn_7F1263C4);
            acts->mFace->xd0_ = 0;
        } else {
            acts->mFace->xd0_ = 4;
        }
        return;
    }
    if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    }
}

/* and is done with it. */
static void fn_7F164948(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 0x100000000001001LL);
    if (time == 0) {
        fn_7F125F38(acts, 0, acts->mMotion, 0, ALL_BONES, 40, 3);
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
    if (time < 100) {
        fn_7F115CE4(acts, 0x80000);
    }
    if (acts->mBody->mMotion->mLayers->mFlags & kMotionEnds) {
        acts->xf4c_ = 1;
        fn_7F11599C(acts, fn_7F1263C4);
    } else if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    }
}

/* His box has another size meanwhile, and the motion stands still for two seconds. */
static void fn_7F164A64(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 1);
    if (time == 0) {
        fn_7F125F38(acts, 0, acts->mMotion, 0, ALL_BONES, 40, 3);
        fn_7F12AB7C(&acts->mTarget, 9);
    }
    if (acts->mCheck(acts)) {
        fn_7F12AB7C(&acts->mTarget, 0);
        return;
    }
    if (acts->mOrders != acts->xfd8_ && acts->mObey(acts)) {
        fn_7F12AB7C(&acts->mTarget, 0);
        return;
    }
    if (time > 30) {
        fn_7F115CE4(acts, 0x10000000000000LL);
    }
    if (time == 32) {
        fn_7F110BF4(acts->mBody->mMotion, 0.0f);
    }
    if (time == 152) {
        fn_7F110BF4(acts->mBody->mMotion, 5.0f);
    }
    if (acts->mBody->mMotion->mLayers->mFlags & kMotionEnds) {
        acts->xf4c_ = 1;
        fn_7F11599C(acts, fn_7F1263C4);
        fn_7F12AB7C(&acts->mTarget, 0);
    } else if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    }
}

static void fn_7F164BE4(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 1);
    if (time == 0) {
        fn_7F125F38(acts, 0, acts->mMotion, 0, ALL_BONES, 40, 3);
    }
    if (acts->mCheck(acts)) {
        return;
    }
    if (time > 16 && time < 62) {
        fn_7F115CE4(acts, 0x400);
    }
    if (acts->mOrders != acts->xfd8_ && acts->mObey(acts)) {
        return;
    }
    if (acts->mBody->mMotion->mLayers->mFlags & kMotionEnds) {
        acts->xf4c_ = 1;
        fn_7F11599C(acts, fn_7F1263C4);
    } else if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    }
}

s32 fn_7F164CF4(WatcherActs* acts) {
    s32 orders = acts->mOrders;

    if (orders == kOrderNone) {
        return 0;
    }
    switch (orders) {
    case 2:
        fn_7F1159D8(acts, fn_7F127290, fn_7F1261DC(acts), orders);
        break;
    case 4:
        fn_7F1159D8(acts, fn_7F1642F0, 15, orders);
        break;
    case 5:
        fn_7F1159D8(acts, fn_7F1642F0, 16, orders);
        break;
    case 6:
        fn_7F1159D8(acts, fn_7F128FBC, acts->mTraits & kTraitC ? 367 : 17, orders);
        break;
    case 12:
        fn_7F1159D8(acts, fn_7F128FBC, 236, orders);
        break;
    case 7:
        fn_7F1159D8(acts, fn_7F127434, 279, orders);
        break;
    case 8:
        fn_7F1159D8(acts, fn_7F127434, 278, orders);
        break;
    case 9:
        fn_7F1159D8(acts, fn_7F127290, 235, orders);
        break;
    case 10:
        fn_7F1159D8(acts, LookFar, 6, orders);
        break;
    case 3:
        fn_7F125F38(acts, 0, fn_7F126204(acts), 0, ALL_BONES, 60, 2);
        fn_7F11599C(acts, StopAndTurn);
        break;
    case 11:
        fn_7F1159D8(acts, fn_7F127F18, 20, orders);
        break;
    case 14:
        fn_7F1159D8(acts, fn_7F1642F0, 280, orders);
        break;
    case 13:
        fn_7F1159D8(acts, LookAround, fn_7F126174(acts), orders);
        break;
    case 15:
        fn_7F1159D8(acts, fn_7F126D0C, fn_7F126204(acts), orders);
        break;
    case 16:
        fn_7F1159D8(acts, fn_7F127290, 282, orders);
        break;
    case 17:
        fn_7F1159D8(acts, fn_7F127290, 283, orders);
        break;
    case 18:
        fn_7F1159D8(acts, fn_7F1642F0, 284, orders);
        break;
    case 19:
        fn_7F1159D8(acts, fn_7F1642F0, 285, orders);
        break;
    case 20:
        fn_7F1159D8(acts, fn_7F1642F0, 286, orders);
        break;
    case 21:
        fn_7F1159D8(acts, fn_7F127290, 5, orders);
        break;
    case 22:
        fn_7F1159D8(acts, fn_7F128EBC, fn_7F126174(acts), orders);
        break;
    case 23:
        fn_7F1159D8(acts, fn_7F164588, 281, orders);
        break;
    case 24:
        fn_7F1159D8(acts, fn_7F1642F0, 106, orders);
        break;
    case 25:
        fn_7F1159D8(acts, fn_7F127518, 95, orders);
        break;
    case 26:
        acts->mMotion = 25;
        acts->xfd8_ = acts->mOrders;
        acts->mTime = 600;
        return 0;
    case 27:
        fn_7F1159D8(acts, fn_7F164720, 232, orders);
        break;
    case 28:
        fn_7F1159D8(acts, fn_7F164948, 233, orders);
        break;
    case 29:
        if (acts->mTraits & kTraitA) {
            fn_7F1159D8(acts, fn_7F164A64, 259, orders);
        } else if (acts->mTraits & kTraitC) {
            fn_7F1159D8(acts, fn_7F164A64, 360, orders);
        } else {
            fn_7F1159D8(acts, fn_7F164A64, 61, orders);
        }
        break;
    case 30:
        if (acts->mTraits & kTraitA) {
            fn_7F1159D8(acts, fn_7F164A64, 258, orders);
        } else if (acts->mTraits & kTraitC) {
            fn_7F1159D8(acts, fn_7F164A64, 359, orders);
        } else {
            fn_7F1159D8(acts, fn_7F164A64, 60, orders);
        }
        break;
    case 31:
        fn_7F1159D8(acts, fn_7F164BE4, 73, orders);
        break;
    case 32:
        fn_7F1159D8(acts, fn_7F164BE4, 72, orders);
        break;
    }
    if (acts->mOrders & kOrderOnce) {
        s32 number = acts->mOrders & kOrderNumber;

        if (acts->mOrders & kOrderFlag) {
            fn_7F115A0C(acts, fn_7F164698, number, acts->mOrders, acts->mFiles->x14_);
        } else {
            fn_7F115A0C(acts, fn_7F127434, number, acts->mOrders, acts->mFiles->x14_);
        }
    } else if (acts->mOrders & kOrderAgain) {
        s32 number = acts->mOrders & kOrderNumber;

        if (acts->mOrders & kOrderFlag) {
            fn_7F115A0C(acts, fn_7F1646DC, number, acts->mOrders, acts->mFiles->x14_);
        } else {
            fn_7F115A0C(acts, fn_7F127290, number, acts->mOrders, acts->mFiles->x14_);
        }
    }
    return 1;
}

static void fn_7F1651B8(WatcherWork* work) {
    work->x334_ |= 0x800;
}

void fn_7F1651C8(WatcherWork* work) {
    fn_7F16E8F8(work->mWay->mPatrol, work->mWay->mNow, work);
    fn_7F129438(work, &work->mControl->mPosition, work->mControl->mMap);
}

/* Order 25: he speaks (a guess): ten seconds, or as long as what he says and 99 frames, for which he has order 26. */
static void fn_7F165218(WatcherWork* work) {
    work->x320_ |= 0x1000;
    if (work->x314_ == 0) {
        work->mWay->xc02_ = 600;
        if ((work->mFace.xac_ & 0x10000) || (gGameStatus & 0x10)) {
            work->mNoticed |= 0x8000000;
        }
    }
    if (work->mActs->xf4c_ == 3) {
        work->mWay->xc02_ = fn_7F16D570(work->mWay->mPatrol, work->mWay->mNow, 0x4020000, work);
        work->mWay->xc02_ += 99;
    }
    if (work->mWay->xc02_ == 99) {
        work->mWay->xc00_ = 26;
    }
}

/* Order 27 ends with 28 in its last 100 frames. */
static void fn_7F1652E8(WatcherWork* work) {
    if (work->mWay->xc02_ >= 0 && work->mWay->xc02_ < 100) {
        work->mActs->mOrders = 28;
    }
}

/* The point's command as his orders. */
static void ObeyPoint(WatcherWork* work) {
    work->mActs->mOrders = work->mWay->xc00_;
    if ((work->mActs->mOrders & kOrderNumber) >= kOrderCount) {
        work->mActs->mOrders = kOrderNone;
    }
    switch (work->mActs->mOrders) {
    case 13:
        fn_7F1651B8(work);
        break;
    case 25:
        fn_7F165218(work);
        break;
    case 27:
        fn_7F1652E8(work);
        break;
    }
}

/* 1: he has stayed there long enough. */
static s32 StayIsOver(WatcherWork* work) {
    if (work->mWay->xc02_ == 0) {
        return 1;
    }
    if (work->mWay->xc02_ == kUntilFlag && (work->x328_ & 8)) {
        return 1;
    }
    return 0;
}

/* Some points have something to say. */
static void fn_7F1653D4(WatcherWork* work) {
    s32 frames;

    if (work->x314_ == 0 && (work->mWay->xc08_ & kPointTalks)) {
        frames = fn_7F16D570(work->mWay->mPatrol, work->mWay->mNow, 0x4060000, work);
        if (work->mWay->xc02_ == kUntilSpeech) {
            work->mWay->xc02_ = frames;
        }
    }
}

s32 fn_7F165444(WatcherWork* work) {
    if (work->mWay->mPatrolBefore == work->mWay->mPatrol) {
        return 0;
    }
    fn_7F129704(work, work->mWay->mPatrolBefore);
    if (work->mWay->xc12_ < 0) {
        fn_7F12D940(work->mWay, (s32)work->mState, &work->mGoal, &work->mControl->mPosition);
    } else {
        work->mWay->mNow = work->mWay->xc12_;
        fn_7F12D7D4(work->mWay, &work->mGoal);
    }
    work->x304_ = 0;
    work->x308_ = 0;
    work->x30c_ = 0;
    work->x314_ = 0;
    return 1;
}

/* The same, but he goes on with the step he is at. */
static s32 fn_7F1654D8(WatcherWork* work) {
    if (work->mWay->mPatrolBefore == work->mWay->mPatrol) {
        return 0;
    }
    fn_7F129704(work, work->mWay->mPatrolBefore);
    if (work->mWay->xc12_ < 0) {
        fn_7F12D940(work->mWay, (s32)work->mState, &work->mGoal, &work->mControl->mPosition);
    } else {
        work->mWay->mNow = work->mWay->xc12_;
        fn_7F12D7D4(work->mWay, &work->mGoal);
    }
    return 1;
}

void fn_7F165558(WatcherWork* work) {
    WatcherWay* way = work->mWay;

    way->xc02_ = way->x980_[way->mNow];
    way->xc04_ = way->mYaws[way->mNow];
    way->xc06_ = way->xa80_[way->mNow];
    way->xc08_ = way->xb00_[way->mNow];
    if (way->xc08_ & kPointOnce) {
        if (way->mCount == 1) {
            way->xc00_ = way->mCommands[way->mNow] | kOrderAgain;
        } else {
            way->xc00_ = way->mCommands[way->mNow] | kOrderOnce;
        }
        if (way->xc08_ & kPointFlag) {
            way->xc00_ |= kOrderFlag;
        }
    } else if (way->xc08_ & kPointAgain) {
        way->xc00_ = way->mCommands[way->mNow] | kOrderAgain;
        if (way->xc08_ & kPointFlag) {
            way->xc00_ |= kOrderFlag;
        }
    } else {
        way->xc00_ = sOrders[way->mCommands[way->mNow]];
    }
    if ((work->x32c_ & 0x40) && gState->x13e_ != 3) {
        if (way->xc00_ == 0) {
            way->xc00_ = 9;
        } else if (way->xc00_ == 3) {
            way->xc00_ = 12;
        }
    }
    if (gState->x13e_ == 3) {
        if (way->xc08_ & kPointStands) {
            way->xc00_ = 2;
            way->xc08_ &= ~kPointOnce;
            way->xc08_ &= ~kPointAgain;
            way->xc08_ &= ~kPointFlag;
            if (way->xc02_ == kUntilMotion) {
                way->xc02_ = 180;
            }
        }
        if (way->xc08_ & kPointSays) {
            way->xc00_ = 13;
            way->xc08_ &= ~kPointOnce;
            way->xc08_ &= ~kPointAgain;
            way->xc08_ &= ~kPointFlag;
            if (way->xc02_ == kUntilMotion) {
                way->xc02_ = 180;
            }
        }
        if (way->xc00_ == 4 || way->xc00_ == 5 || way->xc00_ == 6) {
            way->xc00_ = 13;
            if (way->xc02_ == kUntilMotion) {
                way->xc02_ = 180;
            }
        }
    }
}

s32 fn_7F1657CC(WatcherWork* work) {
    WatcherWay* way = work->mWay;

    if (way->xc00_ == kOrderLook) {
        work->mActs->mAimAt = way->mPoints2[way->mNow];
    }
    if (way->xc02_ == kUntilMotion || (work->mWay->xc08_ & kPointOnce)) {
        return kStepOnce;
    }
    if (way->xc02_ == kUntilNever) {
        return kStepStayEnd;
    }
    return kStepStay;
}

/* To the zone where his way begins. */
static void ComeToWay(WatcherWork* work) {
    s32 gait;

    if (fn_7F12D1BC(work->mState, &work->mGoal, work->mControl, work->x314_)) {
        if ((work->x32c_ & 0x20) && work->mActs->mFace->mGoggles == 2) {
            work->x30c_ = kStepGoggles;
        } else {
            work->x30c_ = kStepGo;
        }
        fn_7F12D7D4(work->mWay, &work->mGoal);
        fn_7F165558(work);
        gait = 0;
        if (work->x32c_ & 0x40) {
            gait = 10;
        }
        work->mActs->xf4e_ = gait;
        work->x314_ = 0;
    } else {
        work->mActs->mWantedYaw = work->mGoal.x10_;
        work->x314_++;
    }
}

/* His goggles go up first. */
static void GogglesUp(WatcherWork* work) {
    if (work->x314_ == 0) {
        work->mActs->mOrders = kOrderGoggles;
    }
    if (work->mActs->xf4c_ != 0) {
        work->x30c_ = kStepGo;
        work->x314_ = 0;
    } else {
        work->x314_++;
    }
}

/* The number of the point after this one. */
static s32 PointAfter(WatcherWay* way) {
    s32 next = way->mNow + 1;

    if (next >= way->mCount) {
        next = fn_7F170398() & 0x20000 ? way->mCount - 1 : 0;
    }
    return next;
}

/* How he goes to the next one, by the command of the last. */
static void SetGait(WatcherWork* work, s32 command) {
    s32 gait;

    if (command < kOrderCount) {
        if (work->mWay->xc08_ & (kPointAim2 | kPointAimThere2)) {
            work->mActs->xf4e_ = kGoesSlowly;
        } else if (gState->x13e_ == 3) {
            work->mActs->xf4e_ = kGoesAiming;
        } else {
            gait = 0;
            if (work->x32c_ & 0x40) {
                gait = 10;
            }
            work->mActs->xf4e_ = gait;
        }
        return;
    }
    switch (command) {
    case 33:
        work->mActs->xf4e_ = kGoesLeft;
        break;
    case 34:
        work->mActs->xf4e_ = kGoesRight;
        break;
    case 41:
        work->mActs->xf4e_ = kGoesRunning;
        break;
    case 35:
        work->mActs->xf4e_ = kGoesBack;
        break;
    case 42:
        work->mActs->xf4e_ = kGoesFast;
        break;
    case 43:
        work->mActs->xf4e_ = kGoesWalking;
        break;
    }
}

/* 1: there is nothing to do at this point. */
static s32 HasNoCommand(WatcherWork* work) {
    return work->mWay->xc00_ == 0;
}

/* Two statements: only inside braces. Where he looks: the bits of x334_ and a place. */
#define LOOK_AT(work, bits, at)   \
    (work)->x334_ |= (bits);      \
    (work)->mActs->mAimAt = (at)
#define SECOND(way) (way)->mPoints2[(way)->mNow]
#define FIRST(way) (way)->mPoints[(way)->mNow]

/* A place far above or below him: a meter higher. */
#define LOOK_HIGHER(work)                                                                         \
    height = (work)->mControl->mGround - (work)->mActs->mAimAt.y;                                 \
    if (height > 1500.0f || height < -1000.0f) {                                                  \
        (work)->x334_ |= 0x200;                                                                   \
        (work)->mActs->mAimAt.y += 1000.0f;                                                       \
    }

/* To the next point. Where there is nothing to do he goes straight on to the one after it. */
static void GoToPoint(WatcherWork* work) {
    f32 height;

    if (work->mWay->mCount > 1 && work->mWay->xc02_ == 0 && HasNoCommand(work)) {
        if (fn_7F12D2EC(&work->mGoal, &work->mControl->mPosition, 500) < 0) {
            fn_7F1651C8(work);
            fn_7F12D748(work->mWay, &work->mGoal);
            fn_7F165558(work);
            work->mActs->mWantedYaw = work->mControl->mTurn.y;
            work->mControl->x30_ = 30;
            if (work->mWay->xc08_ & kPointAim1) {
                LOOK_AT(work, 0x300, SECOND(work->mWay));
            } else if (work->mWay->xc08_ & kPointAim2) {
                LOOK_AT(work, 0x400, SECOND(work->mWay));
            } else if (work->mWay->xc08_ & kPointAim3) {
                LOOK_AT(work, 0x10200, SECOND(work->mWay));
            } else {
                work->x334_ |= 0x100;
                LOOK_HIGHER(work);
                work->mActs->mAimAt = FIRST(work->mWay);
            }
            SetGait(work, work->mWay->xc00_);
            work->x30c_ = kStepGo;
            work->x314_ = 0;
            return;
        }
        if (work->mWay->xc08_ & kPointAim1) {
            LOOK_AT(work, 0x300, SECOND(work->mWay));
        } else if (work->mWay->xc08_ & kPointAim2) {
            LOOK_AT(work, 0x400, SECOND(work->mWay));
        } else if (work->mWay->xc08_ & kPointAim3) {
            LOOK_AT(work, 0x10200, SECOND(work->mWay));
        } else {
            if (work->mGoal.x14_ < 800) {
                if (fn_7F165444(work)) {
                    return;
                }
                LOOK_AT(work, 0x100, work->mWay->mPoints[PointAfter(work->mWay)]);
            } else if (work->x314_ < 30) {
                LOOK_AT(work, 0x100, FIRST(work->mWay));
            } else {
                work->mActs->mAimAt = FIRST(work->mWay);
            }
            LOOK_HIGHER(work);
        }
    } else {
        if (fn_7F12D2EC(&work->mGoal, &work->mControl->mPosition, 450) < 0) {
            if (work->mWay->xc02_ == 0) {
                Vec4 next;
                s32 number;

                if (fn_7F165444(work)) {
                    return;
                }
                number = PointAfter(work->mWay);
                next = work->mWay->mPoints[number];
                work->mGoal.x12_ = fn_7F17427C(&work->mGoal.mAt, &next);
            } else {
                work->mGoal.x12_ = work->mWay->xc04_;
            }
            if (work->mControl->mPosition.x != work->mGoal.mAt.x || work->mControl->mPosition.z != work->mGoal.mAt.z) {
                work->mActs->mWantedYaw = fn_7F17427C(&work->mControl->mPosition, &work->mGoal.mAt);
            } else {
                work->mActs->mWantedYaw = work->mWay->xc04_;
            }
            work->mActs->xf54_ = work->mGoal.x12_;
            if (work->mWay->xc08_ & (kPointAim1 | kPointAimThere)) {
                LOOK_AT(work, 0x300, SECOND(work->mWay));
            } else if (work->mWay->xc08_ & (kPointAim2 | kPointAimThere2)) {
                LOOK_AT(work, 0x400, SECOND(work->mWay));
            } else if (work->mWay->xc08_ & (kPointAim3 | kPointAimThere3)) {
                LOOK_AT(work, 0x10200, SECOND(work->mWay));
            } else {
                work->x334_ |= 0x800;
                work->mActs->mAimYaw = work->mWay->xc04_;
            }
            if (work->mWay->xc08_ & kPointGoTo) {
                work->x30c_ = kStepExact;
            } else if (work->mActs->xf4e_ == kGoesLeft || work->mActs->xf4e_ == kGoesRight || work->mActs->xf4e_ == kGoesBack) {
                work->x30c_ = kStepTurn;
            } else {
                work->x30c_ = kStepTurn;
            }
            work->x314_ = 0;
            return;
        }
        if (work->mWay->xc08_ & kPointAim1) {
            LOOK_AT(work, 0x300, SECOND(work->mWay));
        } else if (work->mWay->xc08_ & kPointAim2) {
            LOOK_AT(work, 0x400, SECOND(work->mWay));
        } else if (work->mWay->xc08_ & kPointAim3) {
            LOOK_AT(work, 0x10200, SECOND(work->mWay));
        } else {
            if (work->x314_ < 30) {
                LOOK_AT(work, 0x100, FIRST(work->mWay));
            } else {
                work->mActs->mAimAt = FIRST(work->mWay);
            }
            LOOK_HIGHER(work);
        }
    }
    work->mActs->mWantedYaw = work->mGoal.x10_;
    work->x314_++;
}

/* He is there: slows down and turns to where he is to look. */
static void TurnAtPoint(WatcherWork* work) {
    s32 isDone = 0;

    if (!fn_7F17443C(&work->mControl->mPosition, &work->mGoal.mAt, 500)) {
        isDone = 1;
    }
    if (work->x314_ > 60) {
        isDone = 1;
    }
    if (work->x314_ > 10 && AngleBetween(work->mControl->mRotation.y, work->mGoal.x12_) < 0x40) {
        isDone = 1;
    }
    if (fn_7F12D2EC(&work->mGoal, &work->mControl->mPosition, 50) < 0) {
        isDone = 1;
    }
    if (isDone) {
        fn_7F1651C8(work);
        work->mActs->mWantedYaw = work->mWay->xc04_;
        work->x30c_ = fn_7F1657CC(work);
        work->x314_ = 0;
        return;
    }
    work->mActs->mOrders = kOrderTurn;
    if (work->mWay->xc08_ & (kPointAim1 | kPointAimThere)) {
        LOOK_AT(work, 0x300, SECOND(work->mWay));
    } else if (work->mWay->xc08_ & (kPointAim2 | kPointAimThere2)) {
        LOOK_AT(work, 0x400, SECOND(work->mWay));
    } else if (work->mWay->xc08_ & (kPointAim3 | kPointAimThere3)) {
        LOOK_AT(work, 0x10200, SECOND(work->mWay));
    } else {
        work->x334_ |= 0x800;
        work->mActs->mAimYaw = work->mWay->xc04_;
    }
    work->mActs->mWantedYaw = work->mGoal.x10_;
    work->mActs->xf54_ = work->mGoal.x12_;
    work->x314_++;
}

/* He goes to the exact spot. */
static void GoToSpot(WatcherWork* work) {
    if (work->x314_ == 0) {
        work->mActs->mGoTo = work->mGoal.mAt;
    }
    work->mActs->mOrders = kOrderGo;
    if (work->mActs->xf4c_ != 0) {
        fn_7F1651C8(work);
        work->x30c_ = fn_7F1657CC(work);
        work->x314_ = 0;
        return;
    }
    if (work->mWay->xc08_ & (kPointAim1 | kPointAimThere)) {
        LOOK_AT(work, 0x300, SECOND(work->mWay));
    } else if (work->mWay->xc08_ & (kPointAim2 | kPointAimThere2)) {
        LOOK_AT(work, 0x400, SECOND(work->mWay));
    } else if (work->mWay->xc08_ & (kPointAim3 | kPointAimThere3)) {
        LOOK_AT(work, 0x10200, SECOND(work->mWay));
    } else {
        work->x334_ |= 0x800;
        work->mActs->mAimYaw = work->mWay->xc04_;
    }
    work->mActs->mWantedYaw = work->mWay->xc04_;
    work->x314_++;
}

/* He stays at the point for its time, then sets off to the next one, or begins with that at once if he is there already. */
static void StayForTime(WatcherWork* work) {
    WatcherWay* way;
    s32 orders;

    orders = work->mActs->mOrders;
    way = work->mWay;
    work->x320_ |= 2;
    if (work->mWay->xc02_ < 0) {
        if ((work->mActs->mBody->mMotion->mLayers->mFlags & kMotionEnds) && fn_7F165444(work)) {
            return;
        }
        if (work->mWay->xc00_ == 22 && fn_7F165444(work)) {
            return;
        }
    }
    if (StayIsOver(work)) {
        if (fn_7F1654D8(work)) {
            if (!fn_7F12D3A0(&work->mControl->mPosition, &work->mGoal.mAt, 450)) {
                work->x30c_ = kStepCome;
                work->x314_ = 0;
                return;
            }
            if (work->mWay->mCount == 1) {
                fn_7F165558(work);
                work->x30c_ = fn_7F1657CC(work);
            }
        }
        if (way->mCount > 1) {
            fn_7F12D748(way, &work->mGoal);
            fn_7F165558(work);
            if (fn_7F12D2EC(&work->mGoal, &work->mControl->mPosition, 450) < 0) {
                work->x30c_ = fn_7F1657CC(work);
                if (work->mControl->mTurn.y != way->xc04_) {
                    work->mActs->mWantedYaw = way->xc04_;
                    work->mGoal.x12_ = way->xc04_;
                    work->x30c_ = kStepGo;
                }
                if (way->xc00_ == kOrderLook) {
                    work->mActs->mOrders = way->xc00_;
                    work->x334_ |= 0x2400;
                    work->x314_ = 0;
                    if (work->x30c_ != kStepGo && work->x30c_ != kStepTurn) {
                        fn_7F1651C8(work);
                    }
                    return;
                }
            } else {
                work->x30c_ = kStepGo;
            }
        }
        if (work->mWay->xc00_ == 22) {
            work->mActs->mOrders = work->mWay->xc00_;
        }
        if (orders == 25 && work->mWay->xc00_ != 25) {
            work->mActs->mOrders = 2;
        }
        if (way->xc08_ & (kPointAim1 | kPointAimThere)) {
            LOOK_AT(work, 0x300, SECOND(way));
        } else if ((way->xc08_ & (kPointAim2 | kPointAimThere2)) || way->xc00_ == kOrderLook) {
            LOOK_AT(work, 0x400, SECOND(way));
            work->x314_ = 0;
            if (work->x30c_ != kStepGo && work->x30c_ != kStepTurn) {
                fn_7F1651C8(work);
            }
            return;
        } else if (work->mWay->xc08_ & (kPointAim3 | kPointAimThere3)) {
            LOOK_AT(work, 0x10200, SECOND(work->mWay));
        } else {
            work->x334_ |= 0x800;
            work->mActs->mAimYaw = way->xc04_;
        }
        work->x314_ = 0;
        SetGait(work, work->mWay->xc00_);
        if (work->x30c_ != kStepGo && work->x30c_ != kStepTurn) {
            fn_7F1651C8(work);
        }
        return;
    }
    if (way->xc00_ == kOrderLook) {
        work->x334_ |= 0x2400;
    } else if (way->xc08_ & (kPointAim1 | kPointAimThere)) {
        LOOK_AT(work, 0x300, SECOND(way));
    } else if (work->mWay->xc08_ & (kPointAim3 | kPointAimThere3)) {
        LOOK_AT(work, 0x10200, SECOND(way));
    } else if (way->xc08_ & (kPointAim2 | kPointAimThere2)) {
        LOOK_AT(work, 0x400, SECOND(way));
    }
    fn_7F1653D4(work);
    ObeyPoint(work);
    if (way->xc02_ > 0) {
        way->xc02_--;
    }
    work->x314_++;
}

/* The same where he stays until his act is over. */
static void StayForMotion(WatcherWork* work) {
    WatcherWay* way = work->mWay;
    s32 yaw;

    work->x320_ |= 2;
    if ((way->xc08_ & kPointOnce) && way->mCount == 1 && (work->mActs->mBody->mMotion->mLayers->mFlags & kMotionEnds) &&
        fn_7F165444(work)) {
        return;
    }
    if (work->mActs->xf4c_ == 1) {
        if (fn_7F1654D8(work)) {
            if (!fn_7F12D3A0(&work->mControl->mPosition, &work->mGoal.mAt, 450)) {
                work->x30c_ = kStepCome;
                work->x314_ = 0;
                return;
            }
            if (work->mWay->mCount == 1) {
                fn_7F165558(work);
                work->x30c_ = fn_7F1657CC(work);
            }
        }
        if (work->mWay->mCount > 1) {
            fn_7F12D748(work->mWay, &work->mGoal);
            fn_7F165558(work);
            if (fn_7F12D2EC(&work->mGoal, &work->mControl->mPosition, 450) < 0) {
                fn_7F165558(work);
                work->x30c_ = fn_7F1657CC(work);
                if (work->mActs->mBody->mMotion->mLayers->mData->mFlags & 8) {
                    yaw = fn_7F173D6C(&work->mActs->mBody->mObject->mParts[0].mMatrix);
                } else {
                    yaw = work->mControl->mTurn.y;
                }
                if (yaw != work->mWay->xc04_) {
                    work->mActs->mWantedYaw = work->mWay->xc04_;
                    work->mGoal.x12_ = work->mWay->xc04_;
                    work->mActs->xf54_ = EaseAngleBy4(work->mControl->mTurn.y, work->mGoal.x12_) & 0xFFF;
                    work->x30c_ = kStepTurn;
                }
            } else {
                work->x30c_ = kStepGo;
            }
            if (work->mWay->xc08_ & (kPointAim1 | kPointAimThere)) {
                LOOK_AT(work, 0x300, SECOND(work->mWay));
            } else if (work->mWay->xc08_ & (kPointAim2 | kPointAimThere2)) {
                LOOK_AT(work, 0x400, SECOND(work->mWay));
            } else if (work->mWay->xc08_ & (kPointAim3 | kPointAimThere3)) {
                LOOK_AT(work, 0x10200, SECOND(work->mWay));
            } else {
                work->x334_ |= 0x800;
                work->mActs->mAimYaw = work->mWay->xc04_;
            }
        }
        work->x314_ = 0;
        SetGait(work, work->mWay->xc00_);
        if (work->x30c_ != kStepGo && work->x30c_ != kStepTurn) {
            fn_7F1651C8(work);
        }
        return;
    }
    if (way->xc00_ == kOrderLook) {
        work->x334_ |= 0x2400;
    } else if (way->xc08_ & (kPointAim1 | kPointAimThere)) {
        LOOK_AT(work, 0x300, SECOND(way));
    } else if (work->mWay->xc08_ & (kPointAim3 | kPointAimThere3)) {
        LOOK_AT(work, 0x10200, SECOND(work->mWay));
    } else if (way->xc08_ & (kPointAim2 | kPointAimThere2)) {
        LOOK_AT(work, 0x400, SECOND(way));
    }
    fn_7F1653D4(work);
    ObeyPoint(work);
    work->mWay->xc02_--;
    work->x314_++;
}

void fn_7F16709C(WatcherWork* work) {
    switch (work->x30c_) {
    case kStepCome:
        work->x320_ |= 0x200;
        ComeToWay(work);
        break;
    case kStepGoggles:
        GogglesUp(work);
        break;
    case kStepGo:
        work->x320_ |= 0x400;
        GoToPoint(work);
        break;
    case kStepTurn:
        work->x320_ |= 0x400;
        TurnAtPoint(work);
        break;
    case kStepExact:
        work->x320_ |= 0x400;
        GoToSpot(work);
        break;
    case kStepStay:
        work->x320_ |= 0x800;
        StayForTime(work);
        break;
    case kStepOnce:
        work->x320_ |= 0x800;
        StayForMotion(work);
        break;
    case kStepStayEnd:
        work->x320_ |= 0x800;
        StayForTime(work);
        break;
    }
}
