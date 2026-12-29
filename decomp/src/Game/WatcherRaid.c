#include "Game/WatcherRaid.h"

#include "Game/Effects.h"
#include "Game/Ground.h"
#include "Game/GuardTools.h"
#include "Game/SquadMembers.h"
#include "Game/SquadRadio.h"
#include "Game/Status.h"

/* What a group of guards does together when it storms the place where Snake is (a guess): the step goes on when all of them have done theirs. */

enum {                              /* WatcherWork.mRaidStep */
    kWaits = 30000,
    kWaitsLast = 30200
};

s32 fn_7F14BA2C(void) {
    gWatcherRaid->mFlags |= kRaidEnds;
    fn_7F16E2F4(600);
    return 1;
}

static s32 AllAreAt(WatcherGroup* group, s32 step) {
    s32 i;

    for (i = 0; i < group->mCount; i++) {
        if (group->mMembers[i]->mRaidStep != step) {
            return 0;
        }
    }
    return 1;
}

/* The steps while it runs. */
static void StepTurns(WatcherRaid* raid) {
    if (raid->mGroup->xc_[kGroupLeast] >= kWaits) {
        raid->mGroup->xc_[kGroupLeast] = kWaits - 1;
        raid->mTime++;
    }
    if (raid->mTime > raid->mTurns) {
        raid->mStep = 0;
        raid->mTime = 0;
    }
}

static void StepLast(WatcherRaid* raid) {
    if (raid->mGroup->xc_[kGroupLeast] >= kWaitsLast) {
        fn_7F1735CC();
        raid->mStep = 6;
        raid->mTime = 0;
        fn_7F16F1B8(raid->mRoutes, -2, -2);
        fn_7F16F1B8(raid->mRoutes, -3, -3);
    } else {
        raid->mTime++;
    }
}

static void Step2(WatcherRaid* raid) {
    if (AllAreAt(raid->mGroup, 3)) {
        raid->mStep = 3;
        raid->mTime = 0;
    } else {
        raid->mTime++;
    }
}

static void Step3(WatcherRaid* raid) {
    if (AllAreAt(raid->mGroup, 5)) {
        raid->mStep = 4;
        raid->mTime = 0;
    } else {
        raid->mTime++;
    }
}

static void Step4(WatcherRaid* raid) {
    if (AllAreAt(raid->mGroup, 7)) {
        raid->mStep = 5;
        raid->mTime = 0;
    } else {
        raid->mTime++;
    }
}

static void Step5(WatcherRaid* raid) {
    if (AllAreAt(raid->mGroup, 9)) {
        raid->mStep = 6;
        raid->mTime = 0;
        fn_7F16F1B8(raid->mRoutes, -2, -2);
    } else {
        raid->mTime++;
    }
}

static void Step6(WatcherRaid* raid) {
    raid->mTime++;
}

/* And those when it is over. */
static void OverStep1(WatcherRaid* raid) {
    if (AllAreAt(raid->mGroup, 1)) {
        raid->mStep = 2;
        raid->mTime = 0;
    } else {
        raid->mTime++;
    }
}

static void OverStep2(WatcherRaid* raid) {
    raid->mTime++;
}

static void Run(WatcherRaid* raid) {
    switch (raid->mStep) {
    case 1:
        StepTurns(raid);
        break;
    case 0:
        StepLast(raid);
        break;
    case 2:
        Step2(raid);
        break;
    case 3:
        Step3(raid);
        break;
    case 4:
        Step4(raid);
        break;
    case 5:
        Step5(raid);
        break;
    case 6:
        Step6(raid);
        break;
    }
}

static void RunOver(WatcherRaid* raid) {
    switch (raid->mStep) {
    case 1:
        OverStep1(raid);
        break;
    case 2:
        OverStep2(raid);
        break;
    }
}

static void CheckEnd(WatcherRaid* raid) {
    if (raid->mFlags & kRaidEnds) {
        raid->mState = kRaidOver;
        raid->mStep = 1;
        raid->mTime = 0;
        raid->mTurns = 0;
        gGameStatus &= ~2;
        fn_7F22ED88();
        fn_7F16F1B8(raid->mRoutes, -2, -2);
    }
}

static s32 LeastStep(WatcherGroup* group) {
    s32 least = 1000000;
    s32 i;

    for (i = 0; i < group->mCount; i++) {
        if (least > group->mMembers[i]->mRaidStep) {
            least = group->mMembers[i]->mRaidStep;
        }
    }
    return least;
}

static void RunState(WatcherRaid* raid) {
    switch (raid->mState) {
    case kRaidRuns:
        Run(raid);
        CheckEnd(raid);
        break;
    case kRaidOver:
        RunOver(raid);
        break;
    }
}

/* Keeps what the first of them noticed until none does any more. */
static void KeepNoticed(WatcherRaid* raid) {
    WatcherGroup* group = raid->mGroup;
    s32 i;
    s32 any = 0;

    for (i = 0; i < group->mCount; i++) {
        if (group->mMembers[i]->x254_ & 0x10051) {
            if (raid->mNoticed == 0) {
                raid->mNoticedBy = i;
                raid->mNoticed = group->mMembers[i]->x254_;
                raid->mNoticedAt = group->mMembers[i]->mGoal.mAt;
                if (raid->mNoticed & 1) {
                    raid->mNoticedTimes++;
                }
            }
            any = 1;
        }
    }
    if (any == 0) {
        raid->mNoticed = 0;
    }
}

void WatcherRaidRun(WatcherRaid* raid) {
    raid->mGroup->xc_[kGroupState] = raid->mState;
    raid->mGroup->xc_[kGroupLeast] = LeastStep(raid->mGroup);
    KeepNoticed(raid);
    RunState(raid);
    raid->x30_ = 0;
}

static s32 AnyLacksFlags(WatcherGroup* group, s32 flags) {
    s32 i;

    for (i = 0; i < group->mCount; i++) {
        if (group->mMembers[i] != NULL && !(group->mMembers[i]->mActs->mFlags & flags)) {
            return 1;
        }
    }
    return 0;
}

void WatcherRaidInit(WatcherRaid* raid) {
    s32 routes;
    s32 i;
    WatcherGroup* group;

    gWatcherRaid = raid;
    raid->x08_ = 2;
    raid->mTime = 0;
    raid->mRoutes = -1;
    raid->mTurns = 0;
    fn_7F16F17C();
    raid->mFlags = 0;
    raid->mNoticed = 0;
    raid->x34_ = 0;
    raid->mNoticedTimes = 0;
    fn_7F16F1B8(-1, -1, -1);
    routes = fn_7F16CDD0(&fn_7F1701F4()->mWanted);
    if (routes >= 0 && AnyLacksFlags(raid->mGroup, 0x4000) && !(raid->mFlags & kRaidEnds)) {
        fn_7F16F1B8(routes, -1, -1);
        raid->mRoutes = routes;
        raid->mState = kRaidRuns;
        raid->mStep = 1;
        raid->mTurns = fn_7F16CED4(routes)->x24_;
        raid->mTime = 0;
        group = raid->mGroup;
        for (i = 0; i < group->mCount; i++) {
            group->mMembers[i]->mRaidStep = 0;
        }
        gGameStatus |= 2;
    } else {
        raid->mState = kRaidOver;
        raid->mStep = 1;
        raid->mTime = 0;
        raid->mTurns = 0;
    }
    raid->mGroup->xc_[kGroupRoutes] = raid->mRoutes;
    raid->mGroup->xc_[kGroupState] = raid->mState;
    raid->mGroup->xc_[kGroupLeast] = 0;
}
