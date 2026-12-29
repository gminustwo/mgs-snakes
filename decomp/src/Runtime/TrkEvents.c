#include "Runtime/Trk.h"
#include "Runtime/TrkVectors.h"

/* What the debugger still has to see to: two events at most. */

enum { kEvents = 2, kFirstId = 0x100 };

typedef struct TrkEventQueue {
    u32 mLock;
    s32 mCount;
    s32 mFirst;                     /* 0x08 */
    TrkEvent mEvents[kEvents];      /* 0x0C */
    u32 mNextId;                    /* 0x24 */
} TrkEventQueue;
CHECK_SIZEOF(TrkEventQueue, 0x28);

static TrkEventQueue sEvents;

s32 TrkInitEvents(void) {
    TrkInitLock(&sEvents);
    TrkLock(&sEvents);
    sEvents.mCount = 0;
    sEvents.mFirst = 0;
    sEvents.mNextId = kFirstId;
    TrkUnlock(&sEvents);
    return 0;
}

static inline void CopyEvent(TrkEvent* to, const TrkEvent* from) {
    fn_80003130(to, from, sizeof(TrkEvent));
}

s32 TrkGetEvent(TrkEvent* event) {
    s32 found = 0;
    TrkLock(&sEvents);
    if (sEvents.mCount > 0) {
        CopyEvent(event, &sEvents.mEvents[sEvents.mFirst]);
        sEvents.mCount--;
        sEvents.mFirst++;
        if (sEvents.mFirst == kEvents) sEvents.mFirst = 0;
        found = 1;
    }
    TrkUnlock(&sEvents);
    return found;
}

s32 TrkPostEvent(TrkEvent* event) {
    s32 error = 0;
    s32 at;
    TrkLock(&sEvents);
    if (sEvents.mCount == kEvents) {
        error = kTrkQueueFull;
    } else {
        at = (sEvents.mFirst + sEvents.mCount) % kEvents;
        CopyEvent(&sEvents.mEvents[at], event);
        sEvents.mEvents[at].mId = sEvents.mNextId;
        sEvents.mNextId++;
        if (sEvents.mNextId < kFirstId) sEvents.mNextId = kFirstId;
        sEvents.mCount++;
    }
    TrkUnlock(&sEvents);
    return error;
}

void TrkMakeEvent(TrkEvent* event, s32 kind) {
    event->mKind = kind;
    event->mId = 0;
    event->mBuffer = kTrkNoBuffer;
}

void TrkFreeEvent(TrkEvent* event) {
    TrkFreeBuffer(event->mBuffer);
}
