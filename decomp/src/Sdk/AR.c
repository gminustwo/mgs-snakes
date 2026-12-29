#include "Sdk/AR.h"

#include "Runtime/String.h"
#include "Sdk/Hardware.h"
#include "Sdk/OS.h"

enum {                                      /* gDspRegs */
    kControl = 5,
    kSize = 9,
    kMode = 11,
    kRefresh = 13,
    kMainHigh = 16,
    kMainLow,
    kSoundHigh,
    kSoundLow,
    kLengthHigh,
    kLengthLow
};
enum { kArInterrupt = 0x20, kOtherInterrupts = 0x88, kDmaRuns = 0x200 };        /* gDspRegs[kControl] */
enum { kToMain = 0x8000 };                                                      /* gDspRegs[kLengthHigh] */

enum { kFirstFree = 0x4000 };               /* the sound processor's own programs keep what lies before */
enum { kProbe = 0x20 };                     /* bytes */

static const char* sVersion = "<< Dolphin SDK - AR\trelease build: Apr 17 2003 12:33:55 (0x2301) >>";
static ARCallback sCallback;
static u32 sSize;
static u32 sBuiltIn;
static u32 sPluggedIn;
static u32 sTop;
static u32 sFreeBlocks;
static u32* sBlockLengths;
static s32 sInitialized;

/* The debugger reads it, so it goes past the cache */
#define gSizeForDebugger (*(u32*)0xC00000D0)

static void ARInterrupt(s16 interrupt, OSContext* context);
static void ARCheckSize(void);

ARCallback ARRegisterDMACallback(ARCallback callback) {
    ARCallback old;
    s32 enabled;
    old = sCallback;
    enabled = OSDisableInterrupts();
    sCallback = callback;
    OSRestoreInterrupts(enabled);
    return old;
}

u32 ARGetDMAStatus(void) {
    s32 enabled;
    u32 status;
    enabled = OSDisableInterrupts();
    status = gDspRegs[kControl] & kDmaRuns;
    OSRestoreInterrupts(enabled);
    return status;
}

void ARStartDMA(u32 type, u32 mainMemory, u32 soundMemory, u32 length) {
    s32 enabled = OSDisableInterrupts();
    gDspRegs[kMainHigh] = (gDspRegs[kMainHigh] & ~0x3FF) | mainMemory >> 16;
    gDspRegs[kMainLow] = (gDspRegs[kMainLow] & ~0xFFE0) | (mainMemory & 0xFFFF);
    gDspRegs[kSoundHigh] = (gDspRegs[kSoundHigh] & ~0x3FF) | soundMemory >> 16;
    gDspRegs[kSoundLow] = (gDspRegs[kSoundLow] & ~0xFFE0) | (soundMemory & 0xFFFF);
    gDspRegs[kLengthHigh] = (gDspRegs[kLengthHigh] & ~kToMain) | type << 15;
    gDspRegs[kLengthHigh] = (gDspRegs[kLengthHigh] & ~0x3FF) | length >> 16;
    gDspRegs[kLengthLow] = (gDspRegs[kLengthLow] & ~0xFFE0) | (length & 0xFFFF);
    OSRestoreInterrupts(enabled);
}

u32 ARAlloc(u32 length) {
    u32 at;
    s32 enabled = OSDisableInterrupts();
    at = sTop;
    sTop += length;
    *sBlockLengths = length;
    sBlockLengths++;
    sFreeBlocks--;
    OSRestoreInterrupts(enabled);
    return at;
}

u32 ARInit(u32* blockLengths, u32 blocks) {
    s32 enabled;
    if (sInitialized == 1) return kFirstFree;
    OSRegisterVersion(sVersion);
    enabled = OSDisableInterrupts();
    sCallback = NULL;
    OSSetInterruptHandler(6, ARInterrupt);
    OSUnmaskInterrupts(0x2000000);
    sTop = kFirstFree;
    sFreeBlocks = blocks;
    sBlockLengths = blockLengths;
    gDspRegs[kRefresh] = (gDspRegs[kRefresh] & 0xFF) | (gDspRegs[kRefresh] & ~0xFF);
    ARCheckSize();
    sInitialized = 1;
    OSRestoreInterrupts(enabled);
    return sTop;
}

u32 ARGetBaseAddress(void) { return kFirstFree; }

static void ARInterrupt(s16 interrupt, OSContext* context) {
    OSContext own;
    u16 control = gDspRegs[kControl];
    gDspRegs[kControl] = (control & ~kOtherInterrupts) | kArInterrupt;
    OSClearContext(&own);
    OSSetCurrentContext(&own);
    if (sCallback != NULL) sCallback();
    OSClearContext(&own);
    OSSetCurrentContext(context);
}

void ARClearInterrupt(void) {
    u16 control = gDspRegs[kControl];
    gDspRegs[kControl] = (control & ~kOtherInterrupts) | kArInterrupt;
}

u16 ARGetInterruptStatus(void) { return gDspRegs[kControl] & kArInterrupt; }

static void WaitForDma(void) {
    while (gDspRegs[kControl] & kDmaRuns) {}
    ARClearInterrupt();
}

static void Write(u32* from, u32 to, u32 bytes) {
    gDspRegs[kMainHigh] = (gDspRegs[kMainHigh] & ~0x3FF) | (u16)((u32)from >> 16);
    gDspRegs[kMainLow] = (gDspRegs[kMainLow] & ~0xFFE0) | (u16)((u32)from & 0xFFFF);
    gDspRegs[kSoundHigh] = (gDspRegs[kSoundHigh] & ~0x3FF) | (u16)(to >> 16);
    gDspRegs[kSoundLow] = (gDspRegs[kSoundLow] & ~0xFFE0) | (u16)(to & 0xFFFF);
    gDspRegs[kLengthHigh] = gDspRegs[kLengthHigh] & ~kToMain;
    gDspRegs[kLengthHigh] = (gDspRegs[kLengthHigh] & ~0x3FF) | (u16)(bytes >> 16);
    gDspRegs[kLengthLow] = (gDspRegs[kLengthLow] & ~0xFFE0) | (u16)(bytes & 0xFFFF);
    WaitForDma();
}

static void Read(u32* to, u32 from, u32 bytes) {
    gDspRegs[kMainHigh] = (gDspRegs[kMainHigh] & ~0x3FF) | (u16)((u32)to >> 16);
    gDspRegs[kMainLow] = (gDspRegs[kMainLow] & ~0xFFE0) | (u16)((u32)to & 0xFFFF);
    gDspRegs[kSoundHigh] = (gDspRegs[kSoundHigh] & ~0x3FF) | (u16)(from >> 16);
    gDspRegs[kSoundLow] = (gDspRegs[kSoundLow] & ~0xFFE0) | (u16)(from & 0xFFFF);
    gDspRegs[kLengthHigh] = gDspRegs[kLengthHigh] | kToMain;
    gDspRegs[kLengthHigh] = (gDspRegs[kLengthHigh] & ~0x3FF) | (u16)(bytes >> 16);
    gDspRegs[kLengthLow] = (gDspRegs[kLengthLow] & ~0xFFE0) | (u16)(bytes & 0xFFFF);
    WaitForDma();
}

#define ALIGNED(buffer) ((u32*)(((u32)(buffer) + 31) & ~31))

#define KEEP(buffer, from)                  \
    DCInvalidateRange(buffer, kProbe);      \
    Read(buffer, from, kProbe);             \
    PPCSync()

#define READ(from)                          \
    memset(got, 0, kProbe);                 \
    DCFlushRange(got, kProbe);              \
    Read(got, from, kProbe);                \
    PPCSync()

/* Where memory ends or its address lines are wired differently, a write shows up again at another address. The 16 MB built in are
   taken for granted; what may be plugged in behind them is tried. */
static void ARCheckSize(void) {
    u8 mark[63];
    u8 other[63];
    u8 readBack[63];
    u8 kept0[63], kept1[63], kept2[63], kept3[63], kept4[63];
    u32* marks;
    u32* others;
    u32* got;
    u32* keep0;
    u32* keep1;
    u32* keep2;
    u32* keep3;
    u32* keep4;
    u16 mode;
    u32 size;
    u32 i;

    while (!(gDspRegs[kMode] & 1)) {}
    size = sBuiltIn = 0x1000000;
    mode = 3;
    gDspRegs[kSize] = (gDspRegs[kSize] & ~0x3F) | mode | 0x20;

    marks = ALIGNED(mark);
    others = ALIGNED(other);
    got = ALIGNED(readBack);
    keep0 = ALIGNED(kept0);
    keep1 = ALIGNED(kept1);
    keep2 = ALIGNED(kept2);
    keep3 = ALIGNED(kept3);
    keep4 = ALIGNED(kept4);
    for (i = 0; i < 8; i++) {
        marks[i] = 0xDEADBEEF;
        others[i] = 0xBAD0BAD0;
    }
    DCFlushRange(marks, kProbe);
    DCFlushRange(others, kProbe);

    sPluggedIn = 0;
    KEEP(keep0, size);
    Write(marks, size, kProbe);
    READ(size);
    if (got[0] == marks[0]) {
        KEEP(keep1, size + 0x200000);
        KEEP(keep2, size + 0x1000000);
        KEEP(keep3, size + 0x200);
        KEEP(keep4, size + 0x400000);

        Write(others, size + 0x200000, kProbe);
        Write(marks, size, kProbe);
        READ(size + 0x200000);
        if (got[0] == marks[0]) {
            Write(keep0, size, kProbe);
            size += 0x200000;
            sPluggedIn = 0x200000;
        } else {
            Write(others, size + 0x1000000, kProbe);
            Write(marks, size, kProbe);
            READ(size + 0x1000000);
            if (got[0] == marks[0]) {
                Write(keep0, size, kProbe);
                Write(keep1, size + 0x200000, kProbe);
                mode |= 1 << 3;
                size += 0x400000;
                sPluggedIn = 0x400000;
            } else {
                Write(others, size + 0x200, kProbe);
                Write(marks, size, kProbe);
                READ(size + 0x200);
                if (got[0] == marks[0]) {
                    Write(keep0, size, kProbe);
                    Write(keep1, size + 0x200000, kProbe);
                    Write(keep2, size + 0x1000000, kProbe);
                    mode |= 2 << 3;
                    size += 0x800000;
                    sPluggedIn = 0x800000;
                } else {
                    Write(others, size + 0x400000, kProbe);
                    Write(marks, size, kProbe);
                    READ(size + 0x400000);
                    if (got[0] == marks[0]) {
                        Write(keep0, size, kProbe);
                        Write(keep1, size + 0x200000, kProbe);
                        Write(keep2, size + 0x1000000, kProbe);
                        Write(keep3, size + 0x200, kProbe);
                        mode |= 3 << 3;
                        size += 0x1000000;
                        sPluggedIn = 0x1000000;
                    } else {
                        Write(keep0, size, kProbe);
                        Write(keep1, size + 0x200000, kProbe);
                        Write(keep2, size + 0x1000000, kProbe);
                        Write(keep3, size + 0x200, kProbe);
                        Write(keep4, size + 0x400000, kProbe);
                        mode |= 4 << 3;
                        size += 0x2000000;
                        sPluggedIn = 0x2000000;
                    }
                }
            }
        }
        gDspRegs[kSize] = (gDspRegs[kSize] & ~0x3F) | mode;
    }
    gSizeForDebugger = size;
    sSize = size;
}
