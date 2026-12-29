#include "Game/Watcher.h"

#include "Game/Effects.h"
#include "Game/MapBoxes.h"
#include "Game/SquadMembers.h"
#include "Game/Storm.h"

/* WatcherReturn.c for the guards of Game/StormSquad.h: one who was out of action is well again, somewhere else, and says so in
 * WatcherWork.mNoticed (a guess). */

enum {                              /* WatcherWork.x330_ */
    kFlag2000 = 0x2000,
    kFlag4000 = 0x4000,
    kReturnsAlone = 0x40000         /* another way to find his place (a guess) */
};

static void PutBack(WatcherWork* work) {
    Vec4 at;
    s32 map;

    if (work->x314_ == 0) {
        s32 isNear;

        fn_7F12AF70(work);
        isNear = (work->x330_ & kFlag2000) != 0;
        if (!(work->x330_ & kReturnsAlone)) {
            fn_7F16F9A4(&at, &map, work->x3cc_, isNear);
        } else {
            fn_7F16FB9C(&at, &map, 1);
        }
        fn_7F10574C(work->mControl->mMap, (BoxWatch*)(work->mControl + 1));
        fn_7F024198(work->mControl, &at, map);
        work->mActs->mOrders = 1;
        work->x30c_ = 1;
        work->x314_ = 0;
        if (work->x330_ & kFlag2000) {
            work->x330_ |= kFlag4000;
            if (work->mActs != NULL && work->mActs->mScars != NULL) {
                fn_7F2D8754(work->mActs->mScars, 0.0f);
            }
        }
    } else {
        work->x314_++;
    }
}

static void Tell(WatcherWork* work) {
    if (work->x314_ == 0) {
        work->mNoticed |= 0x80000000;
    }
    work->x314_++;
}

static void RunSteps(WatcherWork* work) {
    switch (work->x30c_) {
    case 0:
        PutBack(work);
        break;
    case 1:
        Tell(work);
        break;
    }
}

void fn_7F376E18(WatcherWork* work) {
    switch (work->x308_) {
    case 0:
        RunSteps(work);
        break;
    }
}

/* WatcherActs.mObey for it. */
static s32 Obey(WatcherActs* acts) {
    switch (acts->mOrders) {
    case 1:
        fn_7F11599C(acts, fn_7F1263C4);
        acts->mTarget.mFlags |= 0x200;
        return 1;
    }
    return 0;
}

void fn_7F376EA4(WatcherWork* work) {
    work->x254_ = 0;
    work->mActs->mObey = Obey;
    work->mActs->xfd8_ = -1;
    work->mActs->mWantedYaw = -1;
    work->mActs->mOrders = 0;
    work->x304_ = 5;
    work->x308_ = 0;
    work->x30c_ = 0;
    work->x314_ = 0;
}
