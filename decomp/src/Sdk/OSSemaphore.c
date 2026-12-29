#include "Sdk/OS.h"

void OSInitSemaphore(OSSemaphore* semaphore, s32 count) {
    s32 enabled = OSDisableInterrupts();

    OSInitThreadQueue(&semaphore->mQueue);
    semaphore->mCount = count;
    OSRestoreInterrupts(enabled);
}

s32 OSWaitSemaphore(OSSemaphore* semaphore) {
    s32 enabled = OSDisableInterrupts();
    s32 count;

    while ((count = semaphore->mCount) <= 0) OSSleepThread(&semaphore->mQueue);
    semaphore->mCount--;
    OSRestoreInterrupts(enabled);
    return count;
}

s32 OSSignalSemaphore(OSSemaphore* semaphore) {
    s32 enabled = OSDisableInterrupts();
    s32 count = semaphore->mCount;

    semaphore->mCount = count + 1;
    OSWakeupThread(&semaphore->mQueue);
    OSRestoreInterrupts(enabled);
    return count;
}

s32 OSGetSemaphoreCount(OSSemaphore* semaphore) {
    return semaphore->mCount;
}
