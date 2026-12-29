#include "Engine/GameState.h"
#include "Game/Body.h"
#include "Game/Control.h"
#include "Game/Effects.h"
#include "Game/Ground.h"
#include "Game/GuardTools.h"
#include "Game/Items.h"
#include "Game/Map.h"
#include "Game/Snake.h"
#include "Game/Spots.h"
#include "Game/Status.h"
#include "Game/Watcher.h"

/* What a guard notices in a frame: Snake, a part of him, spots, other guards. All of it goes into work->mNoticed. */

enum {                              /* WatcherWork.mNoticed; the names are guesses */
    kNoticedNoise = 1,              /* 5, 6, 8, 9 of WatcherSquad.mNoise */
    kNoticedTrace = 0x10,           /* he saw Snake a frame ago, who is out of sight now */
    kNoticedHeld = 0x40,            /* work->x2d8_, a guard whom Snake holds or the like */
    kNoticedLying = 0x80,           /* work->x278_, the name of somebody who lies there */
    kNoticedAlarm = 0x200,          /* mNoise 3, */
    kNoticedNoise10 = 0x800,        /* 10 */
    kNoticedNoise11 = 0x1000,       /* and 11 */
    kNoticedLight = 0x2000,         /* Snake aims this way (or stands in sight), and fn_7F24BF10 says so */
    kNoticedPart = 0x4000,          /* a part of Snake, for 16 frames */
    kNoticedCommonSpot = 0x8000,    /* work->mSpotSeen */
    kNoticedSpot = 0x10000,         /* work->x262_ of the list x264_ */
    kNoticedNear = 0x20000,         /* Snake is close, though hidden */
    kNoticedReport = 0x40000,       /* another guard doesn't answer */
    kNoticedFlags = 0x200000,       /* from WatcherActs.mFlags */
    kNoticedBox = 0x400000,         /* it is Snake who is in the box */
    kNoticedAny = 0x2000000,        /* held or lying, with kSeesAll */
    kNoticedTouch = 0x4000000       /* Snake is where he is */
};

enum { kSeesAll = 0x8000000 };      /* WatcherWork.x32c_: the length of his look doesn't count */

enum { kSeesNothing = 0, kSeesWall = 1, kSeesFar = 2, kSeesHim = 3 };       /* WatcherThing.mSeen */

enum { kSpotGone = 0x10000000, kStanceBox = 15, kItemBox = 6 };        /* the box is a guess */

#define ABS(x) ((x) >= 0.0f ? (x) : -(x))

extern const Vec4 lbl_805809D4[4];  /* points of Snake that can be seen, */

s32 fn_7F24BF10(void);              /* not 0: something of Snake's gun is on (a guess: its laser) */

static void SenseAlarm(WatcherWork* work) {
    if (fn_7F16F2C0(work) == 3) {
        work->mNoticed |= kNoticedAlarm;
    }
}

static void SenseNoise(WatcherWork* work) {
    switch (fn_7F16F2C0(work)) {
    case 5:
    case 6:
    case 8:
    case 9:
        work->mNoticed |= kNoticedNoise;
        break;
    case 10:
        work->mNoticed |= kNoticedNoise10;
        break;
    case 11:
        work->mNoticed |= kNoticedNoise11;
        break;
    case 7:
        break;
    }
}

static void SenseCommonSpot(WatcherWork* work) {
    Spot* spot;
    s32 distance;
    s32 yaw;

    if (gCommonSpots.mFirst == NULL) {
        return;
    }
    for (spot = gCommonSpots.mFirst; spot != NULL; spot = spot->mNext) {
        if (spot->mValue & (kSpotGone | 1)) {
            continue;
        }
        if (fn_7F1298E4(work, (WatcherNoise*)spot, &distance, &yaw)) {
            work->mNoticed |= kNoticedCommonSpot;
            work->mSpotSeen = spot->mNumber;
            return;
        }
    }
}

static void SenseSpot(WatcherWork* work) {
    SpotList* list;
    Spot* spot;
    s32 distance;
    s32 yaw;

    if (work->x254_ & 0x10000) {
        return;
    }
    if (gSpotLists.mFirst == NULL) {
        return;
    }
    for (list = gSpotLists.mFirst; list != NULL; list = list->mNext) {
        if (!(list->mValue & 0x18) || (list->mValue & kSpotGone)) {
            continue;
        }
        for (spot = list->mFirst; spot != NULL; spot = spot->mNext) {
            if (spot->mValue & kSpotGone) {
                continue;
            }
            if (fn_7F1298E4(work, (WatcherNoise*)spot, &distance, &yaw)) {
                work->mNoticed |= kNoticedSpot;
                work->x264_ = list->mNumber;
                work->x262_ = spot->mNumber;
                return;
            }
        }
    }
}

static void SenseHeldGuard(WatcherWork* work) {
    WatcherWork* other = fn_7F16F504(work);

    if (other == NULL) {
        return;
    }
    if (work->x32c_ & kSeesAll) {
        if (!(other->x324_ & 0x4000) && (other->mActs->mFlags & 0x4000)) {
            work->mNoticed |= kNoticedAny;
            work->x2d8_ = other;
        }
    } else {
        work->mNoticed |= kNoticedHeld;
        work->x2d8_ = other;
    }
}

static void SenseLying(WatcherWork* work) {
    s32 name;

    if (work->x254_ & 0x80) {
        return;
    }
    name = fn_7F16F5E0(work);
    if (name >= 0) {
        work->mNoticed |= kNoticedLying;
        if (work->x32c_ & kSeesAll) {
            work->mNoticed |= kNoticedAny;
        }
        work->x278_ = name;
    }
}

static void SenseLight(WatcherWork* work) {
    if (!fn_7F24BF10()) {
        return;
    }
    if (work->mSnake.mDistance >= work->mLookLength * 3) {
        return;
    }
    if (work->mSnake.mDistance < work->mLookLength * 2
        && fn_7F1743E8((work->mSnake.x18_ + 0x800) & 0xFFF, gSnakeControl->mRotation.y) < 0x200) {
        if (!fn_7F129B3C(work->mControl->mMap, work->mSnake.mAt, &work->mControl->mPosition)) {
            work->mNoticed |= kNoticedLight;
        }
    } else if (fn_7F1743E8(work->mLookYaw, work->mSnake.x18_) < work->mLookWidth) {
        if (!fn_7F129B3C(work->mControl->mMap, work->mSnake.mAt, &work->mControl->mPosition)) {
            work->mNoticed |= kNoticedLight;
        }
    }
}

/* Snake is where he is; in a box that counts only without x138_'s bit. */
static void SenseTouch(WatcherWork* work) {
    Vec4 part;
    Vec4 at;

    if (work->mActs->mFlags & 0x8800000000LL) {
        work->mNoticed |= kNoticedFlags;
    }
    if (SnakeItemInUse() != kItemBox || !(gState->x138_ & 0x40)) {
        if (fn_7F12D434(&work->mControl->mPosition, &gSnakePosition, 250, 1500, 250)) {
            work->mNoticed |= kNoticedTouch;
        }
    }
    if (gSnakeStatus & 0x20) {
        at = work->mControl->mPosition;
        at.y = work->mControl->mGround;
        MatrixReadPlace(&SnakeActorPtr->mObject->mParts[12].mMatrix, &part);
        if (fn_7F12D434(&at, &part, 250, 250, 250)) {
            work->mNoticed |= kNoticedTouch;
        }
        MatrixReadPlace(&SnakeActorPtr->mObject->mParts[18].mMatrix, &part);
        if (fn_7F12D434(&at, &part, 250, 250, 250)) {
            work->mNoticed |= kNoticedTouch;
        }
    }
}

/* How much higher the first one's zone is. */
static f32 ZoneAbove(s32 place1, s32 place2) {
    MapZone* zone1 = fn_7F1328C4(place1);
    MapZone* zone2 = fn_7F1328C4(place2);

    return zone1->y - zone2->y;
}

static u32 BitsWithout(u32 bits, s32 number);

/* Snake himself is hidden, but one of his parts or points can be seen. */
static void SenseParts(WatcherWork* work) {
    WatcherThing thing;
    Vec4 at;
    u32 isSeen = 0;
    s32 zone;
    s32 map;
    u32 parts;
    s32 number;
    s32 next;
    u32 i;

    if (work->mSnake.mAt == &lbl_80580A90 && (u32)gSnakeControl->mMap == work->mControl->mMap
        && (SnakeItemInUse() != kItemBox || !(gState->x138_ & 0x40)) && !(gSnakeStatus & 0x1000)) {
        zone = PlaceZone(gSnakeControl->mPlace);
        PlaceZone(work->mControl->mPlace);
        map = work->mControl->mMap;
        parts = lbl_80580A8C;
        if (work->mSnake.mSeen == kSeesWall) {
            while (parts != 0) {
                number = MapNumber(parts);
                MatrixReadPlace(&SnakeActorPtr->mObject->mParts[number].mMatrix, &at);
                next = fn_7F129784(&at, zone, map);
                if (next >= 0) {
                    if (!fn_7F1328E4(work->mControl->mPlace, fn_7F0337D4(map, next, next))
                        && !fn_7F129B3C(work->mControl->mMap, &at, &work->mControl->mPosition)) {
                        isSeen = 1;
                        goto end;
                    }
                } else if (!fn_7F129B3C(work->mControl->mMap, &at, &work->mControl->mPosition)) {
                    isSeen = 1;
                    goto end;
                }
                parts = BitsWithout(parts, number);
            }
        }
        if (work->mSnake.mSeen < kSeesFar) {
            for (i = lbl_80580A14; i-- != 0;) {
                at = lbl_805809D4[i];
                if (work->mSnake.mSeen != kSeesWall) {
                    fn_7F130060(&thing, &at, &gSnakeControl->mMap, 0, &gSnakeControl->mMap);
                    fn_7F12C12C(work, &thing);
                    if (work->mSquad->mFlags & 0x800000) {
                        thing.mSeen = kSeesNothing;
                    }
                    if (thing.mSeen != kSeesHim || thing.mDistance > work->mLookLength) {
                        break;
                    }
                }
                next = fn_7F129784(&at, zone, map);
                if (next >= 0) {
                    if (!fn_7F1328E4(work->mControl->mPlace, fn_7F0337D4(map, next, next))) {
                        if (ABS(ZoneAbove(work->mControl->mPlace, fn_7F0337D4(map, next, next))) > 1500.0f) {
                            if (!fn_7F129B3C(work->mControl->mMap, &at, &work->mControl->mPosition)) {
                                isSeen = 1;
                                break;
                            }
                        } else {
                            isSeen = 1;
                            break;
                        }
                    }
                } else if (!fn_7F129B3C(work->mControl->mMap, &at, &work->mControl->mPosition)) {
                    isSeen = 1;
                    break;
                }
            }
        }
    }
end:
    if (isSeen) {
        if (++work->mSeesPartTime > 10000) {
            work->mSeesPartTime = 10000;
        }
        if (work->mSeesPartTime > 16) {
            work->mNoticed |= kNoticedPart;
        }
    } else {
        work->mSeesPartTime = 0;
    }
}

static u32 BitsWithout(u32 bits, s32 number) {
    bits &= ~MapBit(number);
    return bits;
}

static void SenseNear(WatcherWork* work) {
    if (!(gSnakeStatus & 0x4000)) {
        return;
    }
    if (gSnakeStatus & 0x40000) {
        return;
    }
    if (gSnakeStatus & 0x400000000000000LL) {
        return;
    }
    if (gSnakeStatus & 0x2000) {
        return;
    }
    work->mSnake.mSeen = kSeesNothing;
    if (work->x32c_ & kSeesAll) {
        return;
    }
    if (fn_7F12D434(&work->mControl->mPosition, &gSnakePosition, 1200, 1500, 1200)
        && !fn_7F129B6C(work->mControl->mMap, &gSnakePosition, &work->mControl->mPosition)
        && ABS(work->mControl->mGround - gSnakeControl->mGround) < 900.0f) {
        if (fn_7F1743E8(work->mControl->mRotation.y, work->mSnake.x18_) < 200) {
            work->mNoticed |= kNoticedNear;
            return;
        }
        if (fn_7F12D434(&work->mControl->mPosition, &gSnakePosition, 800, 1500, 800)) {
            work->mNoticed |= kNoticedNear;
            return;
        }
    }
    if (work->mSnake.mSeenLast >= kSeesFar) {
        if (gSnakeStatus & 0x80000000000LL) {
            work->mNoticed |= kNoticedTrace;
        } else if (gState->x13e_ == 2 && (gGameStatus & 2) && !(gSnakeStatus & 0x40000000000000LL)) {
            work->mNoticed |= kNoticedTrace;
        }
    }
}

static void SenseHidden(WatcherWork* work) {
    if (!(fn_7F16E37C() & 1) && (gSnakeStatus & 0x4000) && work->mSnake.mSeen >= kSeesFar && !(gSnakeStatus & 0x40000)
        && !(gSnakeStatus & 0x400000000000000LL) && !(gSnakeStatus & 0x2000) && !(gSnakeStatus & 0x80000000000LL)) {
        work->mSnake.mSeen = kSeesNothing;
    }
}

/* Snake is in the box: it hides him, if nothing gives him away. */
static void SenseBox(WatcherWork* work) {
    if (SnakeItemInUse() != kItemBox) {
        return;
    }
    if (work->x324_ & 0x800) {
        return;
    }
    if (work->x324_ & 1) {
        return;
    }
    if (!(gState->x138_ & 0x40)) {
        return;
    }
    if (gSnakeStatus & 0x800020000LL) {
        return;
    }
    if (work->mNoticed & kNoticedHeld) {
        if (fn_7F12AAE8(work->x2d8_)) {
            return;
        }
        if (!(work->x2d8_->mActs->mFlags & 0x4000000000000LL) && (work->x2d8_->x324_ & 0x800)) {
            return;
        }
    }
    if (fn_7F170398() & 0x10) {
        if (work->mSnake.mSeen == kSeesHim) {
            if ((gSnakeStatus & 0x1000000) || (gSnakeStatus & 0x1000)) {
                return;
            }
            if ((gSnakeStatus & 0x10000000000830LL) || SnakeStatus(0, 0x8000000000000C20LL)) {
                return;
            }
            if (SnakeStance() == kStanceBox && work->mSnake.mDistance > work->mSnake.mNear / 2) {
                work->mNoticed |= kNoticedBox;
                work->mSnake.mSeen = kSeesNothing;
            }
            return;
        }
    } else {
        if (work->mSnake.mSeen == kSeesHim) {
            if (SnakeStance() != kStanceBox || (gSnakeStatus & 0x1000000) || (gSnakeStatus & 0x1000)) {
                if (work->mSnake.mDistance > work->mSnake.mNear / 2) {
                    work->mNoticed |= kNoticedBox;
                    work->mSnake.mSeen = kSeesNothing;
                }
                return;
            }
            if ((gSnakeStatus & 0x10000000000030LL) || SnakeStatus(0, 0x8000000000000C20LL)
                || (SnakeStance() == kStanceBox && (gSnakeStatus & 0x800))) {
                work->mNoticed |= kNoticedBox;
                work->mSnake.mSeen = kSeesNothing;
                return;
            }
        }
        if (work->x324_ & 0x40) {
            work->x324_ &= ~0x40;
            work->mNoticed |= kNoticedBox;
            return;
        }
    }
    work->mSnake.mSeen = kSeesNothing;
}

static void SenseReport(WatcherWork* work) {
    s32 name = fn_7F16E7C4();

    if (name >= 0 && name != work->x138_) {
        work->mNoticed |= kNoticedReport;
    }
}

void fn_7F1342B0(WatcherWork* work) {
    work->mNoticed = 0;
    if (work->mSquad->mFlags & 0x800000) {
        return;
    }
    if (fn_7F170398() & 0x4000) {
        return;
    }
    if (work->mActs->mFlags & 8) {
        return;
    }
    if (!(work->mActs->mFlags & 0x100000000000LL)) {
        SenseNoise(work);
    }
    if (gState->x13e_ == 1) {
        SenseHidden(work);
        return;
    }
    SenseReport(work);
    if (!(work->mActs->mFlags & 0x100000000000LL)) {
        SenseAlarm(work);
        SenseCommonSpot(work);
        SenseSpot(work);
        SenseHeldGuard(work);
        SenseLying(work);
        SenseLight(work);
        SenseTouch(work);
        SenseParts(work);
        SenseNear(work);
        SenseBox(work);
    }
}
