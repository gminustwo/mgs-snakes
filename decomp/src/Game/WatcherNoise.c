#include "Game/Watcher.h"

#include "Engine/GameState.h"
#include "Engine/Vector.h"
#include "Game/Effects.h"
#include "Game/Ground.h"
#include "Game/Situation.h"
#include "Game/Status.h"
#include "Runtime/String.h"

/* A guard who heard a noise (WatcherWork.x308_ is 3): he turns to it, reports it, goes there, through doors if he must, looks into the
 * zones around and gives up. New noises lead him elsewhere, and the third one alarms him. What the steps show is partly a guess. */

enum {                              /* WatcherActs.mOrders here */
    kOrderStand = 1,
    kOrderWonder = 2,
    kOrderGoggles = 3,              /* his goggles go down */
    kOrderTurn = 4,
    kOrderShrug = 5,
    kOrderGo = 6,
    kOrderDoor = 7                  /* opens a door */
};

enum {                              /* WatcherWork.x30c_ */
    kStepHear = 0,
    kStepGoggles = 1,
    kStepReport = 2,
    kStepDone = 3,
    kStepWonder = 4,
    kStepSearch = 5,                /* looks into the zones around */
    kStepHearAgain = 6,
    kStepWait = 7,
    kStepGiveUp = 8,
    kStepGo = 9,
    kStepToDoor = 10,
    kStepAtDoor = 11,
    kStepOpen = 12,
    kStepHearDoor = 13              /* turns to a noise that may be behind a door */
};

#define STEP(work, step) ((work)->x30c_ = (step), (work)->x314_ = 0)

static s32 Obey(WatcherActs* acts) {
    s32 orders = acts->mOrders;

    if (orders == 0) {
        return 0;
    }
    switch (orders) {
    case kOrderStand:
        fn_7F1159D8(acts, fn_7F127290, fn_7F1261DC(acts), orders);
        break;
    case kOrderWonder:
        fn_7F1159D8(acts, fn_7F127434, 0x13, orders);
        break;
    case kOrderGoggles:
        fn_7F1159D8(acts, fn_7F127E14, 0x15, orders);
        break;
    case kOrderTurn:
        fn_7F1159D8(acts, fn_7F127094, fn_7F126174(acts), orders);
        break;
    case kOrderShrug:
        fn_7F1159D8(acts, fn_7F128A98, 0x6C, orders);
        break;
    case kOrderDoor:
        fn_7F1159D8(acts, fn_7F128CB4, 0x6D, orders);
        break;
    case kOrderGo:
        fn_7F1159D8(acts, fn_7F126D0C, fn_7F126204(acts), orders);
        break;
    }
    return 1;
}

/* He goes to his goal; then "there" is called. range: how near is enough, below 0: the usual. */
static void GoThen(WatcherWork* work, void (*there)(WatcherWork* work), s32 range) {
    work->x30c_ = kStepGo;
    work->x2fc_ = there;
    if (range < 0) {
        range = 350;
    }
    work->x2ec_ = range;
    work->x2f0_ = -1;
}

static void StepGo(WatcherWork* work) {
    s32 way;
    ZoneDoor* door;
    s32 yaw;

    if (gState->x13e_ == 2 && work->mActs->xf4e_ == kGoesAiming) {
        work->x334_ |= 0x400;
    }
    if (fn_7F12D3A0(&work->mControl->mPosition, &work->mGoal.mAt, work->x2ec_)) {
        work->x2fc_(work);
        work->x314_ = 0;
        return;
    }
    way = fn_7F12D240(work->mState, &work->mGoal, work->mControl, work->x314_);
    if (way < 0) {
        if (work->x2f0_ < 0 || way == -2) {
            work->x2fc_(work);
        } else {
            work->x30c_ = work->x2f0_;
        }
        work->x314_ = 0;
        return;
    }
    if (way == 1) {
        door = ZoneDoorBetween(work->mState->mPlace, work->mState->x14_);
        if (door != NULL) {
            if ((door->mFlags & 0x41) == 0x41 && !(door->mFlags & 0x88)) {
                fn_7F12981C(door, 0, &work->mActs->mGoTo, &yaw);
                work->mActs->mAimYaw = yaw;
                STEP(work, kStepToDoor);
                return;
            }
            work->x2fc_(work);
            work->x314_ = 0;
            return;
        }
    }
    work->mActs->mWantedYaw = work->mGoal.x10_;
    work->x314_++;
}

static void StepToDoor(WatcherWork* work) {
    if (fn_7F12D3A0(&work->mControl->mPosition, &work->mActs->mGoTo, 350)) {
        STEP(work, kStepAtDoor);
    } else {
        work->mActs->mWantedYaw = fn_7F17427C(&work->mControl->mPosition, &work->mActs->mGoTo);
        work->x314_++;
    }
}

static void StepAtDoor(WatcherWork* work) {
    work->mActs->mOrders = kOrderGo;
    if (work->mActs->xf4c_ != 0 || work->x314_ > 300) {
        STEP(work, kStepOpen);
    } else {
        work->mActs->mWantedYaw = work->mActs->mAimYaw;
        work->x314_++;
    }
}

static void StepOpen(WatcherWork* work) {
    ZoneDoor* door;

    if (work->x314_ == 0) {
        door = ZoneDoorBetween(work->mState->mPlace, work->mState->x14_);
        if (door != NULL) {
            ZoneDoorAsk(door, 100, 5, 0);
        }
        work->mActs->mOrders = kOrderDoor;
    }
    if (work->mActs->xf4c_ != 0) {
        work->x2fc_(work);
        work->x314_ = 0;
    } else {
        work->x314_++;
    }
}

/* Which side of a door is a dead end: 1 or 2, 0: neither. */
static s32 DoorDeadEnd(ZoneDoor* door) {
    u8* next;
    s32 count, i;

    next = PlaceZoneAt(door->mPlace1)->mNext;
    count = 0;
    for (i = 0; i < 6; i++) {
        if (*next++ == 0xFF) {
            break;
        }
        count++;
    }
    if (count == 1) {
        return 1;
    }
    next = PlaceZoneAt(door->mPlace2)->mNext;
    count = 0;
    for (i = 0; i < 6; i++) {
        if (*next++ == 0xFF) {
            break;
        }
        count++;
    }
    if (count == 1) {
        return 2;
    }
    return 0;
}

/* He is where the noise was. */
static void NoiseReached(WatcherWork* work) {
    if (work->x324_ & 0x80) {
        work->x324_ &= ~0x80;
        work->x254_ &= ~1;
        work->x30c_ = kStepDone;
    } else {
        work->x30c_ = kStepSearch;
    }
    work->x314_ = 0;
}

static void StepHear(WatcherWork* work) {
    if (work->x314_ == 0) {
        fn_7F12A928(work->mActs, 12, 0x8004);
        if (work->x330_ & 0x400) {
            fn_7F16D090(0x74F + (rand() & 1), work);
        } else {
            fn_7F16D01C(0x140, work);
        }
    }
    if (work->mActs->xf4c_ != 0) {
        if ((work->x32c_ & 0x20) && work->mActs->mFace->mGoggles == 1) {
            work->x30c_ = kStepGoggles;
        } else {
            work->x30c_ = kStepReport;
        }
        work->x314_ = 0;
    } else {
        work->mActs->mWantedYaw = fn_7F17427C(&work->mControl->mPosition, &work->mGoal.mAt);
        work->mActs->mOrders = kOrderTurn;
        work->x314_++;
    }
}

static void StepHearAgain(WatcherWork* work) {
    if (work->x314_ == 0) {
        fn_7F12A928(work->mActs, 12, 0x8004);
    }
    if (work->mActs->xf4c_ != 0) {
        STEP(work, kStepReport);
    } else {
        work->mActs->mWantedYaw = fn_7F17427C(&work->mControl->mPosition, &work->mActs->mAimAt);
        work->mActs->mOrders = kOrderTurn;
        work->x314_++;
    }
}

static void StepReport(WatcherWork* work) {
    if (work->x314_ > 60) {
        if (work->x26e_ == 1 && fn_7F16E334(work) > 1) {
            if (gState->x13e_ == 2) {
                if (!(work->x324_ & 0x80)) {
                    if (work->x31c_ == 8) {
                        fn_7F16D914(0xC040020, work);
                    } else {
                        fn_7F16D914(0xC040014, work);
                    }
                }
            } else {
                if (work->x31c_ == 8) {
                    fn_7F16D914(0xC040020, work);
                } else {
                    fn_7F16D914(0xC040013, work);
                }
            }
        }
        work->mActs->mAimAt = work->mGoal.mAt;
        GoThen(work, NoiseReached, -1);
        work->x314_ = 0;
    } else {
        if (gState->x13e_ == 2) {
            work->mActs->mOrders = kOrderStand;
        }
        work->x314_++;
    }
}

static void StepHearDoor(WatcherWork* work) {
    ZoneDoor* door;
    s32 side;

    if (work->x314_ == 0) {
        fn_7F12A928(work->mActs, 12, 0x8004);
    }
    if (work->mActs->xf4c_ != 0) {
        if (work->x26e_ == 0) {
            work->x30c_ = kStepWonder;
        } else {
            door = ZoneDoorAt(work->mGoal.mPlace);
            if (door == NULL) {
                work->x30c_ = kStepWait;
            } else {
                side = DoorDeadEnd(door);
                if (side > 0) {
                    fn_7F12DC8C(&work->mGoal, side == 1 ? door->mPlace1 : door->mPlace2);
                    work->mActs->mAimAt = work->mGoal.mAt;
                    work->mActs->mAimAt.y += 1500.0f;
                    work->x30c_ = kStepHearAgain;
                } else {
                    work->x30c_ = kStepWait;
                }
            }
        }
        work->x314_ = 0;
    } else {
        work->mActs->mWantedYaw = fn_7F17427C(&work->mControl->mPosition, &work->mGoal.mAt);
        work->mActs->mOrders = kOrderTurn;
        work->x314_++;
    }
}

static void StepWonder(WatcherWork* work) {
    ZoneDoor* door;
    s32 side;

    if (work->x314_ == 0) {
        work->mActs->mOrders = kOrderShrug;
    }
    if (work->x314_ == 20) {
        fn_7F16D01C(0x160, work);
    }
    if (work->mActs->xf4c_ != 0) {
        door = ZoneDoorAt(work->mGoal.mPlace);
        if (door == NULL) {
            work->x30c_ = kStepWait;
        } else {
            side = DoorDeadEnd(door);
            if (side > 0) {
                fn_7F12DC8C(&work->mGoal, side == 1 ? door->mPlace1 : door->mPlace2);
                work->mActs->mAimAt = work->mGoal.mAt;
                work->mActs->mAimAt.y += 1500.0f;
                GoThen(work, NoiseReached, -1);
            } else {
                work->x30c_ = kStepWait;
            }
        }
        work->x314_ = 0;
    } else {
        work->x314_++;
    }
}

static void StepWait(WatcherWork* work) {
    work->mActs->mOrders = kOrderStand;
    if (work->x314_ > 120) {
        STEP(work, kStepGiveUp);
    } else {
        work->x314_++;
    }
}

static void StepGiveUp(WatcherWork* work) {
    if (work->x314_ == 0) {
        work->mActs->mOrders = kOrderShrug;
    }
    if (work->mActs->xf4c_ != 0) {
        work->x254_ &= ~1;
        STEP(work, kStepDone);
    } else {
        work->x314_++;
    }
}

static void StepGoggles(WatcherWork* work) {
    if (work->x314_ == 0) {
        work->mActs->mOrders = kOrderGoggles;
    }
    if (work->mActs->xf4c_ != 0) {
        GoThen(work, NoiseReached, -1);
        work->x314_ = 0;
    } else {
        work->x314_++;
    }
}

static void StepSearch(WatcherWork* work) {
    s32 zone, turn;
    f32 height;

    if (work->x314_ == 200) {
        fn_7F12A928(work->mActs, 12, 0x8005);
        if (gState->x13e_ != 2) {
            if (work->x330_ & 0x400) {
                fn_7F16D090(0x74F + (rand() & 1), work);
            } else {
                fn_7F16D01C(0x144, work);
            }
        }
    }
    if (work->x314_ % 60 == 0) {
        zone = fn_7F12A774(work->mControl->mPlace & 0xFF, work->x314_ / 60, work->mControl->mMap);
        if (zone != 0xFF) {
            work->mActs->mAimYaw = fn_7F12A818(&work->mControl->mPosition, zone, work->mControl->mMap);
            fn_7F12A7D0(&work->mActs->mAimAt, zone, work->mControl->mMap);
        } else if (work->x314_ < 180) {
            work->x314_ = 180;
        }
    }
    turn = AngleBetween(work->mControl->mTurn.y, work->mActs->mAimYaw);
    if (turn < 0x400) {
        if (turn > 0x400) {         /* never */
            work->mActs->mWantedYaw = work->mActs->mAimYaw;
        }
        height = work->mControl->mGround - work->mActs->mAimAt.y;
        if (height > 300.0f || height < -300.0f) {
            work->x334_ |= 0x10200;
            work->mActs->mAimAt.y += 500.0;
        } else {
            work->x334_ |= 0x800;
        }
    } else if (work->x314_ > 180 && gState->x13e_ == 2) {
        work->x334_ |= 0x400;
    }
    if (work->x314_ > 320) {
        work->x254_ &= ~1;
        STEP(work, kStepDone);
    } else {
        if (gState->x13e_ == 2) {
            work->mActs->mOrders = kOrderStand;
        }
        work->x314_++;
    }
}

/* Another noise while he goes or searches. */
static void HearAnother(WatcherWork* work) {
    s32 kind, side, pace;
    ZoneDoor* door;

    if (work->mNoticed & 1) {
        kind = fn_7F16F2B0();
        if (kind == 6 || kind == 9 || kind == 8) {
            work->x26e_++;
            if (work->x324_ & 0x80) {
                work->mActs->mAimAt = gNoisePlace;
                door = ZoneDoorAt(fn_7F1025F8(gNoiseMap, &gNoisePlace, -1));
                if (door != NULL) {
                    side = DoorDeadEnd(door);
                    if (side > 0) {
                        fn_7F12DC8C(&work->mGoal, side == 1 ? door->mPlace1 : door->mPlace2);
                        work->mGoal.mAt.y += 1000.0f;
                        work->mActs->mAimAt = work->mGoal.mAt;
                    }
                }
                STEP(work, kStepHearAgain);
                if (work->x26e_ > 1) {
                    work->mAlarm = 18;
                }
            } else {
                fn_7F12D9E0(&work->mGoal, &gNoisePlace, gNoiseMap);
                work->mActs->mAimAt = gNoisePlace;
                if (work->x26e_ == 2) {
                    pace = 7;
                    if (gState->x13e_ == 2) {
                        pace = 8;
                    }
                    work->mActs->xf4e_ = pace;
                }
                if (work->x26e_ < 3) {
                    STEP(work, kStepHearAgain);
                }
            }
        }
    }
}

/* And while he gives up. */
static void HearAnotherLate(WatcherWork* work) {
    s32 kind;

    if (work->mNoticed & 1) {
        kind = fn_7F16F2B0();
        if (kind == 6 || kind == 9 || kind == 8) {
            fn_7F12D9E0(&work->mGoal, &gNoisePlace, gNoiseMap);
            work->mActs->mAimAt = gNoisePlace;
        }
        STEP(work, kStepHearDoor);
        work->x26e_++;
        if (gState->x13e_ == 2 && (gGameStatus & 2) && work->x26e_ > 1) {
            work->mAlarm = 18;
        }
    }
}

void fn_7F14693C(WatcherWork* work) {
    switch (work->x30c_) {
    case kStepHear:
        StepHear(work);
        break;
    case kStepReport:
        StepReport(work);
        break;
    case kStepWonder:
        StepWonder(work);
        break;
    case kStepGoggles:
        StepGoggles(work);
        break;
    case kStepHearAgain:
        StepHearAgain(work);
        break;
    case kStepGo:
        StepGo(work);
        HearAnother(work);
        break;
    case kStepToDoor:
        StepToDoor(work);
        break;
    case kStepAtDoor:
        StepAtDoor(work);
        break;
    case kStepOpen:
        StepOpen(work);
        break;
    case kStepSearch:
        StepSearch(work);
        HearAnother(work);
        break;
    case kStepHearDoor:
        StepHearDoor(work);
        break;
    case kStepWait:
        StepWait(work);
        break;
    case kStepGiveUp:
        StepGiveUp(work);
        HearAnotherLate(work);
        break;
    case kStepDone:
        WatcherStepDone(work);
        break;
    }
}

/* Both begin the state; "step" is where. */
#define BEGIN(work, step)                                                                       \
    s32 kind = fn_7F16F2B0();                                                                   \
    s32 pace;                                                                                   \
                                                                                                \
    switch (kind) {                                                                             \
    case 6:                                                                                     \
    case 8:                                                                                     \
        (work)->x30c_ = (step);                                                                 \
        break;                                                                                  \
    case 7:                                                                                     \
    default:                                                                                    \
        (work)->x30c_ = (step);                                                                 \
        break;                                                                                  \
    }                                                                                           \
    (work)->mActs->mObey = Obey;                                                                \
    (work)->mActs->mWantedYaw = -1;                                                             \
    (work)->mActs->mOrders = 0;                                                                 \
    (work)->mActs->xfd8_ = -1;                                                                  \
    fn_7F1292D0(work);                                                                          \
    (work)->x254_ |= 1;                                                                         \
    fn_7F12D9E0(&(work)->mGoal, &gNoisePlace, gNoiseMap);                                       \
    (work)->x318_ = 0;                                                                          \
    (work)->x314_ = 0;                                                                          \
    (work)->x26e_ = 0;                                                                          \
    (work)->x31c_ = kind;                                                                       \
    (work)->mActs->mAimAt = gNoisePlace;                                                        \
    if (ZoneWayLength((work)->mControl->mPlace, (work)->mGoal.mPlace) > 48) {                   \
        pace = 7;                                                                               \
        if (gState->x13e_ == 2) {                                                               \
            pace = 8;                                                                           \
        }                                                                                       \
        (work)->mActs->xf4e_ = pace;                                                            \
    } else {                                                                                    \
        pace = 0;                                                                               \
        if (gState->x13e_ == 2) {                                                               \
            pace = 5;                                                                           \
        }                                                                                       \
        (work)->mActs->xf4e_ = pace;                                                            \
    }                                                                                           \
    (work)->mLookColor = 3;                                                                     \
    fn_7F16DD8C(work)

void fn_7F146A0C(WatcherWork* work) {
    BEGIN(work, kStepHear);
}

/* The same for one who may not leave his post (a guess). */
void fn_7F146B8C(WatcherWork* work) {
    BEGIN(work, kStepHearDoor);
}
