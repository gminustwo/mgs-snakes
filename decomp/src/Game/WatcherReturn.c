#include "Game/Watcher.h"

#include "Engine/Transform.h"
#include "Game/Body.h"
#include "Game/MapBoxes.h"

/* A guard who was out of action is well again, somewhere else, and says so in WatcherWork.mNoticed (a guess). */

static void PutBack(WatcherWork* work) {
    Vec4 at;
    s32 map;

    if (work->x314_ == 0) {
        fn_7F12AF70(work);
        fn_7F16F9A4(&at, &map, work->x3cc_, 0);
        fn_7F10574C(work->mControl->mMap, (BoxWatch*)(work->mControl + 1));
        fn_7F024198(work->mControl, &at, map);
        TransformMake(&work->mControl->mPosition, &work->mControl->mRotation);
        fn_7F0429C4(work->mActs->mBody);
        work->mActs->mOrders = 1;
        work->x30c_ = 1;
        work->x314_ = 0;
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

void fn_7F16A600(WatcherWork* work) {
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

void fn_7F16A68C(WatcherWork* work) {
    work->x254_ = 0;
    work->mActs->mObey = Obey;
    work->mActs->mWantedYaw = -1;
    work->mActs->mOrders = 0;
    work->mActs->xfd8_ = -1;
    work->x304_ = 5;
    work->x308_ = 0;
    work->x30c_ = 0;
    work->x314_ = 0;
}
