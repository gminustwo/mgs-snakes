#include "Sdk/OSRegisters.h"
#include "Sdk/PPCArch.h"

/* The processor's caches. The first half are the original's assembly functions: C has no words for these instructions. */

enum { kLine = 32, kMostBlocks = 128 };         /* the second: what one transfer of the locked cache can take */

#define HID0_DCACHE 0x4000u
#define HID0_ICACHE 0x8000u
#define L2_ENABLE 0x80000000u
#define L2_INVALIDATE 0x00200000u
#define L2_BUSY 1u
#define DMA_FAULT 0x00200000u                   /* in the machine state that a machine check leaves */
#define DMA_ERRORS 0x00F00000u                  /* in HID2, one bit for each of these */
#define DMA_TAG_IN_CACHE 0x00800000u
#define DMA_NORMAL_CACHE 0x00400000u
#define DMA_CACHE_MISS 0x00200000u
#define DMA_OVERFLOW 0x00100000u

#ifdef __MWERKS__

asm void DCEnable(void) {
    nofralloc
    sync
    mfspr r3, HID0
    ori r3, r3, 0x4000
    mtspr HID0, r3
    blr
}

/* Every cache line that a range touches. */
#define EACH_LINE(instruction, at, size, last)      \
    nofralloc;                                      \
    cmplwi size, 0;                                 \
    blelr;                                          \
    clrlwi r5, at, 27;                              \
    add size, size, r5;                             \
    addi size, size, 31;                            \
    srwi size, size, 5;                             \
    mtctr size;                                     \
line:                                               \
    instruction r0, at;                             \
    addi at, at, 32;                                \
    bdnz line;                                      \
    last;                                           \
    blr

asm void DCInvalidateRange(register void* at, register u32 size) { EACH_LINE(dcbi, at, size, ) }
asm void DCFlushRange(register void* at, register u32 size) { EACH_LINE(dcbf, at, size, sc) }
asm void DCStoreRange(register void* at, register u32 size) { EACH_LINE(dcbst, at, size, sc) }
asm void DCFlushRangeNoSync(register void* at, register u32 size) { EACH_LINE(dcbf, at, size, ) }
asm void DCStoreRangeNoSync(register const void* at, register u32 size) { EACH_LINE(dcbst, at, size, ) }
asm void ICInvalidateRange(register void* at, register u32 size) { EACH_LINE(icbi, at, size, sync; isync) }

asm void ICFlashInvalidate(void) {
    nofralloc
    mfspr r3, HID0
    ori r3, r3, 0x800
    mtspr HID0, r3
    blr
}

asm void ICEnable(void) {
    nofralloc
    isync
    mfspr r3, HID0
    ori r3, r3, 0x8000
    mtspr HID0, r3
    blr
}

#define TWELVE_NOPS nop; nop; nop; nop; nop; nop; nop; nop; nop; nop; nop; nop

asm void LCSetUp(void) {
    nofralloc
    mfmsr r5
    ori r5, r5, 0x1000                          /* machine checks */
    mtmsr r5
    lis r3, 0x8000
    li r4, 0x400
    mtctr r4
fill:
    dcbt r0, r3
    dcbst r0, r3
    addi r3, r3, 32
    bdnz fill
    mfspr r4, 920
    oris r4, r4, 0x100F
    mtspr 920, r4
    TWELVE_NOPS
    lis r3, 0xE000
    ori r3, r3, 0x0002
    mtspr DBAT3L, r3
    ori r3, r3, 0x01FE
    mtspr DBAT3U, r3
    isync
    lis r3, 0xE000
    li r6, 0x200
    mtctr r6
    li r6, 0
lock:
    dcbz_l r6, r3
    addi r3, r3, 32
    bdnz lock
    TWELVE_NOPS
    blr
}

#else

/* The same lines in the same order; `sc`, whose handler waits for all writes, becomes a plain sync. */
#define EACH_LINE(instruction, at, size, last)      \
    u32 lines;                                      \
    u8* line = (u8*)(at);                           \
    if (size == 0) return;                          \
    lines = (size + ((u32)line & (kLine - 1)) + kLine - 1) / kLine;     \
    do {                                            \
        instruction(line);                          \
        line += kLine;                              \
    } while (--lines);                              \
    last

void DCEnable(void) {
    __builtin_ppc_sync();
    __builtin_ppc_mtspr(1008, PPCMfhid0() | HID0_DCACHE);
}

void DCInvalidateRange(void* at, u32 size) { EACH_LINE(__builtin_dcbf, at, size, ); }           /* a stand-in: writes back too */
void DCFlushRange(void* at, u32 size) { EACH_LINE(__builtin_dcbf, at, size, __builtin_ppc_sync()); }
void DCStoreRange(void* at, u32 size) { EACH_LINE(__builtin_ppc_dcbst, at, size, __builtin_ppc_sync()); }
void DCFlushRangeNoSync(void* at, u32 size) { EACH_LINE(__builtin_dcbf, at, size, ); }
void DCStoreRangeNoSync(const void* at, u32 size) { EACH_LINE(__builtin_ppc_dcbst, at, size, ); }
void ICInvalidateRange(void* at, u32 size) {                    /* a stand-in: clang has no function for icbi */
    EACH_LINE(__builtin_dcbf, at, size, __builtin_ppc_sync());
    __builtin_ppc_isync();
}

void ICFlashInvalidate(void) { __builtin_ppc_mtspr(1008, PPCMfhid0() | 0x800); }

void ICEnable(void) {
    __builtin_ppc_isync();
    __builtin_ppc_mtspr(1008, PPCMfhid0() | HID0_ICACHE);
}

/* A stand-in: C can switch it on, but not lock its lines (dcbz_l) or map its addresses. */
void LCSetUp(void) {
    PPCMtmsr(PPCMfmsr() | 0x1000);
    PPCMthid2(PPCMfhid2() | 0x100F0000);
}

#endif

void LCEnable(void) {
    s32 enabled = OSDisableInterrupts();
    LCSetUp();
    OSRestoreInterrupts(enabled);
}

#ifdef __MWERKS__

asm void LCDisable(void) {
    nofralloc
    lis r3, 0xE000
    li r4, 0x200
    mtctr r4
line:
    dcbi r0, r3
    addi r3, r3, 32
    bdnz line
    mfspr r4, 920
    rlwinm r4, r4, 0, 4, 2
    mtspr 920, r4
    blr
}

/* A block has 32 bytes; 0 stands for 128 of them. */
asm void LCLoadBlocks(register void* cached, register void* from, register u32 blocks) {
    nofralloc
    rlwinm r6, blocks, 30, 27, 31
    clrlwi from, from, 4
    or r6, r6, from
    mtspr DMA_U, r6
    rlwinm r6, blocks, 2, 28, 29
    or r6, r6, cached
    ori r6, r6, 0x12
    mtspr DMA_L, r6
    blr
}

#else

void LCDisable(void) {                                          /* a stand-in: writes back too */
    u32 line;
    for (line = 0xE0000000; line != 0xE0004000; line += kLine) __builtin_dcbf((void*)line);
    PPCMthid2(PPCMfhid2() & ~0x10000000);
}

void LCLoadBlocks(void* cached, void* from, u32 blocks) {
    __builtin_ppc_mtspr(922, (blocks >> 2 & 31) | ((u32)from & 0x0FFFFFFF));
    __builtin_ppc_mtspr(923, (blocks << 2 & 12) | (u32)cached | 0x12);
}

#endif

u32 LCLoadData(void* to, void* from, u32 size) {
    u32 blocks = (size + kLine - 1) / kLine;
    u32 transfers = (blocks + kMostBlocks - 1) / kMostBlocks;
    while (blocks > 0) {
        if (blocks < kMostBlocks) {
            LCLoadBlocks(to, from, blocks);
            blocks = 0;
        } else {
            LCLoadBlocks(to, from, 0);
            blocks -= kMostBlocks;
            to = (u8*)to + kMostBlocks * kLine;
            from = (u8*)from + kMostBlocks * kLine;
        }
    }
    return transfers;
}

#ifdef __MWERKS__
asm void LCQueueWait(register u32 left) {
    nofralloc
wait:
    mfspr r4, 920
    rlwinm r4, r4, 8, 28, 31
    cmpw r4, left
    bgt wait
    blr
}
#else
void LCQueueWait(u32 left) {
    while ((s32)(PPCMfhid2() >> 24 & 15) > (s32)left) {}
}
#endif

static inline void L2Disable(void) {
    PPC_SYNC();
    PPCMtl2cr(PPCMfl2cr() & ~L2_ENABLE);
    PPC_SYNC();
}

void L2GlobalInvalidate(void) {
    L2Disable();
    PPCMtl2cr(PPCMfl2cr() | L2_INVALIDATE);
    while (PPCMfl2cr() & L2_BUSY) {}
    PPCMtl2cr(PPCMfl2cr() & ~L2_INVALIDATE);
    while (PPCMfl2cr() & L2_BUSY) DBPrintf(">>> L2 INVALIDATE : SHOULD NEVER HAPPEN\n");
}

static inline void L2SetUp(void) {
    u32 state = PPCMfmsr();
    PPC_SYNC();
    PPCMtmsr(0x30);                             /* only address translation */
    PPC_SYNC();
    L2Disable();
    L2GlobalInvalidate();
    PPCMtmsr(state);
}

static inline void L2Enable(void) { PPCMtl2cr((PPCMfl2cr() | L2_ENABLE) & ~L2_INVALIDATE); }

static void OnMachineCheck(u16 error, OSContext* context, ...) {
    u32 hid2 = PPCMfhid2();
    OSReport("Machine check received\n");
    OSReport("HID2 = 0x%x   SRR1 = 0x%x\n", hid2, context->mSrr1);
    if (!(hid2 & DMA_ERRORS) || !(context->mSrr1 & DMA_FAULT)) {
        OSReport("Machine check was not DMA/locked cache related\n");
        OSDumpContext(context);
        PPCHalt();
    }
    OSReport("DMAErrorHandler(): An error occurred while processing DMA.\n");
    OSReport("The following errors have been detected and cleared :\n");
    if (hid2 & DMA_TAG_IN_CACHE) OSReport("\t- Requested a locked cache tag that was already in the cache\n");
    if (hid2 & DMA_NORMAL_CACHE) OSReport("\t- DMA attempted to access normal cache\n");
    if (hid2 & DMA_CACHE_MISS) OSReport("\t- DMA missed in data cache\n");
    if (hid2 & DMA_OVERFLOW) OSReport("\t- DMA queue overflowed\n");
    PPCMthid2(hid2);
}

void OSInitCache(void) {
    if (!(PPCMfhid0() & HID0_ICACHE)) {
        ICEnable();
        DBPrintf("L1 i-caches initialized\n");
    }
    if (!(PPCMfhid0() & HID0_DCACHE)) {
        DCEnable();
        DBPrintf("L1 d-caches initialized\n");
    }
    if (!(PPCMfl2cr() & L2_ENABLE)) {
        L2SetUp();
        L2Enable();
        DBPrintf("L2 cache initialized\n");
    }
    OSSetErrorHandler(1, OnMachineCheck);
    DBPrintf("Locked cache machine check handler installed\n");
}
