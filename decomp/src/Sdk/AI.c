#include "Sdk/AI.h"

#include "Sdk/Hardware.h"
#include "Sdk/OS.h"

enum { kDspControl = 5, kDmaAddressHigh = 24, kDmaAddressLow, kDmaBlocks = 27 };     /* gDspRegs */
enum { kStreamInterrupt = 0x8, kOtherInterrupts = 0xA0 };                            /* gDspRegs[kDspControl] */
enum { kDmaRuns = 0x8000 };                                                          /* gDspRegs[kDmaBlocks] */

enum { kControl, kVolume, kSamples, kTrigger };                                      /* gAiRegs */
enum {                                                                               /* gAiRegs[kControl] */
    kPlay = 0x1,
    kStream48 = 0x2,
    kTriggered = 0x8,
    kClearSamples = 0x20,
    kDsp32 = 0x40
};

typedef void (*AISCallback)(u32 samples);

static const char* sVersion = "<< Dolphin SDK - AI\trelease build: Apr 17 2003 12:33:54 (0x2301) >>";
static AISCallback sStreamCallback;
static AIDCallback sDmaCallback;
static u8* sCallbackStack;
static u8* sOldStack;
static s32 sInitialized;
static s32 sInCallback;             /* one that takes too long isn't called again inside itself */
static s64 sTicks32;                /* from one sample to the other's when the rate changes, one way */
static s64 sTicks48;                /* and the other */
static s64 sShortWait;
static s64 sLongWait;
static s64 sTolerance;

static void AISrcInit(void);
static void AICallOnStack(AIDCallback callback);

AIDCallback AIRegisterDMACallback(AIDCallback callback) {
    AIDCallback old;
    s32 enabled;
    old = sDmaCallback;
    enabled = OSDisableInterrupts();
    sDmaCallback = callback;
    OSRestoreInterrupts(enabled);
    return old;
}

void AIInitDMA(u32 address, u32 bytes) {
    s32 enabled = OSDisableInterrupts();
    gDspRegs[kDmaAddressHigh] = (gDspRegs[kDmaAddressHigh] & ~0x3FF) | address >> 16;
    gDspRegs[kDmaAddressLow] = (gDspRegs[kDmaAddressLow] & ~0xFFE0) | (address & 0xFFFF);
    gDspRegs[kDmaBlocks] = (gDspRegs[kDmaBlocks] & ~0x7FFF) | (u16)(bytes >> 5);
    OSRestoreInterrupts(enabled);
}

void AIStartDMA(void) { gDspRegs[kDmaBlocks] = gDspRegs[kDmaBlocks] | kDmaRuns; }

void AISetStreamPlayState(u32 state) {
    if (state == AIGetStreamPlayState()) return;
    if (AIGetStreamSampleRate() == 0 && state == 1) {
        s32 enabled;
        u8 right = AIGetStreamVolRight();
        u8 left = AIGetStreamVolLeft();
        AISetStreamVolRight(0);
        AISetStreamVolLeft(0);
        enabled = OSDisableInterrupts();
        AISrcInit();
        gAiRegs[kControl] = (gAiRegs[kControl] & ~kClearSamples) | kClearSamples;
        gAiRegs[kControl] = (gAiRegs[kControl] & ~kPlay) | kPlay;
        OSRestoreInterrupts(enabled);
        AISetStreamVolLeft(right);      /* the two sides are swapped */
        AISetStreamVolRight(left);
    } else {
        gAiRegs[kControl] = (gAiRegs[kControl] & ~kPlay) | state;
    }
}

u32 AIGetStreamPlayState(void) { return gAiRegs[kControl] & kPlay; }

void AISetDSPSampleRate(u32 rate) {
    if (rate == AIGetDSPSampleRate()) return;
    gAiRegs[kControl] = gAiRegs[kControl] & ~kDsp32;
    if (rate == 0) {
        s32 enabled;
        u32 streamRate, state;
        u8 left = AIGetStreamVolLeft();
        u8 right = AIGetStreamVolRight();
        state = AIGetStreamPlayState();
        streamRate = AIGetStreamSampleRate();
        AISetStreamVolLeft(0);
        AISetStreamVolRight(0);
        enabled = OSDisableInterrupts();
        AISrcInit();
        gAiRegs[kControl] = (gAiRegs[kControl] & ~kClearSamples) | kClearSamples;
        gAiRegs[kControl] = (gAiRegs[kControl] & ~kStream48) | streamRate << 1;
        gAiRegs[kControl] = (gAiRegs[kControl] & ~kPlay) | state;
        gAiRegs[kControl] = gAiRegs[kControl] | kDsp32;
        OSRestoreInterrupts(enabled);
        AISetStreamVolLeft(left);
        AISetStreamVolRight(right);
    }
}

u32 AIGetDSPSampleRate(void) { return (gAiRegs[kControl] >> 6 & 1) ^ 1; }

void AISetStreamSampleRate(u32 rate) {
    s32 enabled;
    u32 state;
    u8 left, right;
    u32 dspRate;
    if (rate == AIGetStreamSampleRate()) return;
    state = AIGetStreamPlayState();
    left = AIGetStreamVolLeft();
    right = AIGetStreamVolRight();
    AISetStreamVolRight(0);
    AISetStreamVolLeft(0);
    dspRate = gAiRegs[kControl] & kDsp32;
    gAiRegs[kControl] = gAiRegs[kControl] & ~kDsp32;
    enabled = OSDisableInterrupts();
    AISrcInit();
    gAiRegs[kControl] = gAiRegs[kControl] | dspRate;
    gAiRegs[kControl] = (gAiRegs[kControl] & ~kClearSamples) | kClearSamples;
    gAiRegs[kControl] = (gAiRegs[kControl] & ~kStream48) | rate << 1;
    OSRestoreInterrupts(enabled);
    AISetStreamPlayState(state);
    AISetStreamVolLeft(left);
    AISetStreamVolRight(right);
}

u32 AIGetStreamSampleRate(void) { return gAiRegs[kControl] >> 1 & 1; }

void AISetStreamVolLeft(u8 volume) { gAiRegs[kVolume] = (gAiRegs[kVolume] & ~0xFF) | (volume & 0xFF); }

u8 AIGetStreamVolLeft(void) { return gAiRegs[kVolume]; }

void AISetStreamVolRight(u8 volume) { gAiRegs[kVolume] = (gAiRegs[kVolume] & ~0xFF00) | (volume & 0xFF) << 8; }

u8 AIGetStreamVolRight(void) { return gAiRegs[kVolume] >> 8; }

static void AIStreamInterrupt(s16 interrupt, OSContext* context);
static void AIDmaInterrupt(s16 interrupt, OSContext* context);

#define TICKS_OF_NS(ns) (((ns) * (TICKS_PER_SECOND / 125000)) / 8000)

void AIInit(u8* stack) {
    if (sInitialized == 1) return;
    OSRegisterVersion(sVersion);
    sTicks32 = TICKS_OF_NS(31524);
    sTicks48 = TICKS_OF_NS(42024);
    sShortWait = TICKS_OF_NS(42000);
    sLongWait = TICKS_OF_NS(63000);
    sTolerance = TICKS_OF_NS(3000);
#ifndef __MWERKS__
    gAiRegs[kControl] = (gAiRegs[kControl] & ~kClearSamples) | kClearSamples;          /* the game's compiler moves it here, before the volumes */
#endif
    AISetStreamVolRight(0);
    AISetStreamVolLeft(0);
    gAiRegs[kTrigger] = 0;
#ifdef __MWERKS__
    gAiRegs[kControl] = (gAiRegs[kControl] & ~kClearSamples) | kClearSamples;
#endif
    AISetStreamSampleRate(1);
    AISetDSPSampleRate(0);
    sStreamCallback = NULL;
    sDmaCallback = NULL;
    sCallbackStack = stack;
    OSSetInterruptHandler(5, AIDmaInterrupt);
    OSUnmaskInterrupts(0x4000000);
    OSSetInterruptHandler(8, AIStreamInterrupt);
    OSUnmaskInterrupts(0x800000);
    sInitialized = 1;
}

static void AIStreamInterrupt(s16 interrupt, OSContext* context) {
    OSContext own;
    gAiRegs[kControl] = gAiRegs[kControl] | kTriggered;
    OSClearContext(&own);
    OSSetCurrentContext(&own);
    if (sStreamCallback != NULL) sStreamCallback(gAiRegs[kSamples]);
    OSClearContext(&own);
    OSSetCurrentContext(context);
}

static void AIDmaInterrupt(s16 interrupt, OSContext* context) {
    OSContext own;
    u16 control = gDspRegs[kDspControl];
    gDspRegs[kDspControl] = (control & ~kOtherInterrupts) | kStreamInterrupt;
    OSClearContext(&own);
    OSSetCurrentContext(&own);
    if (sDmaCallback != NULL && sInCallback == 0) {
        sInCallback = 1;
        if (sCallbackStack != NULL) {
            AICallOnStack(sDmaCallback);
        } else {
            sDmaCallback();
        }
        sInCallback = 0;
    }
    OSClearContext(&own);
    OSSetCurrentContext(context);
}

#ifdef __MWERKS__
static asm void AICallOnStack(register AIDCallback callback) {
    fralloc
    lis r5, sOldStack@ha
    addi r5, r5, sOldStack@l
    stw r1, 0(r5)
    lis r5, sCallbackStack@ha
    addi r5, r5, sCallbackStack@l
    lwz r1, 0(r5)
    addi r1, r1, -8
    mtlr callback
    blrl
    lis r5, sOldStack@ha
    addi r5, r5, sOldStack@l
    lwz r1, 0(r5)
    frfree
    blr
}
#else
/* C can't change the stack, so the test runs see only the call; that the stack is another one is compared by match.py alone. */
static void AICallOnStack(AIDCallback callback) { callback(); }
#endif

/* The converter from 32 to 48 kHz starts in one of several states. This one switches the rate until the time between two samples
   shows a good one, then waits for the right moment to go on. */
static void AISrcInit(void) {
    u32 samples;
    s64 took, shorter, tolerance;
    s64 start = 0;
    s64 end = 0;
    u32 done = 0;
    s64 wait = 0;
    while (!done) {
        gAiRegs[kControl] = (gAiRegs[kControl] & ~kClearSamples) | kClearSamples;
        gAiRegs[kControl] = gAiRegs[kControl] & ~kStream48;
        gAiRegs[kControl] = (gAiRegs[kControl] & ~kPlay) | kPlay;
        samples = gAiRegs[kSamples];
        while (samples == gAiRegs[kSamples]) {}
        start = OSGetTime();

        gAiRegs[kControl] = (gAiRegs[kControl] & ~kStream48) | kStream48;
        gAiRegs[kControl] = (gAiRegs[kControl] & ~kPlay) | kPlay;
        samples = gAiRegs[kSamples];
        while (samples == gAiRegs[kSamples]) {}
        end = OSGetTime();

        took = end - start;
        gAiRegs[kControl] = gAiRegs[kControl] & ~kStream48;
        gAiRegs[kControl] = gAiRegs[kControl] & ~kPlay;
        shorter = sTicks32;
        tolerance = sTolerance;
        if (took < shorter - tolerance) {
            wait = sShortWait;
            done = 1;
        } else if (took >= sTicks32 + sTolerance && took < sTicks48 - sTolerance) {
            wait = sLongWait;
            done = 1;
        } else {
            done = 0;
        }
    }
    while (end + wait > OSGetTime()) {}
}
