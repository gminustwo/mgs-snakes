#include "Engine/BootPager.h"
#include "Sdk/AR.h"
#include "Sdk/OS.h"
#include "Sdk/VM.h"

/* Brings the pages of the paged memory (Sdk/VM.h) from the sound memory when they are touched. */

#define PAGE(address) ((address) & ~(kVMPageSize - 1))
#define BUS_CLOCK (*(u32*)0x800000F8)
#define MICROSECONDS(ticks) ((ticks) * 8 / (BUS_CLOCK / 4 / 125000))

typedef void (*PagerWatch)(u32 address, u32 memory, u32 frame, u32 microseconds, s32 wrote);

static u32 sPoolSize;
static u32 sPool;                   /* the main memory that pages are brought to */
static u32 sAramSize;
static u32 sFrames;
static PagerWatch sWatch;           /* never set */
static s32 sIsReady;
static u32 sAramStart = 0x4000;

static void MakePool(void);
static void PageIn(u32 address);

void VMSetup(u32 poolSize, u32 aramStart, u32 aramSize) {
    s32 enabled;

    if (!sIsReady) {
        enabled = OSDisableInterrupts();
        sIsReady = 1;
        sAramStart = aramStart;
        sAramSize = aramSize;
        sPoolSize = poolSize;
        sFrames = poolSize >> 12;
        VMBaseInit(PageIn);
        VMInitAramOfPages();
        VMInitAramPages();
        MakePool();
        OSRestoreInterrupts(enabled);
    }
}

static u32 FrameMemory(u32 frame) {
    return sPool + (frame << 12);
}

u32 VMGetFrameCount(void) {
    return sFrames;
}

u32 VMGetAramSize(void) {
    return sAramSize;
}

u32 VMGetAramStart(void) {
    return sAramStart;
}

static void MakePool(void) {
    sPool = (u32)OSGetArenaLo();
    OSSetArenaLo((void*)(sPool + sPoolSize));
}

static void PageIn(u32 address) {
    u32 start;
    s32 enabled;
    s32 wrote;
    u32 frame;
    u32 memory;
    u32 page;
    s32 interrupt;
    u32 old;

    enabled = OSDisableInterrupts();
    start = MICROSECONDS(OSGetTime());
    page = PAGE(address);
    wrote = 0;
    frame = VMTakeFrame();
    memory = FrameMemory(frame);
    old = VMPageInFrame(frame);
    while (ARGetDMAStatus()) {
    }
    interrupt = ARGetInterruptStatus();
    if (old) {
        if (VMPageWasWritten(old)) {
            VMMarkStored(old);
            wrote = 1;
            DCFlushRange((void*)memory, kVMPageSize);
            ARStartDMA(kArToSoundMemory, memory, VMAramOf(old), kVMPageSize);
            while (ARGetDMAStatus()) {
            }
        }
        VMUnmapPage(old, frame);
    }
    if (VMIsStored(page)) {
        ARStartDMA(kArToMainMemory, memory, VMAramOf(page), kVMPageSize);
        while (ARGetDMAStatus()) {
        }
        DCInvalidateRange((void*)memory, kVMPageSize);
        ICInvalidateRange((void*)memory, kVMPageSize);
    } else if (!VMIsAllocated(page)) {
        VMNotAllocated(page);
    }
    if (!interrupt) ARClearInterrupt();
    VMMapPage(page, memory, frame);
    OSRestoreInterrupts(enabled);
    if (sWatch) sWatch(address, memory, frame, (u32)MICROSECONDS(OSGetTime()) - start, wrote);
}

/* Writes one page to the sound memory. */
static void StorePage(u32 page) {
    u32 memory;
    s32 interrupt;
    s32 enabled;

    memory = VMPageMemory(page);
    enabled = OSDisableInterrupts();
    while (ARGetDMAStatus()) {
    }
    interrupt = ARGetInterruptStatus();
    DCFlushRange((void*)memory, kVMPageSize);
    ARStartDMA(kArToSoundMemory, memory, VMAramOf(page), kVMPageSize);
    while (ARGetDMAStatus()) {
    }
    if (!interrupt) ARClearInterrupt();
    OSRestoreInterrupts(enabled);
    VMMarkStored(page);
}

void VMStoreAll(void) {
    VMForEachWritten(StorePage);
}

/* The exception of an instruction on a page that isn't there. */
void VMFetchFault(OSContext* context, u32 address) {
    OSContext own;

    OSClearContext(&own);
    OSSetCurrentContext(&own);
    PageIn(context->mSrr0);
    OSSetCurrentContext(context);
    OSLoadContext(context);
}
