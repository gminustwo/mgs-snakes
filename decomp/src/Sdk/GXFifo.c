#include "Sdk/GXCommand.h"
#include "Sdk/OS.h"
#include "Sdk/PPCArch.h"

/* The ring in main memory through which the commands go: the processor writes it, the chip reads it. */

/* gGxPi */
enum { kWriteBase = 3, kWriteTop = 4, kWriteAt = 5 };

/* gGxCp; an address takes two, the low half first */
enum {
    kStatus = 0,
    kEnable = 1,
    kClear = 2,
    kBase = 16,
    kTop = 18,
    kHigh = 20,
    kLow = 22,
    kDistance = 24,
    kChipWriteAt = 26,
    kReadAt = 28,
    kBreakpoint = 30
};

static GXFifoObj* sCpuFifo;
static GXFifoObj* sGpFifo;
static OSThread* sThread;           /* it waits while there is too much */
static u8 sLinked;                  /* both use the same */
static s32 sThreadWaits;
static GXCallback sBreakCallback;
static u32 sOverflows;
void* gGxBreakpoint;

#define PHYSICAL(address) ((u32)(address) & 0x3FFFFFFF)
#define VIRTUAL(physical) ((u8*)((physical) + 0x80000000))
#define WRAPPED 0x4000000           /* in kWriteAt */

#define CpRead(index) (gGxCp[(index) + 1] << 16 | gGxCp[index])

static void GXFifoReadEnable(void);
static void GXFifoReadDisable(void);
static void GXFifoLink(u8 linked);
static void GXWriteGatherInterruptEnable(u8 overHigh, u8 underLow);
static void GXInterruptStatusReset(u8 overHigh, u8 underLow);

static void GXCommandInterrupt(s16 interrupt, OSContext* context) {
    gGx->mCpStatus = gGxCp[kStatus];
    if ((gGx->mCpEnable >> 3 & 1) && (gGx->mCpStatus >> 1 & 1)) {
        OSResumeThread(sThread);
        sThreadWaits = 0;
        GXInterruptStatusReset(1, 1);
        GXWriteGatherInterruptEnable(1, 0);
    }
    if ((gGx->mCpEnable >> 2 & 1) && (gGx->mCpStatus & 1)) {
        sOverflows++;
        GXWriteGatherInterruptEnable(0, 1);
        GXInterruptStatusReset(1, 0);
        sThreadWaits = 1;
        OSSuspendThread(sThread);
    }
    if ((gGx->mCpEnable >> 5 & 1) && (gGx->mCpStatus >> 4 & 1)) {
        SetBits(gGx->mCpEnable, 1, 5, 0);
        gGxCp[kEnable] = gGx->mCpEnable;
        if (sBreakCallback != NULL) {
            OSContext own;
            OSClearContext(&own);
            OSSetCurrentContext(&own);
            sBreakCallback();
            OSClearContext(&own);
            OSSetCurrentContext(context);
        }
    }
}

void GXInitFifoBase(GXFifoObj* fifo, void* memory, u32 size) {
    fifo->mBase = memory;
    fifo->mTop = (u8*)memory + size - 4;
    fifo->mSize = size;
    fifo->mDistance = 0;
    GXInitFifoLimits(fifo, size - 0x4000, size >> 1 & ~31);
    GXInitFifoPtrs(fifo, memory, memory);
}

void GXInitFifoPtrs(GXFifoObj* fifo, void* read, void* write) {
    s32 enabled = OSDisableInterrupts();
    s32 distance;
    fifo->mRead = read;
    fifo->mWrite = write;
    distance = (u8*)write - (u8*)read;
    fifo->mDistance = distance;
    if (fifo->mDistance < 0) fifo->mDistance += fifo->mSize;
    OSRestoreInterrupts(enabled);
}

void GXInitFifoLimits(GXFifoObj* fifo, u32 high, u32 low) {
    fifo->mHigh = high;
    fifo->mLow = low;
}

#define SEND_CPU_FIFO(fifo)                                 \
    do {                                                    \
        u32 at;                                             \
        gGxPi[kWriteBase] = PHYSICAL((fifo)->mBase);        \
        gGxPi[kWriteTop] = PHYSICAL((fifo)->mTop);          \
        at = 0;                                             \
        MoveBits(at, 21, 5, (u32)(fifo)->mWrite, 5);         \
        SetBits(at, 1, 26, 0);                              \
        gGxPi[kWriteAt] = at;                               \
    } while (0)

void GXSetCPUFifo(GXFifoObj* fifo) {
    s32 enabled = OSDisableInterrupts();
    sCpuFifo = fifo;
    if (fifo == sGpFifo) {
        SEND_CPU_FIFO(fifo);
        sLinked = 1;
        GXInterruptStatusReset(1, 1);
        GXWriteGatherInterruptEnable(1, 0);
        GXFifoLink(1);
    } else {
        if (sLinked) {
            GXFifoLink(0);
            sLinked = 0;
        }
        GXWriteGatherInterruptEnable(0, 0);
        SEND_CPU_FIFO(fifo);
    }
    PPCSync();
    OSRestoreInterrupts(enabled);
}

void GXSetGPFifo(GXFifoObj* fifo) {
    s32 enabled = OSDisableInterrupts();
    GXFifoReadDisable();
    GXWriteGatherInterruptEnable(0, 0);
    sGpFifo = fifo;
    gGxCp[kBase] = (u32)fifo->mBase;
    gGxCp[kTop] = (u32)fifo->mTop;
    gGxCp[kDistance] = fifo->mDistance;
    gGxCp[kChipWriteAt] = (u32)fifo->mWrite;
    gGxCp[kReadAt] = (u32)fifo->mRead;
    gGxCp[kHigh] = fifo->mHigh;
    gGxCp[kLow] = fifo->mLow;
    gGxCp[kBase + 1] = PHYSICAL(fifo->mBase) >> 16;
    gGxCp[kTop + 1] = PHYSICAL(fifo->mTop) >> 16;
    gGxCp[kDistance + 1] = fifo->mDistance >> 16;
    gGxCp[kChipWriteAt + 1] = PHYSICAL(fifo->mWrite) >> 16;
    gGxCp[kReadAt + 1] = PHYSICAL(fifo->mRead) >> 16;
    gGxCp[kHigh + 1] = fifo->mHigh >> 16;
    gGxCp[kLow + 1] = fifo->mLow >> 16;
    PPCSync();
    if (sCpuFifo == sGpFifo) {
        sLinked = 1;
        GXWriteGatherInterruptEnable(1, 0);
        GXFifoLink(1);
    } else {
        sLinked = 0;
        GXWriteGatherInterruptEnable(0, 0);
        GXFifoLink(0);
    }
    GXInterruptStatusReset(1, 1);
    GXFifoReadEnable();
    OSRestoreInterrupts(enabled);
}

void GXSaveCPUFifo(GXFifoObj* fifo) {
    GXSaveCpuFifo(fifo);
}

void GXSaveCpuFifo(GXFifoObj* fifo) {
    s32 enabled = OSDisableInterrupts();
    GXFlush();
    fifo->mBase = VIRTUAL(gGxPi[kWriteBase]);
    fifo->mTop = VIRTUAL(gGxPi[kWriteTop]);
    fifo->mWrite = VIRTUAL(gGxPi[kWriteAt] & ~WRAPPED);
    if (sLinked) {
        u32 at = CpRead(kReadAt);
        fifo->mRead = VIRTUAL(at);
        fifo->mDistance = CpRead(kDistance);
    } else {
        fifo->mDistance = fifo->mWrite - fifo->mRead;
        if (fifo->mDistance < 0) fifo->mDistance += fifo->mSize;
    }
    OSRestoreInterrupts(enabled);
}

void GXGetGPStatus(u8* overHigh, u8* underLow, u8* readIdle, u8* commandIdle, u8* breakpoint) {
    gGx->mCpStatus = gGxCp[kStatus];
    *overHigh = gGx->mCpStatus & 1;
    *underLow = gGx->mCpStatus >> 1 & 1;
    *readIdle = gGx->mCpStatus >> 2 & 1;
    *commandIdle = gGx->mCpStatus >> 3 & 1;
    *breakpoint = gGx->mCpStatus >> 4 & 1;
}

void GXGetFifoPtrs(GXFifoObj* fifo, void** read, void** write) {
    if (fifo == sCpuFifo) fifo->mWrite = VIRTUAL(gGxPi[kWriteAt] & ~WRAPPED);
    if (fifo == sGpFifo) {
        u32 at = CpRead(kReadAt);
        fifo->mRead = VIRTUAL(at);
        fifo->mDistance = CpRead(kDistance);
    } else {
        fifo->mDistance = fifo->mWrite - fifo->mRead;
        if (fifo->mDistance < 0) fifo->mDistance += fifo->mSize;
    }
    *read = fifo->mRead;
    *write = fifo->mWrite;
}

GXCallback GXSetBreakPtCallback(GXCallback callback) {
    GXCallback before = sBreakCallback;
    s32 enabled = OSDisableInterrupts();
    sBreakCallback = callback;
    OSRestoreInterrupts(enabled);
    return before;
}

void GXEnableBreakPt(void* place) {
    s32 enabled = OSDisableInterrupts();
    GXFifoReadDisable();
    gGxCp[kBreakpoint] = (u32)place;
    gGxCp[kBreakpoint + 1] = PHYSICAL(place) >> 16;
    SetBits(gGx->mCpEnable, 1, 1, 1);
    SetBits(gGx->mCpEnable, 1, 5, 1);
    gGxCp[kEnable] = gGx->mCpEnable;
    gGxBreakpoint = place;
    GXFifoReadEnable();
    OSRestoreInterrupts(enabled);
}

void GXFifoInit(void) {
    OSSetInterruptHandler(17, GXCommandInterrupt);
    OSUnmaskInterrupts(0x4000);
    sThread = OSGetCurrentThread();
    sThreadWaits = 0;
    sCpuFifo = NULL;
    sGpFifo = NULL;
}

static void GXFifoReadEnable(void) {
    SetBits(gGx->mCpEnable, 1, 0, 1);
    gGxCp[kEnable] = gGx->mCpEnable;
}

static void GXFifoReadDisable(void) {
    SetBits(gGx->mCpEnable, 1, 0, 0);
    gGxCp[kEnable] = gGx->mCpEnable;
}

static void GXFifoLink(u8 linked) {
    SetBits(gGx->mCpEnable, 1, 4, linked ? 1 : 0);
    gGxCp[kEnable] = gGx->mCpEnable;
}

static void GXWriteGatherInterruptEnable(u8 overHigh, u8 underLow) {
    SetBits(gGx->mCpEnable, 1, 2, overHigh);
    SetBits(gGx->mCpEnable, 1, 3, underLow);
    gGxCp[kEnable] = gGx->mCpEnable;
}

static void GXInterruptStatusReset(u8 overHigh, u8 underLow) {
    SetBits(gGx->mCpClear, 1, 0, overHigh);
    SetBits(gGx->mCpClear, 1, 1, underLow);
    gGxCp[kClear] = gGx->mCpClear;
}

/* Lets the chip forget what is still in the queue: it is given an empty one for a moment. */
void GXCleanGPFifo(void) {
    GXFifoObj empty;
    GXFifoObj* gp = GXGetGPFifo();
    GXFifoObj* cpu;
    void* base;
    GXFifoObj* to;
    if (gp == NULL) return;
    cpu = GXGetCPUFifo();
    base = gp->mBase;
    to = &empty;
    *to = *gp;
    GXInitFifoPtrs(&empty, base, base);
    GXSetGPFifo(&empty);
    if (cpu == gp) GXSetCPUFifo(&empty);
    GXInitFifoPtrs(gp, base, base);
    GXSetGPFifo(gp);
    if (cpu == gp) GXSetCPUFifo(cpu);
}

OSThread* GXSetCurrentGXThread(void) {
    s32 enabled = OSDisableInterrupts();
    OSThread* before = sThread;
    sThread = OSGetCurrentThread();
    OSRestoreInterrupts(enabled);
    return before;
}

GXFifoObj* GXGetCPUFifo(void) {
    return sCpuFifo;
}

GXFifoObj* GXGetGPFifo(void) {
    return sGpFifo;
}

u32 GXGetOverflowCount(void) {
    return sOverflows;
}

u32 GXResetOverflowCount(void) {
    u32 before = sOverflows;
    sOverflows = 0;
    return before;
}
