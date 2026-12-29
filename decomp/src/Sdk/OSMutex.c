#include "Sdk/OS.h"

void OSInitMutex(OSMutex* mutex) {
    OSInitThreadQueue(&mutex->mWaiting);
    mutex->mOwner = NULL;
    mutex->mCount = 0;
}

void OSLockMutex(OSMutex* mutex) {
    s32 enabled = OSDisableInterrupts();
    OSThread* thread = OSGetCurrentThread();
    OSMutex* last;

    while (1) {
        if (mutex->mOwner == NULL) {
            mutex->mOwner = thread;
            mutex->mCount++;
            last = thread->mHeld.mTail;
            if (last == NULL) thread->mHeld.mHead = mutex;
            else last->mNext = mutex;
            mutex->mPrev = last;
            mutex->mNext = NULL;
            thread->mHeld.mTail = mutex;
            break;
        } else if (mutex->mOwner == thread) {
            mutex->mCount++;
            break;
        } else {
            thread->mWanted = mutex;
            OSRaisePriority(mutex->mOwner, thread->mPriority);
            OSSleepThread(&mutex->mWaiting);
            thread->mWanted = NULL;
        }
    }
    OSRestoreInterrupts(enabled);
}

void OSUnlockMutex(OSMutex* mutex) {
    s32 enabled = OSDisableInterrupts();
    OSThread* thread = OSGetCurrentThread();
    OSMutex* next;
    OSMutex* prev;

    if (mutex->mOwner == thread && --mutex->mCount == 0) {
        next = mutex->mNext;
        prev = mutex->mPrev;
        if (next == NULL) thread->mHeld.mTail = prev;
        else next->mPrev = prev;
        if (prev == NULL) thread->mHeld.mHead = next;
        else prev->mNext = next;
        mutex->mOwner = NULL;
        if (thread->mPriority < thread->mOwnPriority) thread->mPriority = OSGetEffectivePriority(thread);
        OSWakeupThread(&mutex->mWaiting);
    }
    OSRestoreInterrupts(enabled);
}

void OSUnlockAllMutex(OSThread* thread) {
    OSMutex* mutex;
    OSMutex* next;

    while (thread->mHeld.mHead != NULL) {
        mutex = thread->mHeld.mHead;
        next = mutex->mNext;
        if (next == NULL) thread->mHeld.mTail = NULL;
        else next->mPrev = NULL;
        thread->mHeld.mHead = next;
        mutex->mCount = 0;
        mutex->mOwner = NULL;
        OSWakeupThread(&mutex->mWaiting);
    }
}
