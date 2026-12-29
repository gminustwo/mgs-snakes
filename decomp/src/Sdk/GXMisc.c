#include "Sdk/GXCommand.h"
#include "Sdk/Hardware.h"
#include "Sdk/OS.h"
#include "Sdk/PPCArch.h"

/* Waiting for the chip and starting it over, and what the processor may set in the last stage directly. */

/* gGxPi */
enum { kReset = 6 };
/* gGxPe */
enum { kDepth = 0, kColor = 1, kConstantAlpha = 2, kAlphaMode = 3, kAlphaRead = 4, kInterrupts = 5, kToken = 7 };

static GXDrawSyncCallback sTokenCallback;
static GXCallback sDrawDoneCallback;
static u8 sDrawDone;
static OSThreadQueue sDrawDoneQueue;

void GXSetMisc(s32 what, u32 value) {
    switch (what) {
    case 1:
        gGx->mFlushVertices = value;
        gGx->mNoVertices = !gGx->mFlushVertices;
        gGx->mXfLast = 1;
        if (gGx->mFlushVertices != 0) gGx->mDirty |= 8;
        break;
    case 0:
        break;
    case 2:
        gGx->mSaveDisplayList = value != 0;
        break;
    case 3:
        gGx->mAbortWaits = value != 0;
        break;
    }
}

/* 32 zeros, so that the processor sends what it still holds */
void GXFlush(void) {
    if (gGx->mDirty != 0) GXSendDirty();
    gGxFifo.mU32 = 0;
    gGxFifo.mU32 = 0;
    gGxFifo.mU32 = 0;
    gGxFifo.mU32 = 0;
    gGxFifo.mU32 = 0;
    gGxFifo.mU32 = 0;
    gGxFifo.mU32 = 0;
    gGxFifo.mU32 = 0;
    PPCSync();
}

void GXResetWriteGatherPipe(void) {
    while (PPCMfwpar() & 1) {}
    PPCMtwpar(0x0C008000);
}

static inline void WaitTicks(s32 ticks) {
    s64 start = OSGetTime();
    while (OSGetTime() - start <= ticks) {}
}

/* Waits until the memory has had no request for a moment. */
static inline void WaitForMemory(void) {
    u32 before, now;
    now = GXReadMemoryCount();
    do {
        before = now;
        WaitTicks(8);
        now = GXReadMemoryCount();
    } while (now != before);
}

/* Starts the chip over. */
void GXResetChip(void) {
    if (gGx->mAbortWaits && GXGetGPFifo() != NULL) {
        WaitForMemory();
    }
    gPiRegs[kReset] = 1;
    WaitTicks(50);
    gPiRegs[kReset] = 0;
    WaitTicks(5);
}

/* Gives up the picture: GXResetChip written out once more, and an empty FIFO. */
void GXAbortFrame(void) {
    if (gGx->mAbortWaits && GXGetGPFifo() != NULL) {
        WaitForMemory();
    }
    gPiRegs[kReset] = 1;
    WaitTicks(50);
    gPiRegs[kReset] = 0;
    WaitTicks(5);
    GXCleanGPFifo();
}

void GXSetDrawDone(void) {
    s32 enabled = OSDisableInterrupts();
    u32 word = 0x45000002;
    SendBp(word);
    GXFlush();
    sDrawDone = 0;
    OSRestoreInterrupts(enabled);
}

void GXWaitDrawDone(void) {
    s32 enabled = OSDisableInterrupts();
    while (!sDrawDone) OSSleepThread(&sDrawDoneQueue);
    OSRestoreInterrupts(enabled);
}

void GXDrawDone(void) {
    GXSetDrawDone();
    GXWaitDrawDone();
}

void GXPixModeSync(void) {
    SendBp(gGx->mPixel);
    gGx->mXfLast = 0;
}

void GXPokeAlphaMode(s32 function, u8 threshold) {
    gGxPe[kAlphaMode] = function << 8 | threshold;
}

void GXPokeAlphaRead(s32 mode) {
    u32 read = 0;
    SetBits(read, 2, 0, mode);
    SetBits(read, 1, 2, 1);
    gGxPe[kAlphaRead] = read;
}

void GXPokeAlphaUpdate(u8 on) {
    u32 mode = gGxPe[kColor];
    SetBits(mode, 1, 4, on);
    gGxPe[kColor] = mode;
}

void GXPokeBlendMode(s32 type, s32 source, s32 destination, s32 op) {
    u32 mode = gGxPe[kColor];
    SetBits(mode, 1, 0, type == 1 || type == 3);
    SetBits(mode, 1, 11, type == 3);
    SetBits(mode, 1, 1, type == 2);
    SetBits(mode, 4, 12, op);
    SetBits(mode, 3, 8, source);
    SetBits(mode, 3, 5, destination);
    SetNumber(mode, 0x41);
    gGxPe[kColor] = mode;
}

void GXPokeColorUpdate(u8 on) {
    u32 mode = gGxPe[kColor];
    SetBits(mode, 1, 3, on);
    gGxPe[kColor] = mode;
}

void GXPokeDstAlpha(u8 on, u8 alpha) {
    u32 mode = 0;
    SetBits(mode, 8, 0, alpha);
    SetBits(mode, 1, 8, on);
    gGxPe[kConstantAlpha] = mode;
}

void GXPokeDither(u8 on) {
    u32 mode = gGxPe[kColor];
    SetBits(mode, 1, 2, on);
    gGxPe[kColor] = mode;
}

void GXPokeZMode(u8 test, s32 function, u8 write) {
    u32 mode = 0;
    SetBits(mode, 1, 0, test);
    SetBits(mode, 3, 1, function);
    SetBits(mode, 1, 4, write);
    gGxPe[kDepth] = mode;
}

GXDrawSyncCallback GXSetDrawSyncCallback(GXDrawSyncCallback callback) {
    GXDrawSyncCallback before = sTokenCallback;
    s32 enabled = OSDisableInterrupts();
    sTokenCallback = callback;
    OSRestoreInterrupts(enabled);
    return before;
}

/* The commands had a number for the program. */
static void GXTokenInterrupt(s16 interrupt, OSContext* context) {
    u16 token = gGxPe[kToken];
    u32 interrupts;
    if (sTokenCallback != NULL) {
        OSContext own;
        OSClearContext(&own);
        OSSetCurrentContext(&own);
        sTokenCallback(token);
        OSClearContext(&own);
        OSSetCurrentContext(context);
    }
    interrupts = gGxPe[kInterrupts];
    SetBits(interrupts, 1, 2, 1);
    gGxPe[kInterrupts] = interrupts;
}

GXCallback GXSetDrawDoneCallback(GXCallback callback) {
    GXCallback before = sDrawDoneCallback;
    s32 enabled = OSDisableInterrupts();
    sDrawDoneCallback = callback;
    OSRestoreInterrupts(enabled);
    return before;
}

static void GXDrawDoneInterrupt(s16 interrupt, OSContext* context) {
    u32 interrupts = gGxPe[kInterrupts];
    SetBits(interrupts, 1, 3, 1);
    gGxPe[kInterrupts] = interrupts;
    sDrawDone = 1;
    if (sDrawDoneCallback != NULL) {
        OSContext own;
        OSClearContext(&own);
        OSSetCurrentContext(&own);
        sDrawDoneCallback();
        OSClearContext(&own);
        OSSetCurrentContext(context);
    }
    OSWakeupThread(&sDrawDoneQueue);
}

void GXMiscInit(void) {
    u32 interrupts;
    OSSetInterruptHandler(18, GXTokenInterrupt);
    OSSetInterruptHandler(19, GXDrawDoneInterrupt);
    OSInitThreadQueue(&sDrawDoneQueue);
    OSUnmaskInterrupts(0x2000);
    OSUnmaskInterrupts(0x1000);
    interrupts = gGxPe[kInterrupts];
    SetBits(interrupts, 1, 2, 1);           /* both are dealt with */
    SetBits(interrupts, 1, 3, 1);
    SetBits(interrupts, 1, 0, 1);           /* and may come */
    SetBits(interrupts, 1, 1, 1);
    gGxPe[kInterrupts] = interrupts;
}
