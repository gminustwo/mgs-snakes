#include "Game/WatcherList.h"
#include "Game/Watcher.h"

/* Two lists: the guards that lie on the ground, and what is left of those that won't get up. */

typedef struct WatcherLists {
    WatcherLies* mFirst;            /* 0x00 */
    WatcherLies* mLast;             /* 0x04 */
    s32 mCount;                     /* 0x08 */
    s32 mSerial;                    /* 0x0C */
    u64 mNumbers;                   /* 0x10  bits: taken */
    WatcherRemains* mFirstRemains;  /* 0x18 */
    WatcherRemains* mLastRemains;   /* 0x1C */
    s32 mRemainsCount;              /* 0x20 */
    s32 mRemainsSerial;             /* 0x24 */
} WatcherLists;
CHECK_SIZEOF(WatcherLists, 0x28);

extern WatcherLists gWatcherLists;  /* 80570A80 */

void WatcherListsInit(void) {
    gWatcherLists.mFirst = NULL;
    gWatcherLists.mLast = NULL;
    gWatcherLists.mCount = 0;
    gWatcherLists.mSerial = 0;
    gWatcherLists.mFirstRemains = NULL;
    gWatcherLists.mLastRemains = NULL;
    gWatcherLists.mRemainsCount = 0;
    gWatcherLists.mRemainsSerial = 0;
    gWatcherLists.mNumbers = 0;
}

s32 WatcherNumberTake(void) {
    s32 number;

    for (number = 0; number < 64; number++) {
        u64 bit = 1ULL << number;

        if (!(gWatcherLists.mNumbers & bit)) {
            gWatcherLists.mNumbers |= bit;
            return number;
        }
    }
    return number;
}

void WatcherNumberFree(s32 number) {
    gWatcherLists.mNumbers &= ~(1ULL << number);
}

s32 WatcherLiesCount(void) {
    return gWatcherLists.mCount;
}

s32 WatcherRemainsCount(void) {
    return gWatcherLists.mRemainsCount;
}

WatcherLies* WatcherLiesFirst(void) {
    return gWatcherLists.mFirst;
}

void WatcherLiesSet(WatcherLies* lies, Control* control, s32* place, s32 name, WatcherWork* work) {
    lies->mControl = control;
    lies->mPlace = place;
    lies->mSerial = gWatcherLists.mSerial++;
    lies->mName = name;
    lies->mTime = 0;
    lies->mFlags = 0;
    lies->mWork = work;
    lies->mPrev = NULL;
    lies->mNext = NULL;
}

void WatcherLiesAdd(WatcherLies* lies) {
    if (gWatcherLists.mFirst == NULL) {
        gWatcherLists.mFirst = lies;
    }
    lies->mPrev = gWatcherLists.mLast;
    if (lies->mPrev != NULL) {
        lies->mPrev->mNext = lies;
    }
    lies->mNext = NULL;
    gWatcherLists.mLast = lies;
    gWatcherLists.mCount++;
}

static void WatcherLiesUnlink(WatcherLies* lies) {
    if (lies->mPrev != NULL) {
        lies->mPrev->mNext = lies->mNext;
    } else {
        gWatcherLists.mFirst = lies->mNext;
    }
    if (lies->mNext != NULL) {
        lies->mNext->mPrev = lies->mPrev;
    } else {
        gWatcherLists.mLast = lies->mPrev;
    }
    gWatcherLists.mCount--;
}

void WatcherLiesRemove(WatcherLies* lies) {
    WatcherLies* at;

    for (at = gWatcherLists.mFirst; at != NULL; at = at->mNext) {
        if (at == lies) {
            WatcherLiesUnlink(lies);
            return;
        }
    }
}

s32 fn_7F1217EC(WatcherWork* work) {
    WatcherThing sight;
    WatcherLies* lies;

    for (lies = gWatcherLists.mFirst; lies != NULL; lies = lies->mNext) {
        fn_7F130060(&sight, &lies->mControl->mPosition, lies->mPlace, 0, &lies->mControl->mMap);
        fn_7F12C780(work, &sight, work->mControl->mMap | lies->mControl->mMap);
        if (sight.mSeen == 3 && !(lies->mFlags & kLiesIsFound)) {
            if (work->x32c_ & 0x8000000 || sight.mDistance < work->mLookLength) {
                return lies->mName;
            }
        }
    }
    return -1;
}

WatcherLies* WatcherLiesFind(s32 name) {
    WatcherLies* lies;

    for (lies = gWatcherLists.mFirst; lies != NULL; lies = lies->mNext) {
        if (lies->mName == name) {
            return lies;
        }
    }
    return NULL;
}

s32 WatcherLiesCountAgain(void) {
    WatcherLies* lies;
    s32 count = 0;

    for (lies = gWatcherLists.mFirst; lies != NULL; lies = lies->mNext) {
        count++;
    }
    return count;
}

s32 WatcherLiesEndOne(void) {
    WatcherLies* lies;

    for (lies = gWatcherLists.mFirst; lies != NULL; lies = lies->mNext) {
        if (lies->mFlags & kLiesIsSeen) {
            lies->mFlags |= kLiesEnds;
            return 1;
        }
    }
    return 0;
}

WatcherWork* WatcherLiesSeen(void) {
    WatcherLies* lies;

    for (lies = gWatcherLists.mFirst; lies != NULL; lies = lies->mNext) {
        if (lies->mFlags & kLiesIsSeen) {
            return lies->mWork;
        }
    }
    return NULL;
}

void WatcherRemainsSet(WatcherRemains* remains, Vec4* position) {
    remains->mPosition = *position;
    remains->mSerial = gWatcherLists.mRemainsSerial++;
    remains->mPrev = NULL;
    remains->mNext = NULL;
}

void WatcherRemainsAdd(WatcherRemains* remains) {
    if (gWatcherLists.mFirstRemains == NULL) {
        gWatcherLists.mFirstRemains = remains;
    }
    remains->mPrev = gWatcherLists.mLastRemains;
    if (remains->mPrev != NULL) {
        remains->mPrev->mNext = remains;
    }
    remains->mNext = NULL;
    gWatcherLists.mLastRemains = remains;
    gWatcherLists.mRemainsCount++;
}

static void WatcherRemainsUnlink(WatcherRemains* remains) {
    if (remains->mPrev != NULL) {
        remains->mPrev->mNext = remains->mNext;
    } else {
        gWatcherLists.mFirstRemains = remains->mNext;
    }
    if (remains->mNext != NULL) {
        remains->mNext->mPrev = remains->mPrev;
    } else {
        gWatcherLists.mLastRemains = remains->mPrev;
    }
    gWatcherLists.mRemainsCount--;
}

void WatcherRemainsRemove(WatcherRemains* remains) {
    WatcherRemains* at;

    for (at = gWatcherLists.mFirstRemains; at != NULL; at = at->mNext) {
        if (at == remains) {
            WatcherRemainsUnlink(remains);
            return;
        }
    }
}
