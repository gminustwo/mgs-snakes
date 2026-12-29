#include "Game/Watcher.h"

#include "Engine/GameState.h"
#include "Engine/Vector.h"
#include "Game/Ground.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"

/* A guard who is called to search a place (WatcherWork.x294_, or the one where all search): he goes there, then looks into the zones
 * around. What makes him leave that begins one of the states of other files, as in Game/WatcherStates.c, but with other numbers. */

enum {                              /* bones, for a motion */
    kAllBones = 0xFFFFFF
};

enum {                              /* WatcherWork.x308_; the others: something he noticed */
    kStateCome = 0,                 /* goes to the place */
    kStateSearch = 1,
    kStateDone = 2,                 /* he fights or raises the alarm (a guess) */
    kStateStand = 3,
    kStateZone = 4                  /* searches one zone */
};

enum {                              /* WatcherWork.x30c_, the step of it */
    kStepGo = 0,
    kStepNear = 1,                  /* in the same zone: to the point itself */
    kStepShareFirst = 2,            /* chooses zones to search, all of them */
    kStepZone = 3,                  /* goes to one */
    kStepLook = 5,                  /* looks into the zones around */
    kStepStand = 6,                 /* looks left and right */
    kStepSearch = 7,                /* looks round in a zone */
    kStepBack = 8,                  /* goes back to the place */
    kStepSign = 9,
    kStepTurn = 10,
    kStepShareSecond = 11,          /* chooses zones, half of them */
    kStepGuard = 12                 /* looks round for ever */
};

#define STEP(work, step) ((work)->x30c_ = (step), (work)->x314_ = 0)

/* A motion with the goggles, once; then he stands. */
static void ActSign(WatcherActs* acts, s32 time) {
    fn_7F115CE4(acts, 1);
    if (time == 0) {
        fn_7F125F38(acts, 0, acts->mMotion, 0, kAllBones, 40, 3);
    }
    if (acts->mCheck(acts)) {
        acts->mFace->xa8_ = 1;
        return;
    }
    if (acts->mOrders != acts->xfd8_ && acts->mObey(acts)) {
        acts->mFace->xa8_ = 1;
        return;
    }
    if (time == 19) {
        acts->mFace->xa8_ = 4;
    }
    if (time == 66) {
        acts->mFace->xa8_ = 2;
    }
    if (time == 101) {
        acts->mFace->xa8_ = 1;
    }
    if (acts->mBody->mMotion->mLayers->mFlags & 4) {
        acts->mFace->xa8_ = 1;
        acts->xf4c_ = 1;
        fn_7F11599C(acts, fn_7F1263C4);
    } else if (acts->mWantedYaw >= 0) {
        acts->mControl->mTurn.y = acts->mWantedYaw;
    }
}

/* WatcherActs.mObey for all this. */
static s32 Obey(WatcherActs* acts) {
    s32 motion;

    switch (acts->mOrders) {
    case 1:
        motion = 0x40;
        if (acts->mTraits & 0x4000) {
            motion = 0x159;
        }
        acts->mMotion = motion;
        acts->xfd8_ = acts->mOrders;
        fn_7F11599C(acts, ActSign);
        return 1;
    }
    return 0;
}

static void ComeGo(WatcherWork* work) {
    if (fn_7F12D1BC(work->mState, &work->mGoal, work->mControl, work->x314_)) {
        work->mActs->mWantedYaw = work->mGoal.x10_;
        STEP(work, kStepNear);
    } else {
        if (work->x330_ & 0x400) {
            work->mActs->xf4e_ = kGoesWalking;
        }
        work->mActs->mWantedYaw = work->mGoal.x10_;
        work->x314_++;
    }
}

static void ComeNear(WatcherWork* work) {
    if (fn_7F12D2EC(&work->mGoal, &work->mControl->mPosition, 350) < 0) {
        switch (gGameStatus & 2 ? 4 : 3) {
        case 0:
            work->x2ae_[0] = fn_7F12A080(work->mControl->mPlace & 0xFF, 0, work->mControl->mMap);
            work->x308_ = kStateZone;
            work->x30c_ = kStepTurn;
            break;
        case 1:
            work->x308_ = kStateSearch;
            work->x30c_ = kStepShareFirst;
            break;
        case 2:
            work->x308_ = kStateStand;
            work->x30c_ = kStepStand;
            break;
        case 3:
            work->x308_ = kStateSearch;
            work->x30c_ = kStepShareSecond;
            break;
        case 4:
            work->x308_ = kStateSearch;
            work->x30c_ = kStepGuard;
            break;
        }
        work->mActs->xf4e_ = kGoesWalking;
        work->x314_ = 0;
    } else {
        work->mActs->mWantedYaw = work->mGoal.x10_;
        work->x314_++;
    }
}

static void ShareFirst(WatcherWork* work) {
    if (work->x314_ == 0) {
        work->x2a8_ = fn_7F12A548(work);
    }
    if (work->x314_ > 20) {
        if (work->x2a8_ > 0) {
            work->x30c_ = kStepLook;
        } else {
            work->x30c_ = kStepStand;
        }
        work->x314_ = 0;
    } else {
        work->x314_++;
    }
}

static void ShareSecond(WatcherWork* work) {
    if (work->x314_ == 0) {
        work->x2a8_ = fn_7F12A1E0(work, 0);
    }
    if (work->x314_ > 20) {
        if (work->x2a8_ > 0) {
            work->x30c_ = kStepLook;
        } else {
            work->x30c_ = kStepStand;
        }
        work->x314_ = 0;
    } else {
        work->x314_++;
    }
}

/* Every second he aims into another zone next to his. */
static void Look(WatcherWork* work) {
    s32 zone;

    if (work->x314_ % 60 == 0) {
        zone = fn_7F12A774(work->mControl->mPlace & 0xFF, work->x314_ / 60, work->mControl->mMap);
        if (zone != 0xFF) {
            work->mActs->mAimYaw = fn_7F12A818(&work->mControl->mPosition, zone, work->mControl->mMap);
        } else {
            work->x314_ = 240;
        }
    }
    if (work->x314_ >= 240) {
        if (work->x2a8_ > 0) {
            if (work->x28c_ > 5) {
                work->x30c_ = kStepSign;
            } else {
                fn_7F12DC24(&work->mGoal, work->x2ae_[0], work->x2b8_);
                work->x30c_ = kStepZone;
            }
        } else {
            work->x30c_ = kStepStand;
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

/* Aims into the zones around, but not into the one that he came from. */
#define LOOK_AROUND(work, zone)                                                                                                \
    if ((work)->x314_ == 0) {                                                                                                  \
        (work)->mActs->mAimYaw = (work)->mControl->mRotation.y;                                                                \
    } else if ((work)->x314_ % 60 == 0) {                                                                                      \
        zone = fn_7F12A774((work)->mControl->mPlace & 0xFF, (work)->x314_ / 60 - 1, (work)->mControl->mMap);                   \
        if (PlaceMap((work)->mControl->mPlace) == PlaceMap((work)->mPlaces[1]) && zone == PlaceZone((work)->mPlaces[1])) {     \
            (work)->x314_ += 59;                                                                                               \
        } else if (zone != 0xFF) {                                                                                             \
            (work)->mActs->mAimYaw = fn_7F12A818(&(work)->mControl->mPosition, zone, (work)->mControl->mMap);                  \
        } else {                                                                                                               \
            (work)->x314_ = 300;                                                                                               \
        }                                                                                                                      \
    }

/* The place to search is the goal. */
#define SET_PLACE(work)                                             \
    if ((work)->x2a4_ != 0) {                                       \
        fn_7F12DB54(&(work)->mGoal, &(work)->x294_, (work)->x2a4_); \
    } else {                                                        \
        Vec4 at;                                                    \
        s32 map;                                                    \
                                                                    \
        fn_7F170180(&at, &map);                                     \
        fn_7F12D9E0(&(work)->mGoal, &at, map);                      \
    }

static void Search(WatcherWork* work) {
    s32 zone;
    s16 number;

    work->x320_ |= 2;
    LOOK_AROUND(work, zone)
    if (work->x314_ >= 300) {
        number = work->x2ac_ + 1;
        work->x2ac_ = number;
        if (work->x2a8_ > number) {
            fn_7F12DC24(&work->mGoal, work->x2ae_[number], work->x2b8_);
            work->x30c_ = kStepZone;
        } else {
            SET_PLACE(work)
            work->x30c_ = kStepBack;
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

static void Guard(WatcherWork* work) {
    s32 zone;

    work->x320_ |= 2;
    LOOK_AROUND(work, zone)
    if (work->x314_ >= 300) {
        work->x314_ = 0;
        return;
    }
    if (AngleBetween(work->mControl->mRotation.y, work->mActs->mAimYaw) > 0x400) {
        work->mActs->mWantedYaw = work->mActs->mAimYaw;
    }
    work->x334_ |= 0x800;
    work->x314_++;
}

/* A second to the left, a second to the right. */
#define LOOK_LEFT_RIGHT(work)                                                   \
    if ((work)->x314_ > 0 && (work)->x314_ < 60) {                              \
        (work)->x334_ |= 0x800;                                                 \
        (work)->mActs->mAimYaw = (work)->mControl->mTurn.y + 0x200;             \
    } else if ((work)->x314_ > 60 && (work)->x314_ < 120) {                     \
        (work)->x334_ |= 0x800;                                                 \
        (work)->mActs->mAimYaw = (work)->mControl->mTurn.y - 0x200;             \
    }

static void SearchStand(WatcherWork* work) {
    LOOK_LEFT_RIGHT(work)
    if (work->x314_ > 180) {
        work->x314_ = 0;
    } else {
        work->x314_++;
    }
}

static void Sign(WatcherWork* work) {
    if (work->x314_ == 0) {
        work->mActs->mOrders = 1;
        work->x28c_ = 0;
    }
    if (work->mActs->xf4c_ != 0) {
        if (work->x2a8_ > 0) {
            fn_7F12DC24(&work->mGoal, work->x2ae_[0], work->x2b8_);
            work->x30c_ = kStepZone;
        } else {
            work->x30c_ = kStepStand;
        }
        work->x314_ = 0;
    } else {
        work->mActs->mWantedYaw = fn_7F12A818(&work->mControl->mPosition, work->x2ae_[0], work->mControl->mMap);
        work->x314_++;
    }
}

static void GoZone(WatcherWork* work) {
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
    if (fn_7F12D240(work->mState, &work->mGoal, work->mControl, work->x314_) < 0) {
        work->mActs->xf4e_ = kGoesWalking;
        STEP(work, kStepSearch);
    } else {
        work->mActs->mWantedYaw = work->mGoal.x10_;
        work->x314_++;
    }
}

static void GoBack(WatcherWork* work) {
    work->x320_ |= 1;
    if (fn_7F12D1BC(work->mState, &work->mGoal, work->mControl, work->x314_)) {
        work->mActs->xf4e_ = kGoesWalking;
        STEP(work, kStepSearch);
    } else {
        work->mActs->mWantedYaw = work->mGoal.x10_;
        work->x314_++;
    }
}

static void ZoneTurn(WatcherWork* work) {
    LOOK_LEFT_RIGHT(work)
    if (work->x314_ > 180) {
        fn_7F12DC24(&work->mGoal, work->x2ae_[0], work->x2b8_);
        work->x30c_ = kStepGo;
        work->x314_ = 0;
    } else {
        work->x314_++;
    }
}

static void ZoneGo(WatcherWork* work) {
    if (fn_7F12D1BC(work->mState, &work->mGoal, work->mControl, work->x314_)) {
        work->mActs->xf4e_ = kGoesWalking;
        STEP(work, kStepStand);
    } else {
        work->mActs->mWantedYaw = work->mGoal.x10_;
        work->x314_++;
    }
}

static void ZoneStand(WatcherWork* work) {
    LOOK_LEFT_RIGHT(work)
    if (work->x314_ > 180) {
        work->x30c_ = kStepGo;
        work->x314_ = 0;
    } else {
        work->x314_++;
    }
}

static void Stand(WatcherWork* work) {
    LOOK_LEFT_RIGHT(work)
    if (work->x314_ > 180) {
        work->x314_ = 0;
    } else {
        work->x314_++;
    }
}

static void RunCome(WatcherWork* work) {
    switch (work->x30c_) {
    case kStepGo:
        ComeGo(work);
        break;
    case kStepNear:
        ComeNear(work);
        break;
    }
}

static void RunSearch(WatcherWork* work) {
    switch (work->x30c_) {
    case kStepShareFirst:
        ShareFirst(work);
        break;
    case kStepShareSecond:
        ShareSecond(work);
        break;
    case kStepLook:
        Look(work);
        break;
    case kStepStand:
        SearchStand(work);
        break;
    case kStepSearch:
        Search(work);
        break;
    case kStepGuard:
        Guard(work);
        break;
    case kStepZone:
        GoZone(work);
        break;
    case kStepBack:
        GoBack(work);
        break;
    case kStepSign:
        Sign(work);
        break;
    }
}

static void RunZone(WatcherWork* work) {
    switch (work->x30c_) {
    case kStepTurn:
        ZoneTurn(work);
        break;
    case kStepGo:
        ZoneGo(work);
        break;
    case kStepStand:
        ZoneStand(work);
        break;
    }
}

static void RunStand(WatcherWork* work) {
    switch (work->x30c_) {
    case kStepStand:
        Stand(work);
        break;
    }
}

/* What comes before everything else. */
static void NoticeAlarm(WatcherWork* work) {
    if (work->mNoticed & 0x1800) {
        work->x308_ = kStateDone;
        fn_7F13DA00(work);
    } else if (work->mAlarm >= 2) {
        work->x308_ = kStateDone;
        if (work->x304_ == 2) {
            fn_7F13DB28(work);
        } else {
            fn_7F13D8F0(work);
        }
    } else if (work->x186_ == 3) {
        work->x308_ = kStateDone;
        if (work->x304_ == 2) {
            fn_7F13DB28(work);
        } else {
            fn_7F13D8F0(work);
        }
    }
}

/* What he does about what he noticed while he is in one of the states: the first ones that hold are overruled by later ones. */
static void Notice5(WatcherWork* work) {
    if (work->mNoticed & 1) {
        work->x308_ = 7;
        fn_7F146A0C(work);
    }
    if (work->mNoticed & 0x8000) {
        if (work->x304_ == 2) {
            fn_7F141994(work);
        } else {
            work->x308_ = 8;
            fn_7F141894(work);
        }
    }
    if (work->mNoticed & 0x10000) {
        work->x308_ = 6;
        fn_7F14AA44(work);
    }
    if (work->mAlarm > 0 || (work->mNoticed & 0x6000)) {
        work->x308_ = 9;
        fn_7F147958(work);
    }
    if (work->mNoticed & 0x400000) {
        work->x308_ = 15;
        fn_7F16A398(work);
    }
    if (work->mNoticed & 0x80) {
        work->x308_ = 10;
        fn_7F13994C(work);
    }
    if (work->mNoticed & 0x40) {
        work->x308_ = 12;
        fn_7F13FB78(work);
    }
    if (work->mNoticed & 0x20010) {
        work->x308_ = 11;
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
            work->x308_ = 13;
            fn_7F144464(work);
        }
    }
    NoticeAlarm(work);
}

static void Notice7(WatcherWork* work) {
    if (work->mNoticed & 0x4200000) {
        work->x308_ = 5;
        fn_7F148690(work);
    }
    if (work->mNoticed & 0x10000) {
        work->x308_ = 6;
        fn_7F14AA44(work);
    }
    if (work->mNoticed & 0x8000) {
        if (work->x304_ == 2) {
            fn_7F141994(work);
        } else {
            work->x308_ = 8;
            fn_7F141894(work);
        }
    }
    if (work->mAlarm > 0 || (work->mNoticed & 0x6000)) {
        work->x308_ = 9;
        fn_7F147958(work);
    }
    if (work->mNoticed & 0x400000) {
        work->x308_ = 15;
        fn_7F16A398(work);
    }
    if (work->mNoticed & 0x80) {
        work->x308_ = 10;
        fn_7F13994C(work);
    }
    if (work->mNoticed & 0x20010) {
        work->x308_ = 11;
        fn_7F1383C8(work);
    }
    if (work->mNoticed & 0x40) {
        work->x308_ = 12;
        fn_7F13FB78(work);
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
            work->x308_ = 13;
            fn_7F144464(work);
        }
    }
    NoticeAlarm(work);
}

static void Notice8(WatcherWork* work) {
    if (work->mNoticed & 0x4200000) {
        work->x308_ = 5;
        fn_7F148690(work);
    }
    if (work->mNoticed & 1) {
        work->x308_ = 7;
        fn_7F146A0C(work);
    }
    if (work->mNoticed & 0x10000) {
        work->x308_ = 6;
        fn_7F14AA44(work);
    }
    if (work->mAlarm > 0 || (work->mNoticed & 0x6000)) {
        work->x308_ = 9;
        fn_7F147958(work);
    }
    if (work->mNoticed & 0x400000) {
        work->x308_ = 15;
        fn_7F16A398(work);
    }
    if (work->mNoticed & 0x80) {
        work->x308_ = 10;
        fn_7F13994C(work);
    }
    if (work->mNoticed & 0x40) {
        work->x308_ = 12;
        fn_7F13FB78(work);
    }
    if (work->mNoticed & 0x20010) {
        work->x308_ = 11;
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
            work->x308_ = 13;
            fn_7F144464(work);
        }
    }
    NoticeAlarm(work);
}

static void Notice6(WatcherWork* work) {
    if (work->mNoticed & 0x4200000) {
        fn_7F1298AC(work);
        work->x308_ = 5;
        fn_7F148690(work);
    }
    if (work->mNoticed & 1) {
        fn_7F1298AC(work);
        work->x308_ = 7;
        fn_7F146A0C(work);
    }
    if (work->mAlarm > 0 || (work->mNoticed & 0x6000)) {
        fn_7F1298AC(work);
        work->x308_ = 9;
        fn_7F147958(work);
    }
    if (work->mNoticed & 0x400000) {
        fn_7F1298AC(work);
        work->x308_ = 15;
        fn_7F16A398(work);
    }
    if (work->mNoticed & 0x80) {
        fn_7F1298AC(work);
        work->x308_ = 10;
        fn_7F13994C(work);
    }
    if (work->mNoticed & 0x40) {
        fn_7F1298AC(work);
        work->x308_ = 12;
        fn_7F13FB78(work);
    }
    if (work->mNoticed & 0x20010) {
        fn_7F1298AC(work);
        work->x308_ = 11;
        fn_7F1383C8(work);
    }
    if (work->mNoticed & 0x200) {
        fn_7F1298AC(work);
        if (gState->x13e_ == 2) {
            SoundPlayAt(0x50, &work->mActs->mControl->mPosition, 1);
            work->x308_ = kStateDone;
            fn_7F13DB28(work);
            if (fn_7F1293F0()) {
                work->x324_ |= 0x40;
            }
        } else {
            work->x308_ = 13;
            fn_7F144464(work);
        }
    }
    NoticeAlarm(work);
}

static void Notice9(WatcherWork* work) {
    if (work->mNoticed & 0x4200000) {
        work->x308_ = 5;
        fn_7F148690(work);
    }
    if (work->x186_ != 2 && (work->mNoticed & 1)) {
        work->x308_ = 7;
        fn_7F146A0C(work);
    }
    if (work->mNoticed & 0x400000) {
        work->x308_ = 15;
        fn_7F16A398(work);
    }
    if (work->mNoticed & 0x80) {
        work->x308_ = 10;
        fn_7F13994C(work);
    }
    if (work->mNoticed & 0x40) {
        work->x308_ = 12;
        fn_7F13FB78(work);
    }
    if (work->mNoticed & 0x20010) {
        work->x308_ = 11;
        fn_7F1383C8(work);
    }
    if (work->mNoticed & 0x200) {
        fn_7F1298AC(work);
        if (gState->x13e_ == 2) {
            SoundPlayAt(0x50, &work->mActs->mControl->mPosition, 1);
            work->x308_ = kStateDone;
            fn_7F13DB28(work);
            if (fn_7F1293F0()) {
                work->x324_ |= 0x40;
            }
        } else {
            work->x308_ = 13;
            fn_7F144464(work);
        }
    }
    NoticeAlarm(work);
}

static void Notice15(WatcherWork* work) {
    if (work->mNoticed & 0x4200000) {
        work->x308_ = 5;
        fn_7F148690(work);
    }
    if (work->mNoticed & 0x80) {
        work->x308_ = 10;
        fn_7F13994C(work);
    }
    if (work->mNoticed & 0x40) {
        work->x308_ = 12;
        fn_7F13FB78(work);
    }
    if (work->mNoticed & 0x20010) {
        work->x308_ = 11;
        fn_7F1383C8(work);
    }
    if (work->mNoticed & 0x200) {
        fn_7F1298AC(work);
        if (gState->x13e_ == 2) {
            SoundPlayAt(0x50, &work->mActs->mControl->mPosition, 1);
            work->x308_ = kStateDone;
            fn_7F13DB28(work);
            if (fn_7F1293F0()) {
                work->x324_ |= 0x40;
            }
        } else {
            work->x308_ = 13;
            fn_7F144464(work);
        }
    }
    NoticeAlarm(work);
}

static void Notice10(WatcherWork* work) {
    if (work->mNoticed & 0x40) {
        work->x308_ = 12;
        fn_7F13FB78(work);
    }
    if (work->mNoticed & 0x20010) {
        work->x308_ = 11;
        fn_7F1383C8(work);
    }
    if (work->mNoticed & 0x200) {
        fn_7F1298AC(work);
        if (gState->x13e_ == 2) {
            SoundPlayAt(0x50, &work->mActs->mControl->mPosition, 1);
            work->x308_ = kStateDone;
            fn_7F13DB28(work);
            if (fn_7F1293F0()) {
                work->x324_ |= 0x40;
            }
        } else {
            work->x308_ = 13;
            fn_7F144464(work);
        }
    }
    NoticeAlarm(work);
}

static void Notice12(WatcherWork* work) {
    if (work->mNoticed & 0x20010) {
        work->x308_ = 11;
        fn_7F1383C8(work);
    }
    if (work->mNoticed & 0x200) {
        fn_7F1298AC(work);
        if (gState->x13e_ == 2) {
            SoundPlayAt(0x50, &work->mActs->mControl->mPosition, 1);
            work->x308_ = kStateDone;
            fn_7F13DB28(work);
            if (fn_7F1293F0()) {
                work->x324_ |= 0x40;
            }
        } else {
            work->x308_ = 13;
            fn_7F144464(work);
        }
    }
    NoticeAlarm(work);
}

static void Notice11(WatcherWork* work) {
    if (work->mNoticed & 0x200) {
        fn_7F1298AC(work);
        if (gState->x13e_ == 2) {
            SoundPlayAt(0x50, &work->mActs->mControl->mPosition, 1);
            work->x308_ = kStateDone;
            fn_7F13DB28(work);
            if (fn_7F1293F0()) {
                work->x324_ |= 0x40;
            }
        } else {
            work->x308_ = 13;
            fn_7F144464(work);
        }
    }
    NoticeAlarm(work);
}

static void Notice13(WatcherWork* work) {
    if (work->mAlarm > 8) {
        work->x324_ &= ~0x800;
        work->x308_ = kStateDone;
        fn_7F13D8F0(work);
    }
}

static void Notice14(WatcherWork* work) {
    if (work->mNoticed & 0x200) {
        fn_7F1298AC(work);
        if (gState->x13e_ == 2) {
            SoundPlayAt(0x50, &work->mActs->mControl->mPosition, 1);
            work->x308_ = kStateDone;
            fn_7F13DB28(work);
            if (fn_7F1293F0()) {
                work->x324_ |= 0x40;
            }
        } else {
            work->x308_ = 13;
            fn_7F144464(work);
        }
    }
    NoticeAlarm(work);
}

/* The same while he searches. */
static void NoticeOwn(WatcherWork* work) {
    if (work->mNoticed & 0x4200000) {
        work->x308_ = 5;
        fn_7F148690(work);
    }
    if (work->mNoticed & 1) {
        work->x308_ = 7;
        fn_7F146A0C(work);
    }
    if (work->mNoticed & 0x8000) {
        work->x308_ = 8;
        fn_7F141894(work);
    }
    if (work->mNoticed & 0x10000) {
        work->x308_ = 6;
        fn_7F14AA44(work);
    }
    if (work->mAlarm > 0 || (work->mNoticed & 0x6000)) {
        work->x308_ = 9;
        fn_7F147958(work);
    }
    if (work->mNoticed & 0x400000) {
        work->x308_ = 15;
        fn_7F16A398(work);
    }
    if (work->mNoticed & 0x80) {
        work->x308_ = 10;
        fn_7F13994C(work);
    }
    if (work->mNoticed & 0x40) {
        if (work->x330_ & 0x400) {
            if (work->x284_ != work->x2d8_->x138_ && work->x288_ != work->x2d8_->x138_) {
                work->x308_ = 12;
                fn_7F13FB78(work);
            } else {
                work->mNoticed &= ~0x40;
            }
        } else {
            work->x308_ = 12;
            fn_7F13FB78(work);
        }
    }
    if (work->mNoticed & 0x20010) {
        work->x308_ = 11;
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
            work->x308_ = 13;
            fn_7F144464(work);
        }
    }
    if (work->mNoticed & 0x1800) {
        work->x308_ = kStateDone;
        fn_7F13DA00(work);
    }
    if (work->x186_ == 3) {
        work->x308_ = kStateDone;
        fn_7F13DB28(work);
    }
}

/* After a frame of each of the other states: back to the search if the state is over, then what he noticed. */
static void After5(WatcherWork* work) {
    if (!(work->x254_ & 0x200000)) {
        fn_7F16CAE0(work);
    }
    Notice5(work);
}

static void After7(WatcherWork* work) {
    if (!(work->x254_ & 1)) {
        fn_7F16CAE0(work);
    }
    Notice7(work);
}

static void After8(WatcherWork* work) {
    if (!(work->x254_ & 0x8000)) {
        fn_7F16CAE0(work);
    }
    Notice8(work);
}

static void After6(WatcherWork* work) {
    if (!(work->x254_ & 0x10000)) {
        fn_7F1298AC(work);
        fn_7F16CAE0(work);
    }
    Notice6(work);
}

static void After9(WatcherWork* work) {
    if (!(work->x254_ & 0x400)) {
        fn_7F16CAE0(work);
    }
    Notice9(work);
}

static void After15(WatcherWork* work) {
    if (!(work->x254_ & 0x400000)) {
        fn_7F16CAE0(work);
    }
    Notice15(work);
}

static void After10(WatcherWork* work) {
    if (!(work->x254_ & 0x80)) {
        fn_7F16CAE0(work);
    }
    Notice10(work);
}

static void After12(WatcherWork* work) {
    if (!(work->x254_ & 0x40)) {
        fn_7F16CAE0(work);
    }
    Notice12(work);
}

static void After11(WatcherWork* work) {
    if (!(work->x254_ & 0x10)) {
        fn_7F16CAE0(work);
    }
    Notice11(work);
}

static void After13(WatcherWork* work) {
    if (!(work->x254_ & 0x200)) {
        fn_7F16CAE0(work);
    }
    Notice13(work);
}

static void After14(WatcherWork* work) {
    if (!(work->x254_ & 0x20)) {
        fn_7F16CAE0(work);
    }
    Notice14(work);
}

static void AfterDone(WatcherWork* work) {
}

void fn_7F16C7D8(WatcherWork* work) {
    switch (work->x308_) {
    case kStateCome:
        RunCome(work);
        NoticeOwn(work);
        break;
    case kStateSearch:
        RunSearch(work);
        NoticeOwn(work);
        break;
    case kStateZone:
        RunZone(work);
        NoticeOwn(work);
        break;
    case kStateStand:
        RunStand(work);
        NoticeOwn(work);
        break;
    case 5:
        fn_7F1485EC(work);
        After5(work);
        break;
    case 7:
        fn_7F14693C(work);
        After7(work);
        break;
    case 8:
        fn_7F1417B0(work);
        After8(work);
        break;
    case 6:
        fn_7F14A928(work);
        After6(work);
        break;
    case 9:
        fn_7F1478BC(work);
        After9(work);
        break;
    case 15:
        fn_7F16A280(work);
        After15(work);
        break;
    case 10:
        fn_7F139838(work);
        After10(work);
        break;
    case 12:
        fn_7F13F9A4(work);
        After12(work);
        break;
    case 11:
        fn_7F138248(work);
        After11(work);
        break;
    case 13:
        fn_7F144218(work);
        After13(work);
        break;
    case 14:
        fn_7F13AC14(work);
        After14(work);
        break;
    case kStateDone:
        fn_7F13D678(work);
        AfterDone(work);
        break;
    }
}

void fn_7F16C920(WatcherWork* work) {
    work->x254_ = 0;
    if (work->mActs->xf0e_ & 0xF) {
        work->x304_ = 2;
        work->x308_ = 14;
        work->x254_ = 0;
        fn_7F13AD7C(work);
        return;
    }
    work->mActs->mObey = Obey;
    work->mActs->mWantedYaw = -1;
    work->mActs->mOrders = 0;
    work->mActs->xfd8_ = -1;
    work->x2a8_ = 0;
    SET_PLACE(work)
    work->x304_ = 2;
    work->x308_ = kStateCome;
    work->x30c_ = kStepGo;
    work->x314_ = 0;
}

void fn_7F16C9F8(WatcherWork* work) {
    work->x254_ = 0;
    if (work->mActs->xf0e_ & 0xF) {
        work->x304_ = 2;
        work->x308_ = 14;
        work->x254_ = 0;
        fn_7F13AD7C(work);
        return;
    }
    work->mActs->mObey = Obey;
    work->mActs->mWantedYaw = -1;
    work->mActs->mOrders = 0;
    work->mActs->xfd8_ = -1;
    work->x2a8_ = 0;
    SET_PLACE(work)
    fn_7F129D8C(work->mControl, work->mGoal.mPlace, 8);
    work->x304_ = 2;
    work->x308_ = kStateCome;
    work->x30c_ = kStepGo;
    work->x314_ = 0;
}

void fn_7F16CAE0(WatcherWork* work) {
    work->x254_ = 0;
    work->mActs->mObey = Obey;
    work->mActs->mWantedYaw = -1;
    work->mActs->mOrders = 0;
    work->mActs->xfd8_ = -1;
    work->x304_ = 2;
    if (work->x2a8_ > 0) {
        s16 number;

        work->x308_ = kStateSearch;
        number = work->x2ac_;
        if (work->x2a8_ > number) {
            fn_7F12DC24(&work->mGoal, work->x2ae_[number], work->x2b8_);
            work->x30c_ = kStepZone;
        } else {
            SET_PLACE(work)
            work->x30c_ = kStepBack;
        }
    } else {
        SET_PLACE(work)
        work->x308_ = kStateCome;
        work->x30c_ = kStepGo;
    }
    work->x314_ = 0;
}

void fn_7F16CC1C(WatcherWork* work) {
    work->x304_ = 2;
    if (work->x324_ & 1) {
        work->x308_ = kStateDone;
        fn_7F13DB28(work);
        return;
    }
    if (work->x258_ == 1 || work->x258_ == 2 || work->x258_ == 8) {
        work->x308_ = 5;
        fn_7F148690(work);
    } else {
        work->x308_ = 14;
        work->x254_ = 0;
        fn_7F13ACF8(work);
    }
}
