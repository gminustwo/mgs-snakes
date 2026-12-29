#include "Engine/Thread.h"

#include "Engine/ConsolePrint.h"
#include "Game/Boot.h"
#include "Runtime/Stdio.h"
#include "Sdk/OS.h"

/* The PlayStation 2's threads and semaphores ("MTS"), made with the console's. */

typedef struct Semaphore {
    OSSemaphore mSemaphore;
    s32 mNumber;                    /* 0x0C  -1: free */
    s16 mFirst;                     /* 0x10  the count it began with, and the most: only kept here */
    s16 mMost;                      /* 0x12 */
} Semaphore;
CHECK_SIZEOF(Semaphore, 0x14);

typedef struct Thread {
    s32 mNumber;                    /* 0x000 */
    void* mData;                    /* 0x004 */
    void (*mRun)(s32 r3, void* data);   /* 0x008  NULL: free, DeadThread: it has ended */
    const char* mName;              /* 0x00C */
    OSThread mThread;               /* 0x010 */
    OSSemaphore mSleep;             /* 0x328 */
} Thread;
CHECK_OFFSETOF(Thread, mSleep, 0x328);
CHECK_SIZEOF(Thread, 0x338);

typedef struct Semaphores {
    Semaphore mAll[10];
    s16 xc8_;
    s16 xca_;
    s32 mLast;                      /* 0xCC  the last number given */
    s32 mReady;                     /* 0xD0 */
} Semaphores;
CHECK_SIZEOF(Semaphores, 0xD4);

#define COUNT(array) ((s32)(sizeof(array) / sizeof((array)[0])))
#define TAKEN ((void (*)(s32, void*))1)

static void (*sTooMany)(void);      /* nobody sets it */
static Semaphores sSemaphores;
static OSMutex sLock;
static s32 sLastNumber;
static Thread sThreads[8];

static void LockMutex(OSMutex* mutex) {
    OSLockMutex(mutex);
}

static void InitMutex(OSMutex* mutex) {
    OSInitMutex(mutex);
}

static void UnlockMutex(OSMutex* mutex) {
    OSUnlockMutex(mutex);
}

static Thread* ThreadFind(s32 number) {
    s32 i;
    for (i = 0; i < COUNT(sThreads); i++) {
        if (sThreads[i].mNumber == number) return &sThreads[i];
    }
    return NULL;
}

static Thread* ThreadCurrent(void) {
    OSThread* current = OSGetCurrentThread();
    s32 i;
    for (i = 0; i < COUNT(sThreads); i++) {
        if (current == &sThreads[i].mThread) return &sThreads[i];
    }
    return NULL;
}

void fn_8000D478(void) {
    Thread* thread = ThreadCurrent();
    fn_800065BC("SleepThread: task '%s'\n", thread->mName);
    OSWaitSemaphore(&thread->mSleep);
}

void fn_8000D4C0(s32 number) {
    Thread* thread = ThreadFind(number);
    fn_800065BC("WakeupThread: waking '%s'\n", thread->mName);
    OSSignalSemaphore(&thread->mSleep);
}

static void SemaphoresInit(void) {
    s32 i;
    if (sSemaphores.mReady) return;
    sSemaphores.mReady = 1;
    sSemaphores.xca_ = -1;
    sSemaphores.mLast = 0;
    for (i = 0; i < COUNT(sSemaphores.mAll); i++) sSemaphores.mAll[i].mNumber = -1;
}

static Semaphore* SemaphoreFind(s32 number) {
    Semaphore* found = NULL;
    s32 i;
    Semaphore* one;
    for (i = 0; i < COUNT(sSemaphores.mAll); i++) {
        one = &sSemaphores.mAll[i];
        if (one->mNumber == number) {
            found = one;
            break;
        }
    }
    return found;
}

static Semaphore* SemaphoreTake(void) {
    Semaphore* found = NULL;
    s32 i;
    SemaphoresInit();
    for (i = 0; i < COUNT(sSemaphores.mAll); i++) {
        if (sSemaphores.mAll[i].mNumber == -1) {
            found = &sSemaphores.mAll[i];
            found->mNumber = ++sSemaphores.mLast;
            break;
        }
    }
    return found;
}

static s32 SemaphoreMake(s32 unused, s32 first, s32 most, s32 unused2) {
    Semaphore* semaphore = SemaphoreTake();
    s32 number = 0;
    if (semaphore != NULL) {
        number = semaphore->mNumber;
        semaphore->mFirst = first;
        semaphore->mMost = most;
        OSInitSemaphore(&semaphore->mSemaphore, first);
    }
    return number;
}

s32 fn_8000D660(SemaphoreSetup* setup) {
    return SemaphoreMake(0, setup->mFirst, setup->mMost, 0);
}

static s32 SemaphoreFree(s32 number) {
    Semaphore* semaphore = SemaphoreFind(number);
    semaphore->mNumber = -1;
    return 0;
}

void fn_8000D6C0(s32 number) {
    SemaphoreFree(number);
}

static void SemaphoreSignal(s32 number, s32 count, s32 unused) {
    OSSignalSemaphore(&SemaphoreFind(number)->mSemaphore);
}

void fn_8000D704(s32 number) {
    SemaphoreSignal(number, 1, 0);
}

static s32 SemaphoreWait(s32 number, s32 time) {
    OSWaitSemaphore(&SemaphoreFind(number)->mSemaphore);
    return 0;
}

void fn_8000D754(s32 number) {
    SemaphoreWait(number, -1);
}

s32 fn_8000D778(s32 number, s32 r4) {
    return ThreadFind(number) != (Thread*)0 ? 1 : 0;
}

s32 fn_8000D7A4(void) {
    return ThreadCurrent()->mNumber;
}

static void DeadThread(s32 number, void* data) {
    fn_800065BC("MTS: WARNING -- call to dead thread  id=%d arg=%p\n", number, data);
}

static void* ThreadMain(void* of) {
    Thread* self = of;
    void (*run)(s32, void*) = self->mRun;
    void* data = self->mData;
    OSInitSemaphore(&self->mSleep, 0);
    run(self->mNumber, data);
    self->mNumber = 0;
    self->mRun = DeadThread;
    return NULL;
}

static Thread* ThreadTake(void) {
    Thread* found = NULL;
    s32 i;
    LockMutex(&sLock);
    for (i = 0; i < COUNT(sThreads); i++) {
        if (sThreads[i].mRun == DeadThread) sThreads[i].mRun = NULL;
        if (sThreads[i].mRun == NULL) {
            sThreads[i].mRun = TAKEN;
            sThreads[i].mNumber = ++sLastNumber;
            found = &sThreads[i];
            break;
        }
    }
    UnlockMutex(&sLock);
    return found;
}

static void PrintOverflow(void) {
    if (sTooMany != NULL) sTooMany();
    fn_8000D31C("\n");
}

s32 fn_8000D96C(const char* name, void (*run)(s32 r3, void* data), s32 priority, void* stack, s32 stackSize, void* data) {
    Thread* thread;
    void* stackEnd = (char*)stack + stackSize;
    thread = ThreadTake();
    if (thread == NULL) fn_8000D214("TOO MANY THREAD\n");
    thread->mName = name;
    thread->mRun = run;
    thread->mData = data;
    OSCreateThread(&thread->mThread, ThreadMain, thread, stackEnd, stackSize, priority, 1);
    OSResumeThread(&thread->mThread);
    return thread->mNumber;
}

static s32 SuspendSelf(s32 unused) {
    OSSuspendThread(OSGetCurrentThread());
    return 0;
}

/* Starts the first thread; the caller's own sleeps from here on. */
void fn_8000DA28(const char* name, void (*run)(s32 r3, void* data), s32 priority, void* stack, s32 stackSize, void* data) {
    s32 i;
    InitMutex(&sLock);
    for (i = 0; i < COUNT(sThreads); i++) sThreads[i].mNumber = 0;
    sLastNumber = 0;
    fn_8000D0D4(0);
    fn_8000D0C8(PrintOverflow);
    fn_8000D96C(name, run, priority, stack, stackSize, data);
    SuspendSelf(-1);
}
