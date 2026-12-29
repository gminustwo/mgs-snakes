#include "Sdk/Hardware.h"
#include "Sdk/OSRegisters.h"
#include "Sdk/PAD.h"
#include "Runtime/String.h"

#ifdef __MWERKS__
u32 gNextProgram : 0x800030EC;
#else
#define gNextProgram (*(u32*)0x800030EC)
#endif

/* A function that OSResetSystem holds a copy of; the game's compiler does that by itself. */
#ifdef __MWERKS__
#define COPIED
#else
#define COPIED __attribute__((always_inline))
#endif

typedef struct ResetFunctions {
    OSResetFunction* mHead;
    OSResetFunction* mTail;
} ResetFunctions;

static ResetFunctions sFunctions;
static u32 sNextProgram;                    /* what is to run instead of the disc's first program (a guess); nothing sets it */

void OSRegisterResetFunction(OSResetFunction* function) {
    OSResetFunction* next;
    OSResetFunction* prev;

    for (next = sFunctions.mHead; next != NULL && next->mPriority <= function->mPriority; next = next->mNext) {}
    if (next == NULL) {
        prev = sFunctions.mTail;
        if (prev == NULL) sFunctions.mHead = function;
        else prev->mNext = function;
        function->mPrev = prev;
        function->mNext = NULL;
        sFunctions.mTail = function;
    } else {
        function->mNext = next;
        prev = next->mPrev;
        next->mPrev = function;
        function->mPrev = prev;
        if (prev == NULL) sFunctions.mHead = function;
        else prev->mNext = function;
    }
}

/* 0: one of them, or the settings' chip, isn't done. */
COPIED s32 CallResetFunctions(s32 last) {
    OSResetFunction* function;
    s32 busy = 0;

    for (function = sFunctions.mHead; function != NULL && !busy; function = function->mNext) {
        busy |= !function->mFunction(last);
    }
    busy |= !OSSyncSram();
    if (busy) return 0;
    return 1;
}

/* Assembly in the game: the memory stops working at the end, so all of it has to be in the instruction cache. The jumps go through the
   whole function once before the first real step. The body for clang is a stand-in without them. */
#ifdef __MWERKS__
static asm void ResetRun(register u32 code) {
    nofralloc
    b load1
start:
    mfspr r8, HID0
    ori r8, r8, 8
    mtspr HID0, r8
    isync
    sync
    nop
    b wait
load1:
    b load2
wait:
    mftb r5, 268
again:
    mftb r6, 268
    subf r7, r5, r6
    cmplwi r7, 0x1124
    blt again
    nop
    b press
load2:
    b load3
press:
    lis r8, 0xCC00
    ori r8, r8, 0x3000
    li r4, 3
    stw r4, 0x24(r8)
    stw code, 0x24(r8)
    nop
    b stop
load3:
    b load4
stop:
    nop
    b stop
load4:
    b start
}
#else
static void ResetRun(u32 code) {
    u32 start;

    __builtin_ppc_mtspr(1008, __builtin_ppc_mfspr(1008) | 8);
    __builtin_ppc_isync();
    __builtin_ppc_sync();
    start = OSGetTick();
    while (OSGetTick() - start < 0x1124) {}
    gPiRegs[9] = 3;
    gPiRegs[9] = code;
    for (;;) {}
}
#endif

COPIED void OSDoHotReset(u32 code) {
    OSDisableInterrupts();
    gViRegs[1] = 0;
    ICFlashInvalidate();
    ResetRun(code * 8);
}

static inline void CancelThreads(void) {
    OSThread* thread;
    OSThread* next;

    for (thread = gAllThreads.mHead; thread != NULL; thread = next) {
        next = thread->mInAll.mNext;
        switch (thread->mState) {
        case kThreadReady:
        case kThreadWaiting:
            OSCancelThread(thread);
            break;
        }
    }
}

void OSResetSystem(s32 how, u32 code, s32 toMenu) {
    s32 recalibrates;
    OSSram* sram;

#ifndef __MWERKS__
    recalibrates = 0;                           /* the game doesn't set it: the last call then gets whatever is there */
#endif
    OSDisableScheduler();
    OSStopAudioSystem();
    if (how == kResetShutdown || how == kResetRestart && sNextProgram != 0) recalibrates = PADDisableRecalibration(1);
    while (!CallResetFunctions(0)) {}
    if (how == kResetHot && toMenu) {
        sram = OSLockSram();
        sram->mFlags |= kSramMenuNext;
        OSUnlockSram(1);
        while (!OSSyncSram()) {}
    }
    OSDisableInterrupts();
    CallResetFunctions(1);
    LCDisable();
    if (how == kResetHot) {
        OSDoHotReset(code);
    } else if (how == kResetRestart) {
        gNextProgram = sNextProgram;
        if (sNextProgram != 0) PADDisableRecalibration(recalibrates);
        CancelThreads();
        OSEnableScheduler();
        OSReboot(code, toMenu);
    }
    CancelThreads();
    memset((void*)0x80000040, 0, 0x8C);         /* the debugger's, the threads', the modules' notes in low memory */
    memset((void*)0x800000D4, 0, 0x14);
    memset((void*)0x800000F4, 0, 4);
    memset((void*)0x80003000, 0, 0xC0);
    memset((void*)0x800030C8, 0, 0xC);
    memset((void*)0x800030E2, 0, 1);
    PADDisableRecalibration(recalibrates);
}

u32 OSGetResetCode(void) {
    if (gRebooted) return 0x80000000;
    return (gPiRegs[9] & ~7) >> 3;
}
