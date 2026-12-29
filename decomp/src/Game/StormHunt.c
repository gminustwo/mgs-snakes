#include "Game/Storm.h"

#include "Engine/GameState.h"
#include "Engine/Vector.h"
#include "Game/Effects.h"
#include "Game/Ground.h"
#include "Game/Map.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"
#include "Game/StormActs.h"
#include "Game/StormTools.h"
#include "Game/WatcherRaid.h"

/* What the guards of Game/StormSquad.h do while they don't fight: they go for the place where Snake was, one behind the other, and when
 * he isn't there they search the zones around it. As in WatcherPartner.c, what one notices (WatcherWork.mNoticed) begins one of the
 * states of other files; then he comes back to this. Most names are guesses. */

enum {                              /* bones, for a motion */
    kAllBones = 0xFFFFFF
};

enum {                              /* WatcherActs.mTraits: kinds of guards that move in their own way */
    kTraitA = 0x8,
    kTraitC = 0x4000
};

enum {                              /* WatcherActs.mOrders here */
    kOrderCall = 1,
    kOrderSign = 2,
    kOrderWait = 3,
    kOrderLook = 6,
    kOrderGo = 11
};

enum {                              /* WatcherWork.x308_, what he is about; 3 to 17: something he noticed */
    kStateHunt = 1,
    kStateSearch = 2,
    kStateDone = 6                  /* he raises the alarm, or the like */
};

enum {                              /* WatcherWork.x30c_, the step of it */
    kStepGo = 0,                    /* to where Snake is thought to be */
    kStepNear = 1,                  /* the last bit of the way */
    kStepWait = 2,
    kStepZone = 3,                  /* goes to a zone to search */
    kStepLook = 4,                  /* looks to both sides, then the search begins */
    kStepFirst = 6,                 /* the same before he searches */
    kStepSearch = 12,               /* looks into the zones around */
    kStepBehind = 13                /* waits, the one before him is too near */
};

enum { kSquadSearch = 0x8 };        /* StormSquad.mFlags */

enum { kNearOther = 2000 };         /* StormMember.x24_: so near to the one before him he doesn't go on */

#define STEP(work, step) ((work)->x30c_ = (step), (work)->x314_ = 0)
#define GO_ON(work, state, step) ((work)->x308_ = (state), (work)->x30c_ = (step), (work)->x314_ = 0)

/* The motion of his kind of guard, or another one, then stands. */
static void ActCall(WatcherActs* acts, s32 time) {
    if (time == 0) {
        fn_7F115B94(acts, 0, 0x73, 0, kAllBones, 40);
        fn_7F12A928(acts, 12, 0x8000);
    }
    if (acts->mOrders != acts->xfd8_) {
        if (acts->mObey(acts)) {
            return;
        }
    }
    if (acts->mBody->mMotion->mLayers->mFlags & 5) {
        acts->xf4c_ = 1;
    }
    if (acts->mBody->mMotion->mLayers->mFlags & 1) {
        fn_7F11599C(acts, fn_7F1263C4);
    }
}

static void ActSign(WatcherActs* acts, s32 time) {
    if (time == 0) {
        fn_7F115B94(acts, 0, fn_7F126314(acts), 0, kAllBones, 40);
        fn_7F12A928(acts, 12, 0x8000);
    }
    if (acts->mCheck(acts)) {
        return;
    }
    if (acts->mOrders != acts->xfd8_) {
        if (acts->mObey(acts)) {
            return;
        }
    }
    if (acts->mBody->mMotion->mLayers->mFlags & 5) {
        acts->xf4c_ = 1;
    }
    if (acts->mBody->mMotion->mLayers->mFlags & 1) {
        fn_7F11599C(acts, fn_7F1263C4);
        return;
    }
    if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    }
    acts->mControl->mStep = lbl_7F493220;
}

/* WatcherActs.mObey for all this. */
s32 fn_7F3770FC(WatcherActs* acts) {
    switch (acts->mOrders) {
    case kOrderCall:
        acts->mMotion = 0x73;
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, ActCall);
        return 1;
    case kOrderSign:
        acts->mMotion = fn_7F126314(acts);
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, ActSign);
        return 1;
    case kOrderWait:
        if (acts->mTraits & kTraitA) {
            acts->mMotion = 0xF0;
        } else if (acts->mTraits & kTraitC) {
            acts->mMotion = 0x169;
        } else {
            acts->mMotion = 0x5E;
        }
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, fn_7F127290);
        return 1;
    case kOrderLook:
        if (acts->mTraits & kTraitA) {
            acts->mMotion = 0xF9;
        } else if (acts->mTraits & kTraitC) {
            acts->mMotion = 0x166;
        } else {
            acts->mMotion = 0x61;
        }
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, fn_7F127434);
        return 1;
    case 7:
        if (acts->mTraits & kTraitC) {
            acts->mMotion = 0x167;
        } else {
            acts->mMotion = 0x62;
        }
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, fn_7F127434);
        return 1;
    case 8:
        if (acts->mTraits & kTraitC) {
            acts->mMotion = 0x168;
        } else {
            acts->mMotion = 0x63;
        }
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, fn_7F127434);
        return 1;
    case 9:
        acts->mMotion = 0x64;
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, fn_7F127434);
        return 1;
    case kOrderGo:
        if (acts->mTraits & kTraitC) {
            acts->mMotion = 0x15F;
        } else {
            acts->mMotion = 0x3E;
        }
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, fn_7F37B5FC);
        return 1;
    }
    return 0;
}

/* That zone in the map of the place, as a place. */
static s32 PlaceOfZone(s32 zone, s32 place) {
    s32 number = PlaceZone(zone);
    s32 result;

    result = number | number << 8 | PlaceMap(place) << 16;
    return result;
}

/* Does nobody else of his group search it? */
static s32 ZoneIsFree(WatcherWork* work, s32 zone) {
    s32 i;

    for (i = 0; i < kStormMembers; i++) {
        if (i != work->mNumber) {
            if (work->mStormSquad->x284_[work->x132_][i] == zone || zone == 0xFF) {
                return 0;
            }
        }
    }
    return 1;
}

static void TakeZone(WatcherWork* work, s32 zone);

/* Chooses one next to his, not Snake's if that is one of those with the flag 2. */
static void NextZone(WatcherWork* work) {
    MapZone* zone;
    s32 count;
    s32 i;

    work->mStormSquad->mFlags |= kSquadSearch;
    count = fn_7F12A548(work);
    if (count > 0) {
        zone = fn_7F1328C4(work->mControl->mPlace);
        for (i = 0; i < count; i++) {
            if (ZoneIsFree(work, zone->mSeenFrom[i])) {
                s32 place = PlaceOfZone(zone->mSeenFrom[i], work->mControl->mPlace);

                if (place != lbl_80580B20 || !fn_7F37A12C(place)) {
                    TakeZone(work, zone->mSeenFrom[i]);
                    fn_7F12DC24(&work->mGoal, PlaceZone(zone->mSeenFrom[i]), work->mControl->mMap);
                    GO_ON(work, kStateSearch, kStepZone);
                    return;
                }
            }
        }
    }
    GO_ON(work, kStateSearch, kStepFirst);
    work->mRaidStep = 1;
}

static void TakeZone(WatcherWork* work, s32 zone) {
    work->mStormSquad->x284_[work->x132_][work->mNumber] = zone;
}

static void SearchZone(WatcherWork* work) {
    s32 which;
    s32 zone;
    s32 time;

    work->mActs->mOrders = kOrderWait;
    if (work->x314_ % 240 == 0) {
        which = work->x314_ / 120;
        if (which < 0 || which >= 6) {
            which = 5;
        }
        zone = fn_7F12A774(work->mControl->mPlace & 0xFF, which, work->mControl->mMap);
        if (zone != 0xFF) {
            work->mActs->mAimYaw = fn_7F12A818(&work->mControl->mPosition, zone, work->mControl->mMap);
        }
    }
    if (work->x314_ % 240 < 120) {
        time = work->x314_ % 120;
        if (time > 0 && time < 60) {
            work->x334_ |= 0x800;
            work->mActs->mAimYaw = work->mControl->mTurn.y + 0x200;
        } else if (time > 60 && time < 120) {
            work->x334_ |= 0x800;
            work->mActs->mAimYaw = work->mControl->mTurn.y - 0x200;
        }
    }
    if (AngleBetween(work->mControl->mRotation.y, work->mActs->mAimYaw) > 0x400) {
        work->mActs->mWantedYaw = work->mActs->mAimYaw;
    }
    work->x334_ |= 0x800;
    work->x314_++;
}

static void GoToSnake(WatcherWork* work) {
    StormMember* storm = work->mStorm;
    s32 place;
    s32 way;

    if (storm->x24_ < kNearOther && storm->mOrder > 0) {
        work->mActs->xf4e_ = kGoesAiming;
    } else {
        work->mActs->xf4e_ = kGoesRunning;
    }
    if (storm->x24_ < kNearOther && storm->mOrder > 0) {
        work->mActs->mOrders = kOrderWait;
        GO_ON(work, kStateHunt, kStepBehind);
        return;
    }
    work->mActs->mOrders = kOrderGo;
    work->mActs->mHeldTime = 0;
    if ((work->x314_ & 0x3F) == 0 && work->mGoal.mPlace == lbl_80580B20 && fn_7F37A12C(work->mGoal.mPlace)) {
        place = fn_7F37A798(work->mGoal.mPlace, work->mControl->mPlace);
        fn_7F12DC24(&work->mGoal, PlaceZone(place), MapBit(PlaceMap(place)));
    }
    way = fn_7F12D240(work->mState, &work->mGoal, work->mControl, work->x314_);
    if (way == 1 && fn_7F379D3C(work)) {
        way = -2;
    }
    if (way == -2 || work->mStormSquad->mFlags & kSquadSearch) {
        fn_7F12DC24(&work->mGoal, PlaceZone(work->mControl->mPlace), work->mControl->mMap);
        work->mActs->mWantedYaw = work->mControl->mTurn.y;
        STEP(work, kStepNear);
        return;
    }
    if (way == -1) {
        work->mActs->mWantedYaw = work->mControl->mTurn.y;
        STEP(work, kStepNear);
        return;
    }
    if (storm->mWalk < storm->mOrder * 3000 + 500) {
        work->mActs->mWantedYaw = work->mControl->mTurn.y;
        GO_ON(work, kStateHunt, kStepLook);
        return;
    }
    work->mActs->mWantedYaw = work->mGoal.x10_;
    work->mActs->xf52_ = work->mGoal.x10_;
    work->x314_++;
}

static void GoNear(WatcherWork* work) {
    StormMember* storm = work->mStorm;

    fn_7F37979C(work);
    work->mActs->mOrders = kOrderGo;
    work->mActs->xf4e_ = kGoesAiming;
    work->mActs->mHeldTime = 0;
    if (fn_7F12D2EC(&work->mGoal, &work->mControl->mPosition, storm->mOrder * 1500 + 1000) < 0 ||
        work->mStormSquad->mFlags & kSquadSearch || gSnakeStatus & 0x20000000000000LL ||
        (storm->x24_ < kNearOther && storm->mOrder > 0)) {
        GO_ON(work, kStateHunt, kStepLook);
        return;
    }
    work->mActs->mWantedYaw = work->mGoal.x10_;
    work->mActs->xf52_ = work->mGoal.x10_;
    work->x314_++;
}

/* The second one looks round the corner (a guess); then they all search. */
static void LookAround(WatcherWork* work) {
    StormMember* storm = work->mStorm;
    s32 time;

    if (work->x314_ < 120) {
        work->mActs->mOrders = kOrderWait;
        time = work->x314_ % 120;
        if (time > 0 && time < 60) {
            work->x334_ |= 0x800;
            work->mActs->mAimYaw = work->mControl->mTurn.y + 0x200;
        } else if (time > 60 && time < 120) {
            work->x334_ |= 0x800;
            work->mActs->mAimYaw = work->mControl->mTurn.y - 0x200;
        }
    } else if (work->x314_ < 240) {
        work->mActs->mOrders = kOrderWait;
    } else {
        if (storm->mOrder != 1) {
            work->mActs->mOrders = kOrderWait;
        }
        if (storm->mOrder == 1) {
            work->mActs->mOrders = kOrderLook;
        }
        if (work->mActs->xf4c_ != 0 || work->mSquad->mTeams[work->x130_]->mGroups[work->x132_]->mCount <= 1 || work->x314_ > 420) {
            work->mStormSquad->mFlags |= kSquadSearch;
        }
        if (work->mStormSquad->mFlags & kSquadSearch) {
            NextZone(work);
            return;
        }
    }
    work->x314_++;
}

static void WaitBehind(WatcherWork* work) {
    StormMember* storm = work->mStorm;

    work->mActs->mOrders = kOrderWait;
    if ((storm->x24_ >= kNearOther || storm->mOrder <= 0) && work->x314_ > 60) {
        GO_ON(work, kStateHunt, kStepGo);
        return;
    }
    if (work->x314_ > 180 || work->mStormSquad->mFlags & kSquadSearch) {
        GO_ON(work, kStateHunt, kStepLook);
        return;
    }
    work->mActs->mWantedYaw = work->mGoal.x10_;
    work->x314_++;
}

static void WaitForRaid(WatcherWork* work) {
    work->mActs->mOrders = kOrderWait;
    if (work->x314_ > 150) {
        work->mRaidStep = 11;
        work->x25e_ = 0;
    }
    work->x314_++;
}

static void LookFirst(WatcherWork* work) {
    s32 time;

    work->mActs->mOrders = kOrderWait;
    time = work->x314_;
    if (time > 0 && time < 60) {
        work->x334_ |= 0x800;
        work->mActs->mAimYaw = work->mControl->mTurn.y + 0x200;
    } else if (time > 60 && time < 120) {
        work->x334_ |= 0x800;
        work->mActs->mAimYaw = work->mControl->mTurn.y - 0x200;
    }
    work->mRaidStep = 11;
    if (work->x314_ > 180) {
        work->x30c_ = kStepSearch;
        work->mRaidStep = 11;
        work->x25e_ = 0;
        work->x314_ = 0;
        return;
    }
    work->x314_++;
}

static void GoToZone(WatcherWork* work) {
    s32 way;

    work->mActs->mOrders = kOrderGo;
    work->mActs->mHeldTime = 0;
    way = fn_7F12A748(work);
    if (way <= 1) {
        work->x334_ |= 0x400;
        work->mActs->mAimAt = work->mGoal.mAt;
        if (way < 1) {
            work->mActs->mAimAt.y += 1000.0f;
        }
        work->mActs->xf4e_ = kGoesAiming;
    } else {
        work->mActs->xf4e_ = kGoesRunning;
    }
    if (fn_7F379C54(work)) {
        GO_ON(work, kStateSearch, kStepFirst);
        work->mRaidStep = 1;
        return;
    }
    if (fn_7F12D240(work->mState, &work->mGoal, work->mControl, work->x314_) < 0 || fn_7F379C54(work)) {
        GO_ON(work, kStateSearch, kStepFirst);
        work->mRaidStep = 1;
        return;
    }
    work->mActs->mWantedYaw = work->mGoal.x10_;
    work->mActs->xf52_ = work->mGoal.x10_;
    work->x314_++;
}

static void HuntSteps(WatcherWork* work) {
    switch (work->x30c_) {
    case kStepGo:
        GoToSnake(work);
        break;
    case kStepNear:
        GoNear(work);
        break;
    case kStepLook:
        LookAround(work);
        break;
    case kStepBehind:
        WaitBehind(work);
        break;
    }
}

static void SearchSteps(WatcherWork* work) {
    switch (work->x30c_) {
    case kStepWait:
        WaitForRaid(work);
        break;
    case kStepFirst:
        LookFirst(work);
        break;
    case kStepSearch:
        SearchZone(work);
        break;
    case kStepZone:
        GoToZone(work);
        break;
    }
}

static void DoneStep(WatcherWork* work) {
    fn_7F13D678(work);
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

/* What he does about what he noticed, as in WatcherPartner.c: the first ones that hold are overruled by later ones. This one is for the
 * hunt itself; those after it are for each of the other states and leave out what is less than that. */
static void Notice(WatcherWork* work) {
    if ((work->mNoticed & 0x40000) && work->x304_ != 2) {
        work->x308_ = 15;
        fn_7F135790(work);
    }
    if (work->mNoticed & 0x4200000) {
        work->x308_ = 4;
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
            work->x308_ = 14;
            fn_7F141894(work);
        }
    }
    if (work->mNoticed & 0x10000) {
        work->x308_ = 11;
        fn_7F14AA44(work);
    }
    if (work->mAlarm > 0 || (work->mNoticed & 0x6000)) {
        work->x308_ = 12;
        fn_7F147958(work);
    }
    if (work->mNoticed & 0x400000) {
        work->x308_ = 17;
        fn_7F16A398(work);
    }
    if (work->mNoticed & 0x80) {
        work->x308_ = 10;
        fn_7F13994C(work);
    }
    if (work->mNoticed & 0x40) {
        work->x308_ = 13;
        fn_7F13FB78(work);
    }
    if ((work->mNoticed & 0x10) && fn_7F16E38C(&gSnakePosition)) {
        work->x308_ = 9;
        fn_7F1383C8(work);
    }
    if (work->mNoticed & 0x20000) {
        work->x308_ = 9;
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
            work->x308_ = 16;
            fn_7F144464(work);
        }
    }
    NoticeAlarm(work);
}

static void Notice4(WatcherWork* work) {
    if (work->mNoticed & 0x1) {
        work->x308_ = 3;
        fn_7F146A0C(work);
    }
    if (work->mNoticed & 0x8000) {
        if (work->x304_ == 2) {
            fn_7F141994(work);
        } else {
            work->x308_ = 14;
            fn_7F141894(work);
        }
    }
    if (work->mNoticed & 0x10000) {
        work->x308_ = 11;
        fn_7F14AA44(work);
    }
    if (work->mAlarm > 0 || (work->mNoticed & 0x6000)) {
        work->x308_ = 12;
        fn_7F147958(work);
    }
    if (work->mNoticed & 0x400000) {
        work->x308_ = 17;
        fn_7F16A398(work);
    }
    if (work->mNoticed & 0x80) {
        work->x308_ = 10;
        fn_7F13994C(work);
    }
    if (work->mNoticed & 0x40) {
        work->x308_ = 13;
        fn_7F13FB78(work);
    }
    if ((work->mNoticed & 0x10) && fn_7F16E38C(&gSnakePosition)) {
        work->x308_ = 9;
        fn_7F1383C8(work);
    }
    if (work->mNoticed & 0x20000) {
        work->x308_ = 9;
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
            work->x308_ = 16;
            fn_7F144464(work);
        }
    }
    NoticeAlarm(work);
}

static void Notice3(WatcherWork* work) {
    if (work->mNoticed & 0x4200000) {
        work->x308_ = 4;
        fn_7F148690(work);
    }
    if (work->mNoticed & 0x8000) {
        work->x308_ = 14;
        fn_7F141894(work);
    }
    if (work->mNoticed & 0x10000) {
        work->x308_ = 11;
        fn_7F14AA44(work);
    }
    if (work->mAlarm > 0 || (work->mNoticed & 0x6000)) {
        work->x308_ = 12;
        fn_7F147958(work);
    }
    if (work->mNoticed & 0x400000) {
        work->x308_ = 17;
        fn_7F16A398(work);
    }
    if (work->mNoticed & 0x80) {
        work->x308_ = 10;
        fn_7F13994C(work);
    }
    if (work->mNoticed & 0x40) {
        work->x308_ = 13;
        fn_7F13FB78(work);
    }
    if ((work->mNoticed & 0x10) && fn_7F16E38C(&gSnakePosition)) {
        work->x308_ = 9;
        fn_7F1383C8(work);
    }
    if (work->mNoticed & 0x20000) {
        work->x308_ = 9;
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
            work->x308_ = 16;
            fn_7F144464(work);
        }
    }
    NoticeAlarm(work);
}

static void Notice11(WatcherWork* work) {
    if (work->mNoticed & 0x4200000) {
        fn_7F1298AC(work);
        work->x308_ = 4;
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
        work->x308_ = 12;
        fn_7F147958(work);
    }
    if (work->mNoticed & 0x400000) {
        fn_7F1298AC(work);
        work->x308_ = 17;
        fn_7F16A398(work);
    }
    if (work->mNoticed & 0x80) {
        fn_7F1298AC(work);
        work->x308_ = 10;
        fn_7F13994C(work);
    }
    if (work->mNoticed & 0x40) {
        fn_7F1298AC(work);
        work->x308_ = 13;
        fn_7F13FB78(work);
    }
    if ((work->mNoticed & 0x10) && fn_7F16E38C(&gSnakePosition)) {
        work->x308_ = 9;
        fn_7F1383C8(work);
    }
    if (work->mNoticed & 0x20000) {
        work->x308_ = 9;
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
            work->x308_ = 16;
            fn_7F144464(work);
        }
    }
    NoticeAlarm(work);
}

static void Notice12(WatcherWork* work) {
    if (work->mNoticed & 0x4200000) {
        work->x308_ = 4;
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
        work->x308_ = 17;
        fn_7F16A398(work);
    }
    if (work->mNoticed & 0x80) {
        work->x308_ = 10;
        fn_7F13994C(work);
    }
    if (work->mNoticed & 0x40) {
        work->x308_ = 13;
        fn_7F13FB78(work);
    }
    if ((work->mNoticed & 0x10) && fn_7F16E38C(&gSnakePosition)) {
        work->x308_ = 9;
        fn_7F1383C8(work);
    }
    if (work->mNoticed & 0x20000) {
        work->x308_ = 9;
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
            work->x308_ = 16;
            fn_7F144464(work);
        }
    }
    NoticeAlarm(work);
}

static void Notice17(WatcherWork* work) {
    if (work->mNoticed & 0x4200000) {
        work->x308_ = 4;
        fn_7F148690(work);
    }
    if (work->mNoticed & 0x80) {
        work->x308_ = 10;
        fn_7F13994C(work);
    }
    if (work->mNoticed & 0x40) {
        work->x308_ = 13;
        fn_7F13FB78(work);
    }
    if (work->mNoticed & 0x20010) {
        work->x308_ = 9;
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
            work->x308_ = 16;
            fn_7F144464(work);
        }
    }
    NoticeAlarm(work);
}

static void Notice10(WatcherWork* work) {
    if ((work->mNoticed & 0x8000) && work->x304_ == 2) {
        fn_7F141994(work);
    }
    if (work->mNoticed & 0x40) {
        work->x308_ = 13;
        fn_7F13FB78(work);
    }
    if ((work->mNoticed & 0x10) && fn_7F16E38C(&gSnakePosition)) {
        work->x308_ = 9;
        fn_7F1383C8(work);
    }
    if (work->mNoticed & 0x20000) {
        work->x308_ = 9;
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
            work->x308_ = 16;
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
        work->x308_ = 9;
        fn_7F1383C8(work);
    }
    if (work->mNoticed & 0x20000) {
        work->x308_ = 9;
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
            work->x308_ = 16;
            fn_7F144464(work);
        }
    }
    NoticeAlarm(work);
}

static void Notice9(WatcherWork* work) {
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
            work->x308_ = 16;
            fn_7F144464(work);
        }
    }
    NoticeAlarm(work);
}

static void Notice16(WatcherWork* work) {
    NoticeAlarm(work);
}

static void Notice5(WatcherWork* work) {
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
            work->x308_ = 16;
            fn_7F144464(work);
        }
    }
    NoticeAlarm(work);
}

static void AfterOwn(WatcherWork* work) {
    Notice(work);
}

/* After a frame of each of the other states: back to the hunt if the state is over, then what he noticed. */
static void After4(WatcherWork* work) {
    if (!(work->x254_ & 0x200000)) {
        fn_7F379204(work);
    }
    Notice4(work);
}

static void After3(WatcherWork* work) {
    if (!(work->x254_ & 1)) {
        fn_7F379204(work);
    }
    Notice3(work);
}

static void After11(WatcherWork* work) {
    if (!(work->x254_ & 0x10000)) {
        fn_7F1298AC(work);
        fn_7F379204(work);
    }
    Notice11(work);
}

static void After12(WatcherWork* work) {
    if (!(work->x254_ & 0x400)) {
        fn_7F379204(work);
    }
    Notice12(work);
}

static void After17(WatcherWork* work) {
    if (!(work->x254_ & 0x400000)) {
        fn_7F379204(work);
    }
    Notice17(work);
}

static void After10(WatcherWork* work) {
    if (!(work->x254_ & 0x80)) {
        fn_7F379204(work);
    }
    Notice10(work);
}

static void After13(WatcherWork* work) {
    if (!(work->x254_ & 0x40)) {
        fn_7F379204(work);
    }
    Notice13(work);
}

static void After16(WatcherWork* work) {
    if (!(work->x254_ & 0x200)) {
        fn_7F379204(work);
    }
    Notice16(work);
}

static void After9(WatcherWork* work) {
    if (!(work->x254_ & 0x10)) {
        fn_7F379204(work);
    }
    Notice9(work);
}

static void After5(WatcherWork* work) {
    if (!(work->x254_ & 0x20)) {
        fn_7F379204(work);
    }
    Notice5(work);
}

static void AfterDone(WatcherWork* work) {
}

static void Hunt(WatcherWork* work) {
    work->x334_ = 0;
    work->x25e_ = 0;
    switch (work->x308_) {
    case kStateHunt:
        HuntSteps(work);
        AfterOwn(work);
        break;
    case kStateSearch:
        SearchSteps(work);
        AfterOwn(work);
        break;
    case 4:
        fn_7F1485EC(work);
        After4(work);
        break;
    case 3:
        fn_7F14693C(work);
        After3(work);
        break;
    case 11:
        fn_7F14A928(work);
        After11(work);
        break;
    case 12:
        fn_7F1478BC(work);
        After12(work);
        break;
    case 17:
        fn_7F16A280(work);
        After17(work);
        break;
    case 10:
        fn_7F139838(work);
        After10(work);
        break;
    case 13:
        fn_7F13F9A4(work);
        After13(work);
        break;
    case 16:
        fn_7F144218(work);
        After16(work);
        break;
    case 9:
        fn_7F138248(work);
        After9(work);
        break;
    case 5:
        fn_7F13AC14(work);
        After5(work);
        break;
    case kStateDone:
        DoneStep(work);
        AfterDone(work);
        break;
    }
}

void fn_7F3791AC(WatcherWork* work) {
    if (!fn_7F16E47C(work, kGroupState) || work->x324_ & 0x400) {
        fn_7F150620(work);
    } else {
        Hunt(work);
    }
}

void fn_7F379204(WatcherWork* work) {
    work->x254_ = 0;
    work->mActs->mObey = fn_7F3770FC;
    work->mActs->xfd8_ = -1;
    work->mActs->mWantedYaw = -1;
    work->mActs->mOrders = 0;
    if (work->mStormSquad->mFlags & 8) {
        work->x304_ = 2;
        work->x308_ = 2;
        work->x30c_ = 6;
        work->x314_ = 0;
        work->mRaidStep = 1;
    } else {
        fn_7F37928C(work);
    }
}

static void ForgetNumber(WatcherWork* work) {
    work->mStormSquad->x284_[work->x132_][work->mNumber] = 0xFF;
}

void fn_7F37928C(WatcherWork* work) {
    ForgetNumber(work);
    work->mActs->mObey = fn_7F3770FC;
    work->mActs->xfd8_ = -1;
    work->mActs->mWantedYaw = -1;
    work->mActs->mOrders = 0;
    work->x25e_ = 0;
    work->x304_ = 2;
    work->x308_ = 1;
    work->x30c_ = 0;
    work->x314_ = 0;
    fn_7F37AE88(&work->mGoal, work->mSquad);
    work->mRaidStep = 0;
    work->mActs->xf4e_ = kGoesRunning;
    if (work->mActs->xf0e_ & 0xF) {
        work->x308_ = 5;
        work->x254_ = 0;
        fn_7F13AD7C(work);
    }
}

void fn_7F379370(WatcherWork* work, const Vec4* at, s32 map) {
    ForgetNumber(work);
    work->mActs->mObey = fn_7F3770FC;
    work->mActs->xfd8_ = -1;
    work->mActs->mWantedYaw = -1;
    work->x25e_ = 0;
    work->mActs->mOrders = 0;
    work->x304_ = 2;
    work->x308_ = 1;
    work->x30c_ = 0;
    work->x314_ = 0;
    fn_7F12D9E0(&work->mGoal, at, map);
    work->mRaidStep = 0;
    work->mActs->xf4e_ = kGoesRunning;
    if (work->mActs->xf0e_ & 0xF) {
        work->x308_ = 5;
        work->x254_ = 0;
        fn_7F13AD7C(work);
    }
}

static void ComesToHimself(WatcherWork* work) {
    work->x304_ = 2;
    if (work->x324_ & 1) {
        work->x308_ = 6;
        fn_7F13DB28(work);
    } else if (fn_7F12AAE8(work)) {
        work->x308_ = 6;
        fn_7F13DB28(work);
    } else if (work->x258_ == 1 || work->x258_ == 2 || work->x258_ == 8) {
        work->x308_ = 4;
        fn_7F148690(work);
    } else {
        work->x308_ = 5;
        work->x254_ = 0;
        fn_7F13ACF8(work);
    }
}

void fn_7F3794EC(WatcherWork* work) {
    work->mStorm->x5c_ = -60;
    if (!fn_7F16E47C(work, kGroupState) || work->x324_ & 0x400) {
        fn_7F150744(work);
    } else {
        fn_7F37928C(work);
    }
}

void fn_7F379550(WatcherWork* work) {
    if (!fn_7F16E47C(work, kGroupState) || work->x324_ & 0x400) {
        fn_7F150B80(work);
    } else {
        ComesToHimself(work);
    }
}
