#include "Sdk/DSP.h"

#include "Sdk/Hardware.h"

enum { kControl = 5 };              /* gDspRegs */
enum { kDspInterrupt = 0x80, kOtherInterrupts = 0x28 };

/* What the sound processor says */
enum {
    kSaysStarted = 0xDCD10000,
    kSaysResumed,
    kSaysYields,
    kSaysDone,
    kSaysRequest
};

/* What it is told */
enum {
    kSwitchTask = 0xCDD10001,
    kStop,                          /* back to its own program */
    kGoOn
};
enum {
    kBootCodeAddress = 0x80F3A001,
    kBootCodeLength,
    kBootDataLength = 0x80F3B002,
    kBootDspAddress = 0x80F3C002,
    kBootStart = 0x80F3D001
};

s32 gDspSwitchPending;
DSPTask* gDspSwitchTo;
DSPTask* gDspTemporaryTask;
DSPTask* gDspLastTask;
DSPTask* gDspFirstTask;
DSPTask* gDspTask;

#define SEND(mail)              \
    DSPSendMailToDSP(mail);     \
    while (DSPCheckMailToDSP()) {}

void DSPInterrupt(s16 interrupt, OSContext* context) {
    u32 mail;
    u16 answer;
    OSContext own;
    u16 control = gDspRegs[kControl];
    answer = (control & ~kOtherInterrupts) | kDspInterrupt;
    gDspRegs[kControl] = answer;
    OSClearContext(&own);
    OSSetCurrentContext(&own);

    while (!DSPCheckMailFromDSP()) {}
    mail = DSPReadMailFromDSP();
    if ((gDspTask->mFlags & kDspTaskCanceled) && mail == kSaysYields) mail = kSaysDone;

    switch (mail) {
    case kSaysStarted:
        gDspTask->mState = kDspTaskRuns;
        if (gDspTask->mOnInit != NULL) gDspTask->mOnInit(gDspTask);
        break;
    case kSaysResumed:
        gDspTask->mState = kDspTaskRuns;
        if (gDspTask->mOnResume != NULL) gDspTask->mOnResume(gDspTask);
        break;
    case kSaysYields:
        if (gDspSwitchPending) {
            if (gDspTask == gDspSwitchTo) {
                SEND(kGoOn);
                gDspSwitchTo = NULL;
                gDspSwitchPending = 0;
                if (gDspTask->mOnResume != NULL) gDspTask->mOnResume(gDspTask);
            } else {
                SEND(kSwitchTask);
                DSPSwitchTask(gDspTask, gDspSwitchTo);
                gDspTask->mState = kDspTaskWaits;
                gDspTask = gDspSwitchTo;
                gDspSwitchPending = 0;
                gDspSwitchTo = NULL;
            }
        } else if (gDspTask->mNext == NULL) {
            if (gDspTask == gDspFirstTask) {
                SEND(kGoOn);
                if (gDspTask->mOnResume != NULL) gDspTask->mOnResume(gDspTask);
            } else {
                SEND(kSwitchTask);
                DSPSwitchTask(gDspTask, gDspFirstTask);
                gDspTask->mState = kDspTaskWaits;
                gDspTask = gDspFirstTask;
            }
        } else {
            SEND(kSwitchTask);
            DSPSwitchTask(gDspTask, gDspTask->mNext);
            gDspTask->mState = kDspTaskWaits;
            gDspTask = gDspTask->mNext;
        }
        break;
    case kSaysDone:
        if (gDspSwitchPending) {
            if (gDspTask->mOnDone != NULL) gDspTask->mOnDone(gDspTask);
            SEND(kSwitchTask);
            DSPSwitchTask(NULL, gDspSwitchTo);
            DSPRemoveTask(gDspTask);
            gDspTask = gDspSwitchTo;
            gDspSwitchPending = 0;
            gDspSwitchTo = NULL;
        } else if (gDspTask->mNext == NULL) {
            if (gDspTask == gDspFirstTask) {
                if (gDspTask->mOnDone != NULL) gDspTask->mOnDone(gDspTask);
                SEND(kStop);
                gDspTask->mState = kDspTaskDone;
                DSPRemoveTask(gDspTask);
            } else {
                if (gDspTask->mOnDone != NULL) gDspTask->mOnDone(gDspTask);
                SEND(kSwitchTask);
                gDspTask->mState = kDspTaskDone;
                DSPSwitchTask(NULL, gDspFirstTask);
                gDspTask = gDspFirstTask;
                DSPRemoveTask(gDspLastTask);
            }
        } else {
            if (gDspTask->mOnDone != NULL) gDspTask->mOnDone(gDspTask);
            SEND(kSwitchTask);
            gDspTask->mState = kDspTaskDone;
            DSPSwitchTask(NULL, gDspTask->mNext);
            gDspTask = gDspTask->mNext;
            DSPRemoveTask(gDspTask->mPrev);
        }
        break;
    case kSaysRequest:
        if (gDspTask->mOnRequest != NULL) gDspTask->mOnRequest(gDspTask);
        break;
    }

    OSClearContext(&own);
    OSSetCurrentContext(context);
}

void DSPSwitchTask(DSPTask* from, DSPTask* to) {
    if (from != NULL) {
        SEND(from->mData);
        SEND(from->mDataLength);
        SEND(from->mDataAddress);
    } else {
        SEND(0);
        SEND(0);
        SEND(0);
    }

    SEND(to->mCode);
    SEND(to->mCodeLength);
    SEND(to->mCodeAddress);
    if (to->mState == kDspTaskStart) {
        SEND(to->mInitVector);
        SEND(0);
        SEND(0);
        SEND(0);
    } else {
        SEND(to->mResumeVector);
        SEND(to->mData);
        SEND(to->mDataLength);
        SEND(to->mDataAddress);
    }
}

void DSPBootTask(DSPTask* task) {
    volatile u32 mail;
    while (!DSPCheckMailFromDSP()) {}
    mail = DSPReadMailFromDSP();        /* nobody asks what it says */

    SEND(kBootCodeAddress);
    SEND(task->mCode);
    SEND(kBootDspAddress);
    SEND(task->mCodeAddress & 0xFFFF);
    SEND(kBootCodeLength);
    SEND(task->mCodeLength);
    SEND(kBootDataLength);
    SEND(0);
    SEND(kBootStart);
    SEND(task->mInitVector);

    DSPDebugPrintf("DSP is booting task: 0x%08X\n", task);
    DSPDebugPrintf("__DSP_boot_task()  : IRAM MMEM ADDR: 0x%08X\n", task->mCode);
    DSPDebugPrintf("__DSP_boot_task()  : IRAM DSP ADDR : 0x%08X\n", task->mCodeAddress);
    DSPDebugPrintf("__DSP_boot_task()  : IRAM LENGTH   : 0x%08X\n", task->mCodeLength);
    DSPDebugPrintf("__DSP_boot_task()  : DRAM MMEM ADDR: 0x%08X\n", task->mDataLength);
    DSPDebugPrintf("__DSP_boot_task()  : Start Vector  : 0x%08X\n", task->mInitVector);
}

void DSPInsertTask(DSPTask* task) {
    DSPTask* other;
    if (gDspFirstTask == NULL) {
        gDspFirstTask = gDspLastTask = gDspTask = task;
        task->mNext = task->mPrev = NULL;
        return;
    }
    for (other = gDspFirstTask; other != NULL; other = other->mNext) {
        if (task->mPriority < other->mPriority) {
            task->mPrev = other->mPrev;
            other->mPrev = task;
            task->mNext = other;
            if (task->mPrev == NULL) {
                gDspFirstTask = task;
            } else {
                task->mPrev->mNext = task;
            }
            break;
        }
    }
    if (other == NULL) {
        gDspLastTask->mNext = task;
        task->mNext = NULL;
        task->mPrev = gDspLastTask;
        gDspLastTask = task;
    }
}

void DSPRemoveTask(DSPTask* task) {
    task->mFlags = 0;
    task->mState = kDspTaskDone;
    if (gDspFirstTask == task) {
        if (task->mNext != NULL) {
            gDspFirstTask = task->mNext;
            task->mNext->mPrev = NULL;
            return;
        }
        gDspFirstTask = gDspLastTask = gDspTask = NULL;
    } else if (gDspLastTask == task) {
        gDspLastTask = task->mPrev;
        task->mPrev->mNext = NULL;
        gDspTask = gDspFirstTask;
    } else {
        gDspTask = task->mNext;
        task->mPrev->mNext = task->mNext;
        task->mNext->mPrev = task->mPrev;
    }
}
