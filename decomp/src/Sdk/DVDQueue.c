#include "Sdk/DVDPriv.h"

/* The orders that wait for the disk drive. */

typedef struct DVDQueue {           /* a ring; the front of a DVDCommandBlock */
    struct DVDQueue* mNext;
    struct DVDQueue* mPrev;
} DVDQueue;

enum { kPriorities = 4 };
static DVDQueue sQueues[kPriorities];       /* the first one goes first */

void DVDQueueClear(void) {
    s32 i;
    for (i = 0; i < kPriorities; i++) {
        DVDQueue* queue = &sQueues[i];
        queue->mNext = queue;
        queue->mPrev = queue;
    }
}

s32 DVDQueuePush(s32 priority, DVDCommandBlock* block) {
    s32 enabled = OSDisableInterrupts();
    DVDQueue* queue = &sQueues[priority];
    DVDQueue* entry = (DVDQueue*)block;
    queue->mPrev->mNext = entry;
    entry->mPrev = queue->mPrev;
    entry->mNext = queue;
    queue->mPrev = entry;
    OSRestoreInterrupts(enabled);
    return 1;
}

static inline DVDCommandBlock* PopFrom(s32 priority) {
    s32 enabled;
    DVDQueue* entry;
    DVDQueue* queue;
    enabled = OSDisableInterrupts();
    queue = &sQueues[priority];
    entry = queue->mNext;
    queue->mNext = entry->mNext;
    entry->mNext->mPrev = queue;
    OSRestoreInterrupts(enabled);
    entry->mNext = NULL;
    entry->mPrev = NULL;
    return (DVDCommandBlock*)entry;
}

DVDCommandBlock* DVDQueuePop(void) {
    s32 enabled;
    s32 i;
    enabled = OSDisableInterrupts();
    for (i = 0; i < kPriorities; i++) {
        if (sQueues[i].mNext != &sQueues[i]) {
            OSRestoreInterrupts(enabled);
            return PopFrom(i);
        }
    }
    OSRestoreInterrupts(enabled);
    return NULL;
}

s32 DVDQueueHasAny(void) {
    s32 enabled = OSDisableInterrupts();
    s32 i;
    for (i = 0; i < kPriorities; i++) {
        DVDQueue* queue = &sQueues[i];
        if (queue->mNext != queue) {
            OSRestoreInterrupts(enabled);
            return 1;
        }
    }
    OSRestoreInterrupts(enabled);
    return 0;
}

s32 DVDQueueRemove(DVDCommandBlock* block) {
    s32 enabled = OSDisableInterrupts();
    DVDCommandBlock* prev = block->mPrev;
    DVDCommandBlock* next = block->mNext;
    if (prev == NULL || next == NULL) {
        OSRestoreInterrupts(enabled);
        return 0;
    }
    prev->mNext = next;
    next->mPrev = prev;
    OSRestoreInterrupts(enabled);
    return 1;
}
