#include "Game/EventTrap.h"
#include "Game/BoxWatch.h"
#include "Engine/Memory.h"
#include "Engine/Pad.h"
#include "Engine/Vector.h"
#include "Game/Control.h"
#include "Game/GameTask.h"
#include "Game/Items.h"
#include "Game/Status.h"

enum { kTraps = 512, kHeld = 24 };

#define NAME(hash) ((hash) & 0xFFFFFF)          /* without the byte for the language or a number */
#define APART(hash) ((hash) & 0xFF000000)

u16 gButtonBits[kButtons] = {
    0x20, 0x80, 0x40, 0x10, 0x1000, 0x4000, 0x8000, 0x2000, 4, 1, 8, 2, 0x200, 0x400, 0x800, 0x100
};

/* SnakeStatus' bits for each stance a trap can ask for. Those with the highest bit are found in its second word. */
#define SECOND 0x8000000000000000ULL
u64 gStanceBits[18] = {
    0x80000000, 0x10, 0x20, 1, 0x40, 0x1000, 0x2000, 0x80, 0x20000000, 0x10000, 0x20000, 0x200000000000ULL,
    0x40000000000ULL, 0x10000000000000ULL, 2, 0x4000, 0x1000000000000000ULL, SECOND | 1
};
#define STANDS 0x80000000                       /* set here if none of those is */

/* Those that held the watch before an event, and don't any more. */
static EventTrap* sLeft[kHeld];             /* 80562B70 */
static s32 sLeftCount;                      /* 80562BD0 */
static EventTrap* sBefore[kHeld];           /* 80562BD4 */
static s32 sBeforeCount;                    /* 80562C34 */
static char* sPlaces[kTraps];               /* 80562C38  each trap's place in the script */
static EventTrap sTraps[kTraps];            /* 80563440  those with the same box stand together */
static s32 sTrapCount;                      /* 8056B440 */

static void HeldCopy(BoxWatch* watch);

/* Takes those out that let go. */
static void HeldUpdate(BoxWatch* watch) {
    EventTrap** before;
    EventTrap** left;
    s32 i, j, isLeft, count;

    HeldCopy(watch);
    count = 0;
    before = sBefore;
    for (i = sBeforeCount; i > 0; i--) {
        isLeft = 0;
        left = sLeft;
        for (j = sLeftCount; j > 0; j--) {
            if (*before == *left++) {
                isLeft = 1;
                break;
            }
        }
        if (!isLeft) {
            watch->mTraps[count] = *before;
            count++;
        }
        before++;
    }
    watch->mTrapCount = count;
}

static void HeldCopy(BoxWatch* watch) {
    EventTrap** from = watch->mTraps;
    EventTrap** to = sBefore;
    s32 i;

    sBeforeCount = watch->mTrapCount;
    for (i = watch->mTrapCount; i > 0; i--) {
        *to++ = *from++;
    }
}

static s32 HeldBefore(EventTrap* trap) {
    EventTrap** before = sBefore;
    s32 i;

    for (i = sBeforeCount; i > 0; i--) {
        if (*before++ == trap) {
            return 1;
        }
    }
    return 0;
}

static void LeftAdd(EventTrap* trap) {
    EventTrap** left = sLeft;
    s32 i;

    for (i = sLeftCount; i > 0; i--) {
        if (*left++ == trap) {
            return;
        }
    }
    *left = trap;
    sLeftCount++;
}

/* Returns how many there are now. */
static s32 HeldAdd(EventTrap** traps, s32 count, EventTrap* trap) {
    s32 i;

    for (i = count; i > 0; i--) {
        if (*traps++ == trap) {
            return count;
        }
    }
    *traps = trap;
    return count + 1;
}

/* With "a" the trap's lists belong together: one place of all of them has to fit. */
static s32 TrapFitsTogether(EventTrap* trap, BoxWatch* watch, u32 map, s32 conditions) {
    s32 i;
    s32 count;
    s32 result;
    u64 status2;
    u64 status;
    s32 isSnake;
    s32 n;

    if (conditions & kTrapDirection) {
        count = trap->mDirections;
    } else if (conditions & kTrapButton) {
        count = trap->mButtons[0];
    } else if (conditions & kTrapStance) {
        count = trap->mStances[0];
    } else if (conditions & kTrapItem) {
        count = trap->mItems[0];
    } else if (conditions & kTrapWeapon) {
        count = trap->mWeapons[0];
    } else {
        return 0;
    }
    result = 0;
    isSnake = (gSnakeControl != NULL && watch->mName == gSnakeControl->mName) != 0;
    status = SnakeStatus(ALL_STANCES, 0);
    if (status == 0) {
        status |= STANDS;
    }
    status2 = SnakeStatus(0, SECOND | 1);
    for (n = 0, i = 1; n < count; n++, i++) {
        if (isSnake && (conditions & kTrapDirection) && trap->mDirection[i - 1] >= 0 &&
            AngleBetween(trap->mDirection[i - 1], gSnakeControl->mRotation.y & 0xFFF) > trap->mRange[i - 1]) {
            continue;
        }
        if (isSnake && (conditions & kTrapButton) && trap->mButtons[i] >= 0 &&
            ((u64)gButtonBits[trap->mButtons[i]] & gPads[trap->mHold].mPressed) == 0) {
            continue;
        }
        if (isSnake && (conditions & kTrapStance) && trap->mStances[i] >= 0) {
            u64 bits = gStanceBits[trap->mStances[i]];

            if (bits & SECOND) {
                if ((status2 & bits) == 0) {
                    continue;
                }
            } else {
                if ((status & bits) == 0) {
                    continue;
                }
            }
        }
        if (isSnake && (conditions & kTrapItem) && trap->mItems[i] >= 0 &&
            SnakeItemInUse() != (s64)trap->mItems[i]) {
            continue;
        }
        if (isSnake && (conditions & kTrapWeapon) && trap->mWeapons[i] >= 0 &&
            SnakeStance() != (s64)trap->mWeapons[i]) {
            continue;
        }
        if ((conditions & kTrapLength) && trap->mLength != gState->x13e_) {
            continue;
        }
        result = 1;
        break;
    }
    return result;
}

/* Whether everything else the trap asks for is so. */
static s32 TrapFits(EventTrap* trap, BoxWatch* watch, u32 map) {
    s32 i;
    s32 isSnake;
    s32 conditions;
    s32 count;

    if ((trap->mMap & map) == 0) {
        return 0;
    }
    if ((trap->mOptions & kTrapOnce) && (watch->mFlags & kWatchNotOnce)) {
        return 0;
    }
    if (!(trap->mOptions & kTrapOnce) && (watch->mFlags & kWatchOnlyOnce)) {
        return 0;
    }
    if (!(trap->mOptions & kTrapOption4) && (watch->mFlags & kWatchOption4) &&
        (!(watch->mFlags & kWatchOption8) || !(trap->mOptions & kTrapOption8))) {
        return 0;
    }
    if ((trap->mOptions & kTrapOption4) && !(watch->mFlags & kWatchOption4)) {
        return 0;
    }
    conditions = trap->mConditions;
    isSnake = (gSnakeControl != NULL && watch->mName == gSnakeControl->mName) != 0;
    if (conditions & kTrapA) {
        return TrapFitsTogether(trap, watch, map, conditions);
    }
    if (conditions & kTrapDirection) {
        s32 facing;

        facing = gSnakeControl->mRotation.y & 0xFFF;
        count = trap->mDirections;

        for (i = 0; i < count; i++) {
            if (AngleBetween(trap->mDirection[i], facing) <= trap->mRange[i]) {
                break;
            }
        }
        if (i == count) {
            return 0;
        }
    }
    if (isSnake && (conditions & kTrapButton)) {
        u32 bits;
        s32 count;

        if (SnakeStatus(0x20000000000ULL, 0) != 0) {
            return 0;
        }
        count = trap->mButtons[0];
        bits = 0;
        for (i = 0; i < count; i++) {
            bits |= gButtonBits[trap->mButtons[i + 1]];
        }
        if ((bits & gPads[trap->mHold].mPressed) == 0) {
            return 0;
        }
    }
    if (isSnake && (conditions & kTrapStance)) {
        s32 count;
        u64 status2;
        u64 wanted;
        u64 wanted2;
        u64 status;

        status = SnakeStatus(ALL_STANCES, 0);
        if (status == 0) {
            status |= STANDS;
        }
        status2 = SnakeStatus(0, SECOND | 1);
        count = trap->mStances[0];
        wanted2 = 0;
        wanted = 0;
        for (i = 0; i < count; i++) {
            u64 bits = gStanceBits[trap->mStances[i + 1]];

            if (bits & SECOND) {
                wanted2 |= bits;
            }
            if (!(bits & SECOND)) {
                wanted |= bits;
            }
        }
        if ((wanted & status) == 0 && (wanted2 & status2) == 0) {
            return 0;
        }
    }
    if (isSnake && (conditions & kTrapItem)) {
        s32 i;
        s32 item = SnakeItemInUse();
        count = trap->mItems[0];

        for (i = 0; i < count; i++) {
            if (item == trap->mItems[i + 1]) {
                break;
            }
        }
        if (i == count) {
            return 0;
        }
    }
    if (isSnake && (conditions & kTrapWeapon)) {
        s32 weapon = SnakeStance();
        s32 i;
        count = trap->mWeapons[0];

        for (i = 0; i < count; i++) {
            if (weapon == trap->mWeapons[i + 1]) {
                break;
            }
        }
        if (i == count) {
            return 0;
        }
    }
    if ((conditions & kTrapLength) && trap->mLength != gState->x13e_) {
        return 0;
    }
    return 1;
}

static void TrapRun(EventTrap* trap, BoxWatch* watch, s32 event, s32 isStillThere) {
    ScriptArgs args;
    s32 values[7];
    s32* value = values;

    *value++ = watch->mBox;
    *value++ = watch->mName;
    *value++ = event;
    *value++ = watch->mPosition->x;
    *value++ = watch->mPosition->y;
    *value++ = watch->mPosition->z;
    *value++ = isStillThere;
    args.mCount = 7;
    args.mValues = values;
    if (trap->mOptions & kTrapCalls) {
        GameScriptCallInPlay((s32)trap->mCode, &args);
    } else {
        GameScriptRunInPlay(trap->mCode, &args);
    }
}

#define ISNT(wanted, name) (!APART(wanted) ? (wanted) != NAME(name) : (wanted) != (name))

s32 TrapsEvent(u32 map, BoxWatch* watch, s32 event) {
    s32 count, i, isFound;
    u32 its, name;
    s32 isSnake;
    EventTrap* trap;

    sLeftCount = 0;
    HeldCopy(watch);
    name = watch->mName;
    count = sTrapCount;
    its = name;
    isFound = 0;
    trap = sTraps;
    if ((watch->mFlags & kWatchOption8) && gSnakeControl != NULL) {
        isSnake = 1;
    } else {
        isSnake = 0;
    }
    for (i = 0; i < count; i++, trap++) {
        if (isSnake) {
            if (trap->mOptions & kTrapOption8) {
                its = gSnakeControl->mName;
            } else {
                its = name;
            }
            isFound = 0;
        }
        if (NAME(trap->mName) != NAME(watch->mBox)) {
            if (isFound) {
                break;
            }
            continue;
        }
        if (APART(trap->mName) && trap->mName != watch->mBox) {
            continue;
        }
        isFound = 1;
        if (trap->mEvent != kEventAny && ISNT(trap->mEvent, its)) {
            continue;
        }
        switch (event) {
        case kEventEnter:
            if (!HeldBefore(trap) && TrapFits(trap, watch, map)) {
                watch->mTrapCount = HeldAdd(watch->mTraps, watch->mTrapCount, trap);
                if (trap->mMessage != kEventLeave) {
                    TrapRun(trap, watch, kEventEnter, 0);
                }
            }
            break;
        case kEventLeave:
            if (HeldBefore(trap)) {
                LeftAdd(trap);
                if (trap->mMessage == kEventAny || trap->mMessage == kEventAll || trap->mMessage == kEventLeave) {
                    TrapRun(trap, watch, kEventLeave, 0);
                }
            }
            break;
        case kEventInside:
            if (TrapFits(trap, watch, map)) {
                if (!HeldBefore(trap)) {
                    watch->mTrapCount = HeldAdd(watch->mTraps, watch->mTrapCount, trap);
                    if (trap->mMessage != kEventLeave) {
                        TrapRun(trap, watch, kEventEnter, 0);
                    }
                } else if (trap->mMessage == kEventInside || trap->mMessage == kEventAll) {
                    TrapRun(trap, watch, kEventInside, 0);
                }
            } else if (HeldBefore(trap)) {
                LeftAdd(trap);
                if (trap->mMessage == kEventLeave || trap->mMessage == kEventAll || trap->mMessage == kEventAny) {
                    TrapRun(trap, watch, kEventLeave, 1);
                }
            }
            break;
        }
    }
    HeldUpdate(watch);
    watch->mName = name;
    return 1;
}

void BoxWatchInit(BoxWatch* self, u32 name, Vec4* position, Angles* rotation) {
    MemClear(self, sizeof(BoxWatch));
    self->mName = name;
    self->mBox = 0;
    self->mTrapCount = 0;
    self->mCount = 0;
    self->mFlags = kWatchNotOnce;
    self->mPosition = position;
    self->mRotation = rotation;
}

void fn_7F0FFD60(EventTrap* trap, char* at) {
    s32 count = sTrapCount;
    s32 i, j, isFound;
    char** toPlace;
    EventTrap* to;

    /* It looks one place too far: at the one behind the last, never at the first. */
    toPlace = &sPlaces[count];
    to = &sTraps[count];
    for (i = count; i > 0; i--) {
        if (*toPlace == at && trap->mName == to->mName && trap->mMap == to->mMap && trap->mMessage == to->mMessage &&
            trap->mEvent == to->mEvent) {
            return;
        }
        toPlace--;
        to--;
    }
    isFound = 0;
    for (i = sTrapCount; i > 0; i--) {
        if (NAME(trap->mName) == NAME(sTraps[i - 1].mName)) {
            isFound = 1;
            break;
        }
    }
    if (!isFound) {
        sTraps[count] = *trap;
        sPlaces[count] = at;
    } else {
        for (j = sTrapCount; j > i; j--) {
            sTraps[j] = sTraps[j - 1];
            sPlaces[j] = sPlaces[j - 1];
        }
        sTraps[i] = *trap;
        sPlaces[i] = at;
    }
    sTrapCount++;
}

void TrapsClear(void) {
    s32 i;

    sTrapCount = 0;
    for (i = 0; i < kTraps; i++) {
        sTraps[i].mName = 0;
        sPlaces[i] = NULL;
    }
}

s32 TrapsRemoveCommand(char* at) {
    EventTrap* from;
    s32 left;
    s32 count;
    char** fromPlace;

    count = sTrapCount;
    ScriptFind('n');
    while (ScriptMore() != NULL) {
        s32 i;
        EventTrap* to;
        u32 name;
        char** toPlace;
        s32 isApart;

        from = sTraps;
        fromPlace = sPlaces;
        left = 0;
        name = ScriptNextNumber();
        isApart = APART(name) != 0;
        to = sTraps;
        toPlace = sPlaces;
        for (i = 0; i < count; i++) {
            if (!((isApart && name == from->mName) || (!isApart && name == NAME(from->mName)))) {
                left++;
                *to++ = *from;
                *toPlace++ = *fromPlace;
            }
            from++;
            fromPlace++;
        }
        count = left;
    }
    sTrapCount = count;
    return 0;
}
