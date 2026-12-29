#include "Sdk/DSP.h"
#include "Sdk/Hardware.h"

enum { kMailToHigh, kMailToLow, kMailFromHigh, kMailFromLow, kControl = 5 };        /* gDspRegs */
enum { kMailWaits = 0x8000 };
enum { kReset = 0x1, kInterruptIt = 0x2, kHalt = 0x4, kDspInterrupt = 0x80, kDspReset = 0x800 };       /* gDspRegs[kControl] */
enum { kOtherInterrupts = 0x28 };           /* written as 1 they would be cleared */

static const char* sVersion = "<< Dolphin SDK - DSP\trelease build: Apr 17 2003 12:34:16 (0x2301) >>";
static s32 sInitialized;

u32 DSPCheckMailToDSP(void) { return (gDspRegs[kMailToHigh] & kMailWaits) >> 15; }

u32 DSPCheckMailFromDSP(void) { return (gDspRegs[kMailFromHigh] & kMailWaits) >> 15; }

u32 DSPReadMailFromDSP(void) { return gDspRegs[kMailFromHigh] << 16 | gDspRegs[kMailFromLow]; }

void DSPSendMailToDSP(u32 mail) {
    gDspRegs[kMailToHigh] = mail >> 16;
    gDspRegs[kMailToLow] = mail;
}

void DSPInit(void) {
    s32 enabled;
    u16 control;
    DSPDebugPrintf("DSPInit(): Build Date: %s %s\n", "Apr 17 2003", "12:34:16");
    if (sInitialized == 1) return;
    OSRegisterVersion(sVersion);
    enabled = OSDisableInterrupts();
    OSSetInterruptHandler(7, DSPInterrupt);
    OSUnmaskInterrupts(0x1000000);
    control = gDspRegs[kControl];
    gDspRegs[kControl] = (control & ~(kOtherInterrupts | kDspInterrupt)) | kDspReset;
    control = gDspRegs[kControl];
    gDspRegs[kControl] = control & ~(kOtherInterrupts | kDspInterrupt | kHalt);
    gDspTemporaryTask = NULL;
    gDspTask = NULL;
    gDspLastTask = NULL;
    gDspFirstTask = NULL;
    sInitialized = 1;
    OSRestoreInterrupts(enabled);
}

s32 DSPCheckInit(void) { return sInitialized; }

DSPTask* DSPAddTask(DSPTask* task) {
    s32 enabled = OSDisableInterrupts();
    DSPInsertTask(task);
    task->mState = kDspTaskStart;
    task->mFlags = kDspTaskAdded;
    OSRestoreInterrupts(enabled);
    if (task == gDspFirstTask) DSPBootTask(task);
    return task;
}

DSPTask* DSPAssertTask(DSPTask* task) {
    s32 enabled = OSDisableInterrupts();
    if (gDspTask == task) {
        gDspSwitchTo = task;
        gDspSwitchPending = 1;
        OSRestoreInterrupts(enabled);
        return task;
    }
    if (task->mPriority < gDspTask->mPriority) {
        gDspSwitchTo = task;
        gDspSwitchPending = 1;
        if (gDspTask->mState == kDspTaskRuns) {
            s32 before = OSDisableInterrupts();
            gDspRegs[kControl] = (gDspRegs[kControl] & ~(kOtherInterrupts | kDspInterrupt)) | kInterruptIt;
            OSRestoreInterrupts(before);
        }
        OSRestoreInterrupts(enabled);
        return task;
    }
    OSRestoreInterrupts(enabled);
    return NULL;
}

void DSPDebugPrintf(const char* format, ...) {}
