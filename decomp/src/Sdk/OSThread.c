#include "Sdk/OSRegisters.h"
#include "Sdk/Start.h"

#ifndef __MWERKS__
static inline s32 __cntlzw(u32 bits) { return bits != 0 ? __builtin_clz(bits) : 32; }
#endif

enum { kPriorities = 32, kSuspendedPriority = 32 };
enum { kErrorFloat = 16 };
#define STACK_MARK 0xDEADBABE

typedef void (*OSSwitchThreadCallback)(OSThread* from, OSThread* to);

extern u8 lbl_8027EB38[];                   /* the far end of the main stack */

static void NoSwitchCallback(OSThread* from, OSThread* to);

static OSSwitchThreadCallback sSwitchCallback = NoSwitchCallback;

static volatile u32 sRunBits;               /* which queues hold a thread, the most urgent one in the highest bit */
static volatile s32 sRunHint;               /* another thread may have to run now */
static volatile s32 sSchedulerOff;

static OSThreadQueue sRunQueues[kPriorities];
static OSThread sIdleThread;                /* nothing uses it */
static OSThread sFirstThread;
static OSContext sIdleContext;

/* The lists are written out in every function. */
#define ADD_LAST(queue, thread, link)                                                          \
    {                                                                                          \
        OSThread* prev = (queue)->mTail;                                                       \
        if (prev == NULL) (queue)->mHead = (thread);                                           \
        else prev->link.mNext = (thread);                                                      \
        (thread)->link.mPrev = prev;                                                           \
        (thread)->link.mNext = NULL;                                                           \
        (queue)->mTail = (thread);                                                             \
    }

#define ADD_BY_PRIORITY(queue, thread, link)                                                   \
    {                                                                                          \
        OSThread* next;                                                                        \
        OSThread* prev;                                                                        \
        for (next = (queue)->mHead; next != NULL && next->mPriority <= (thread)->mPriority; next = next->link.mNext) {} \
        if (next == NULL) {                                                                    \
            ADD_LAST(queue, thread, link)                                                      \
        } else {                                                                               \
            (thread)->link.mNext = next;                                                       \
            prev = next->link.mPrev;                                                           \
            next->link.mPrev = (thread);                                                       \
            (thread)->link.mPrev = prev;                                                       \
            if (prev == NULL) (queue)->mHead = (thread);                                       \
            else prev->link.mNext = (thread);                                                  \
        }                                                                                      \
    }

#define REMOVE(queue, thread, link)                                                            \
    {                                                                                          \
        OSThread* next = (thread)->link.mNext;                                                 \
        OSThread* prev = (thread)->link.mPrev;                                                 \
        if (next == NULL) (queue)->mTail = prev;                                               \
        else next->link.mPrev = prev;                                                          \
        if (prev == NULL) (queue)->mHead = next;                                               \
        else prev->link.mNext = next;                                                          \
    }

#define TAKE_FIRST(queue, thread, link)                                                        \
    {                                                                                          \
        OSThread* next = (thread)->link.mNext;                                                 \
        if (next == NULL) (queue)->mTail = NULL;                                               \
        else next->link.mPrev = NULL;                                                          \
        (queue)->mHead = next;                                                                 \
    }

static void NoSwitchCallback(OSThread* from, OSThread* to) {}

static inline void SetCurrentThread(OSThread* thread) {
    sSwitchCallback(gCurrentThread, thread);
    gCurrentThread = thread;
}

void OSInitThreads(void) {
    OSThread* thread = &sFirstThread;
    s32 i;

    thread->mState = kThreadRunning;
    thread->mFlags = kThreadDetached;
    thread->mPriority = thread->mOwnPriority = 16;
    thread->mSuspended = 0;
    thread->mResult = (void*)-1;
    thread->mWanted = NULL;
    OSInitThreadQueue(&thread->mJoining);
    thread->mHeld.mHead = thread->mHeld.mTail = NULL;
    gFpuContext = &thread->mContext;
    OSClearContext(&thread->mContext);
    OSSetCurrentContext(&thread->mContext);
    thread->mStackTop = lbl_8028EB38;
    thread->mStackEnd = (u32*)lbl_8027EB38;
    *thread->mStackEnd = STACK_MARK;

    SetCurrentThread(thread);
    OSFillStack(0);
    sRunBits = 0;
    sRunHint = 0;
    for (i = 0; i <= kPriorities - 1; i++) OSInitThreadQueue(&sRunQueues[i]);

    OSInitThreadQueue(&gAllThreads);
    ADD_LAST(&gAllThreads, thread, mInAll)
    OSClearContext(&sIdleContext);
    sSchedulerOff = 0;
}

void OSInitThreadQueue(OSThreadQueue* queue) {
    queue->mHead = queue->mTail = NULL;
}

OSThread* OSGetCurrentThread(void) {
    return gCurrentThread;
}

s32 OSDisableScheduler(void) {
    s32 enabled = OSDisableInterrupts();
    s32 count = sSchedulerOff++;

    OSRestoreInterrupts(enabled);
    return count;
}

s32 OSEnableScheduler(void) {
    s32 enabled = OSDisableInterrupts();
    s32 count = sSchedulerOff--;

    OSRestoreInterrupts(enabled);
    return count;
}

static void SetRun(OSThread* thread) {
    thread->mQueue = &sRunQueues[thread->mPriority];
    ADD_LAST(thread->mQueue, thread, mInQueue)
    sRunBits |= 1 << (31 - thread->mPriority);
    sRunHint = 1;
}

#ifdef __MWERKS__
#pragma auto_inline off
#endif
static void UnsetRun(OSThread* thread) {
    OSThreadQueue* queue = thread->mQueue;

    REMOVE(queue, thread, mInQueue)
    if (queue->mHead == NULL) sRunBits &= ~(1 << (31 - thread->mPriority));
    thread->mQueue = NULL;
}
#ifdef __MWERKS__
#pragma auto_inline on
#endif

s32 OSGetEffectivePriority(OSThread* thread) {
    s32 priority = thread->mOwnPriority;
    OSMutex* mutex;
    OSThread* waiting;

    for (mutex = thread->mHeld.mHead; mutex != NULL; mutex = mutex->mNext) {
        waiting = mutex->mWaiting.mHead;
        if (waiting != NULL && waiting->mPriority < priority) priority = waiting->mPriority;
    }
    return priority;
}

/* Returns the thread whose priority may have to change now too: the owner of the lock this one waits for. */
static OSThread* SetEffectivePriority(OSThread* thread, s32 priority) {
    switch (thread->mState) {
    case kThreadReady:
        UnsetRun(thread);
        thread->mPriority = priority;
        SetRun(thread);
        break;
    case kThreadWaiting:
        REMOVE(thread->mQueue, thread, mInQueue)
        thread->mPriority = priority;
        ADD_BY_PRIORITY(thread->mQueue, thread, mInQueue)
        if (thread->mWanted != NULL) return thread->mWanted->mOwner;
        break;
    case kThreadRunning:
        sRunHint = 1;
        thread->mPriority = priority;
        break;
    }
    return NULL;
}

static void UpdatePriority(OSThread* thread) {
    s32 priority;

    do {
        if (thread->mSuspended > 0) break;
        priority = OSGetEffectivePriority(thread);
        if (thread->mPriority == priority) break;
        thread = SetEffectivePriority(thread, priority);
    } while (thread != NULL);
}

void OSRaisePriority(OSThread* thread, s32 priority) {
    do {
        if (thread->mSuspended > 0) break;
        if (thread->mPriority <= priority) break;
        thread = SetEffectivePriority(thread, priority);
    } while (thread != NULL);
}

/* Leaves the running thread for the most urgent one. It comes back here only when nothing changes. */
static OSThread* SelectThread(s32 yields) {
    OSContext* context;
    OSThread* thread;
    OSThread* chosen;
    OSThreadQueue* queue;
    s32 priority;

    if (sSchedulerOff > 0) return NULL;

    context = OSGetCurrentContext();
    thread = OSGetCurrentThread();
    if (context != &thread->mContext) return NULL;      /* an interrupt's handler runs */

    if (thread != NULL) {
        if (thread->mState == kThreadRunning) {
            if (!yields) {
                priority = __cntlzw(sRunBits);
                if (thread->mPriority <= priority) return NULL;
            }
            thread->mState = kThreadReady;
            SetRun(thread);
        }
        if (!(thread->mContext.mState & 2) && OSSaveContext(&thread->mContext)) return NULL;
    }

    if (sRunBits == 0) {
        SetCurrentThread(NULL);
        OSSetCurrentContext(&sIdleContext);
        do {
            OSEnableInterrupts();
            while (sRunBits == 0) {}
            OSDisableInterrupts();
        } while (sRunBits == 0);
        OSClearContext(&sIdleContext);
    }

    sRunHint = 0;
    priority = __cntlzw(sRunBits);
    queue = &sRunQueues[priority];
    chosen = queue->mHead;
    TAKE_FIRST(queue, chosen, mInQueue)
    if (queue->mHead == NULL) sRunBits &= ~(1 << (31 - priority));
    chosen->mQueue = NULL;
    chosen->mState = kThreadRunning;
    SetCurrentThread(chosen);
    OSSetCurrentContext(&chosen->mContext);
    OSLoadContext(&chosen->mContext);
    return chosen;
}

void OSReschedule(void) {
    if (sRunHint) SelectThread(0);
}

void OSYieldThread(void) {
    s32 enabled = OSDisableInterrupts();

    SelectThread(1);
    OSRestoreInterrupts(enabled);
}

s32 OSCreateThread(OSThread* thread, void* (*fn)(void*), void* argument, void* stackEnd, u32 stackSize, s32 priority, u16 flags) {
    s32 enabled;
    OSContext* context;
    OSErrorHandler onFloatError;
    u32 top;
    u32 stack;
    s32 i;

    if (priority < 0 || priority > kPriorities - 1) return 0;

    thread->mState = kThreadReady;
    thread->mFlags = (u16)(flags & kThreadDetached);
    thread->mOwnPriority = priority;
    thread->mPriority = priority;
    thread->mSuspended = 1;
    thread->mResult = (void*)-1;
    thread->mWanted = NULL;
    thread->mJoining.mHead = thread->mJoining.mTail = NULL;
    thread->mHeld.mHead = thread->mHeld.mTail = NULL;

    top = (u32)stackEnd;
    stack = top & ~7;
    *(u32*)(stack - 8) = 0;
    *(u32*)(stack - 4) = 0;
    context = &thread->mContext;
    OSInitContext(context, (u32)fn, stack - 8);
    context->mLr = (u32)OSExitThread;
    context->mGpr[3] = (u32)argument;
    thread->mStackTop = (u8*)stackEnd;
    thread->mStackEnd = (u32*)((u32)stackEnd - stackSize);
    *thread->mStackEnd = STACK_MARK;
    thread->mError = 0;
    thread->x310_[0] = NULL;
    thread->x310_[1] = NULL;

    enabled = OSDisableInterrupts();
    onFloatError = gErrorHandlers[kErrorFloat];
    if (onFloatError != NULL) {        /* float errors stop the program: it begins with registers that are none */
        thread->mContext.mSrr1 |= 0x900;
        thread->mContext.mState |= 1;
        thread->mContext.mFpscr = (gFpscrEnableBits & 0xF8) | 4;
        for (i = 0; i < 32; i++) {
            *(u64*)&thread->mContext.mFpr[i] = 0xFFFFFFFFFFFFFFFF;
            *(u64*)&thread->mContext.mPsf[i] = 0xFFFFFFFFFFFFFFFF;
        }
    }
    ADD_LAST(&gAllThreads, thread, mInAll)
    OSRestoreInterrupts(enabled);
    return 1;
}

void OSExitThread(void* result) {
    s32 enabled = OSDisableInterrupts();
    OSThread* thread = OSGetCurrentThread();

    OSClearContext(&thread->mContext);
    if (thread->mFlags & kThreadDetached) {
        REMOVE(&gAllThreads, thread, mInAll)
        thread->mState = kThreadFree;
    } else {
        thread->mState = kThreadFinished;
        thread->mResult = result;
    }
    OSUnlockAllMutex(thread);
    OSWakeupThread(&thread->mJoining);
    sRunHint = 1;
    OSReschedule();
    OSRestoreInterrupts(enabled);
}

void OSCancelThread(OSThread* thread) {
    s32 enabled = OSDisableInterrupts();

    switch (thread->mState) {
    case kThreadReady:
        if (thread->mSuspended <= 0) UnsetRun(thread);
        break;
    case kThreadRunning:
        sRunHint = 1;
        break;
    case kThreadWaiting:
        REMOVE(thread->mQueue, thread, mInQueue)
        thread->mQueue = NULL;
        if (thread->mSuspended <= 0 && thread->mWanted != NULL) UpdatePriority(thread->mWanted->mOwner);
        break;
    default:
        OSRestoreInterrupts(enabled);
        return;
    }

    OSClearContext(&thread->mContext);
    if (thread->mFlags & kThreadDetached) {
        REMOVE(&gAllThreads, thread, mInAll)
        thread->mState = kThreadFree;
    } else {
        thread->mState = kThreadFinished;
    }
    OSUnlockAllMutex(thread);
    OSWakeupThread(&thread->mJoining);
    OSReschedule();
    OSRestoreInterrupts(enabled);
}

s32 OSResumeThread(OSThread* thread) {
    s32 enabled = OSDisableInterrupts();
    s32 before = thread->mSuspended--;

    if (thread->mSuspended < 0) {
        thread->mSuspended = 0;
    } else if (thread->mSuspended == 0) {
        switch (thread->mState) {
        case kThreadReady:
            thread->mPriority = OSGetEffectivePriority(thread);
            SetRun(thread);
            break;
        case kThreadWaiting:
            REMOVE(thread->mQueue, thread, mInQueue)
            thread->mPriority = OSGetEffectivePriority(thread);
            ADD_BY_PRIORITY(thread->mQueue, thread, mInQueue)
            if (thread->mWanted != NULL) UpdatePriority(thread->mWanted->mOwner);
            break;
        }
        OSReschedule();
    }
    OSRestoreInterrupts(enabled);
    return before;
}

s32 OSSuspendThread(OSThread* thread) {
    s32 enabled = OSDisableInterrupts();
    s32 before = thread->mSuspended++;

    if (before == 0) {
        switch (thread->mState) {
        case kThreadRunning:
            sRunHint = 1;
            thread->mState = kThreadReady;
            break;
        case kThreadReady:
            UnsetRun(thread);
            break;
        case kThreadWaiting:
            REMOVE(thread->mQueue, thread, mInQueue)
            thread->mPriority = kSuspendedPriority;
            ADD_LAST(thread->mQueue, thread, mInQueue)
            if (thread->mWanted != NULL) UpdatePriority(thread->mWanted->mOwner);
            break;
        }
        OSReschedule();
    }
    OSRestoreInterrupts(enabled);
    return before;
}

void OSSleepThread(OSThreadQueue* queue) {
    s32 enabled = OSDisableInterrupts();
    OSThread* thread = OSGetCurrentThread();

    thread->mState = kThreadWaiting;
    thread->mQueue = queue;
    ADD_BY_PRIORITY(queue, thread, mInQueue)
    sRunHint = 1;
    OSReschedule();
    OSRestoreInterrupts(enabled);
}

void OSWakeupThread(OSThreadQueue* queue) {
    s32 enabled = OSDisableInterrupts();
    OSThread* thread;

    while (queue->mHead != NULL) {
        thread = queue->mHead;
        TAKE_FIRST(queue, thread, mInQueue)
        thread->mState = kThreadReady;
        if (thread->mSuspended <= 0) SetRun(thread);
    }
    OSReschedule();
    OSRestoreInterrupts(enabled);
}

void OSFillStack(u8 value) {
    u32 word = value << 24 | value << 16 | value << 8 | value;
    u32 top = OSGetStackPointer();
    u32* at;

    for (at = OSGetCurrentThread()->mStackEnd + 1; at < (u32*)top; at++) *at = word;
}
