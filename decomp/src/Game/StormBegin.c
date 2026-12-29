#include "Game/SquadCommand.h"
#include "Game/Storm.h"
#include "Game/StormTools.h"
#include "Game/StormWork.h"

/* How the guards of Game/StormSquad.h begin with what StormWork.c and StormThink.c do. */

/* He begins with it: he fights, unless there is something to do first. */
void fn_7F395C20(WatcherWork* work) {
    StormMember* storm = work->mStorm;

    if (work->mActs->mFlags & 0x100000000000LL) {
        fn_7F129BF4(work);
    }
    work->mActs->mObey = work->mActs->mTraits & 8 ? StormObeyLow : StormObey;
    work->mActs->xfd8_ = -1;
    work->mActs->mOrders = 0;
    work->mActs->mWantedYaw = -1;
    work->x304_ = 1;
    fn_7F38A9EC(work);
    if (work->mStormSquad->x219_ == 0) {
        work->x308_ = kStormGo;
        work->x30c_ = 0x33;
    }
    if (work->mActs->mFace->mGoggles == 1 && work->x30c_ != 0x33) {
        if (work->mActs->mTraits & 0x20) {
            if (work->x39c_[0xF] <= 1) {
                work->x30c_ = 0x3F;
            } else {
                work->mActs->mFace->mGoggles = 2;
            }
        } else {
            work->x30c_ = 0x3F;
        }
    }
    work->x314_ = 0;
    work->mActs->xf4e_ = kGoesFast;
    storm->x18_ = 0;
    storm->x2e_ = 0;
    storm->mFlags &= ~1;
    storm->x3a_ = 0;
    storm->x14_ = 0xFF;
    storm->x1c_ = 0xFF;
    storm->x54_ = 0;
    if (fn_7F16E37C() & 1) {
        fn_7F12D90C(work->mState, &work->mGoal, work->mSquad);
    } else if (fn_7F16E37C() & 2) {
        fn_7F12DB14(&work->x194_, &work->mGoal);
    } else {
        fn_7F37AE88(&work->mGoal, work->mSquad);
    }
    fn_7F38ECE8(work);
    work->mGunFlags &= ~2;
    if (work->mActs->xf0e_ != 0) {
        fn_7F38AAF4(work);
    }
    if (work->x330_ & 0x8000) {
        fn_7F38AC04(work);
    }
}

/* He comes to himself. */
void fn_7F395E14(WatcherWork* work) {
    StormMember* storm = work->mStorm;

    storm->x3a_ = 120;
    storm->x2e_ = 120;
    storm->x54_ = 0;
    if (work->mActs->xf0e_ != 0) {
        fn_7F38AAF4(work);
    } else {
        fn_7F38AEB8(work);
    }
}
