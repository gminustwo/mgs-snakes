#include "Sdk/VM.h"
#include "Engine/BootPager.h"
#include "Sdk/OS.h"
#include "Sdk/OSRegisters.h"

/* The processor's side of the paged memory: a page table for segment 7 (0x70000000), and the exceptions for pages that aren't there.
   The processor finds a page's group of 8 entries from the lower bits of its number; which of the 8 it has depends on the upper bits
   alone, so that every page has a fixed place. */
enum { kTableBytes = 0x10000 };
enum { kMapped = 0x80000000, kMemoryMask = 0x0FFFF000, kUsed = 0x100, kWritten = 0x80 };        /* VMTableEntry */
enum { kMsrTranslation = 0x30 };                            /* of instructions and data */
enum { kBranch = 0x48000000, kBranchTo = 0x03FFFFFF };
enum { kDsiVector = 0x80000300, kIsiVector = 0x80000400 };  /* where the processor goes on after an exception */

static VMTableEntry* sTable;
static u32* sPageIn;                /* for each frame the page it holds */
static u8* sLocked;                 /* for each frame whether its page must stay */
static VMPager sPager;
static s32 sInitialized;
static u32 sOldSegment;             /* the processor's registers before */
static u32 sOldTable;

void VMInitTable(void);
void VMInitLocks(void);
void VMInitFrames(void);
void VMSetPager(VMPager pager);
void VMClearTable(void);
void VMClearLocks(void);
void VMClearFrames(void);
void VMForgetPage(u32 page);
void VMForgetAllPages(void);
VMTableEntry* VMEntryOf(u32 page);
u32 VMPageOfEntry(VMTableEntry* entry);
void VMUseTable(void);
void VMSetSdr1(u32 msr, u32 table, u32 to);
void VMSetSdr1Real(u32 msr, u32 table, u32 to);
void VMSetSdr1End(void);
void VMInstallVectors(void);
void VMDsiVector(void);
void VMIsiVector(void);
void VMDsiSave(OSContext* context);
void VMDsiFirst(void);              /* two instructions in VMDsiSave: the vector's first one, and the way back to its second */
void VMDsiBack(void);
void VMDsiGoOn(void);
void VMIsiSave(OSContext* context);
void VMIsiFirst(void);
void VMIsiBack(void);
void VMIsiGoOn(void);
void VMDsiHandler(OSContext* context, u32 address);

/* The table must begin at a multiple of 64 KB. What lies in front of it is used for the smaller ones, as far as they fit there. */
void VMBaseInit(VMPager pager) {
    s32 enabled;
    u32 room;

    if (sInitialized) {
        return;
    }
    enabled = OSDisableInterrupts();
    sInitialized = 1;
    VMSetPager(pager);
    room = kTableBytes - ((u32)OSGetArenaLo() & (kTableBytes - 1));
    if (room >= 0x5000) {
        VMInitLocks();
        VMInitFrames();
        VMInitTable();
    } else if (room >= 0x4000) {
        VMInitFrames();
        VMInitTable();
        VMInitLocks();
    } else if (room >= 0x1000) {
        VMInitLocks();
        VMInitTable();
        VMInitFrames();
    } else {
        VMInitTable();
        VMInitLocks();
        VMInitFrames();
    }
    VMInstallVectors();
    VMUseTable();
    VMForgetAllPages();
    OSRestoreInterrupts(enabled);
}

void VMMapPage(u32 page, u32 memory, u32 frame) {
    VMTableEntry* entry = VMEntryOf(page);

    entry->mUpper = (page & 0x0FC00000) >> 22 | kMapped;
    entry->mLower = memory & kMemoryMask;
    DCStoreRange(entry, sizeof(VMTableEntry));
    VMSetPageInFrame(frame, page);
}

void VMUnmapPage(u32 page, u32 frame) {
    VMTableEntry* entry = VMEntryOf(page);

    entry->mUpper = 0;
    entry->mLower = 0;
    DCStoreRange(entry, sizeof(VMTableEntry));
    VMSetPageInFrame(frame, 0);
    VMLockFrame(frame, 0);
    VMForgetPage(page);
}

s32 VMPageIsMapped(u32 page) {
    return VMEntryOf(page)->mUpper >> 31;
}

u32 VMPageWasUsed(u32 page) {
    return VMEntryOf(page)->mLower >> 8 & 1;
}

s32 VMPageWasWritten(u32 page) {
    return VMEntryOf(page)->mLower >> 7 & 1;
}

void VMSetPageUsed(u32 page, s32 used) {
    VMTableEntry* entry = VMEntryOf(page);

    if (used) {
        entry->mLower |= kUsed;
    } else {
        entry->mLower &= ~kUsed;
    }
}

/* The processor keeps copies of the entries it used last. */
#ifdef __MWERKS__
#define TLBIE(page) asm { tlbie page }
#define TLBSYNC() asm { tlbsync }
#else
#define TLBIE(page) __asm__ volatile("tlbie %0" : : "r"(page))
#define TLBSYNC() __asm__ volatile("tlbsync")
#endif

void VMForgetPage(register u32 page) {
    page &= 0x3F000;
    TLBSYNC();
    TLBIE(page);
}

u32 VMPageMemory(u32 page) {
    return (VMEntryOf(page)->mLower & kMemoryMask) + 0x80000000;
}

u32 VMPageInFrame(u32 frame) {
    return sPageIn[frame];
}

void VMSetPageInFrame(u32 frame, u32 page) {
    sPageIn[frame] = page;
}

s32 VMFrameIsLocked(u32 frame) {
    return sLocked[frame];
}

void VMLockFrame(u32 frame, s32 locked) {
    if (locked) {
        sLocked[frame] = 1;
    } else {
        sLocked[frame] = 0;
    }
}

void VMSetPager(VMPager pager) {
    sPager = pager;
}

void VMInitTable(void) {
    u32 lo = (u32)OSGetArenaLo();

    sTable = (VMTableEntry*)(lo + kTableBytes - (lo & (kTableBytes - 1)));
    OSSetArenaLo((u8*)sTable + kTableBytes);
    VMClearTable();
}

void VMInitLocks(void) {
    sLocked = OSGetArenaLo();
    OSSetArenaLo(sLocked + kVMFrames);
    VMClearLocks();
}

void VMInitFrames(void) {
    sPageIn = OSGetArenaLo();
    OSSetArenaLo(sPageIn + kVMFrames);
    VMClearFrames();
}

void VMClearTable(void) {
    u32 i;

    for (i = 0; i < kTableBytes; i += sizeof(VMTableEntry)) {
        ((VMTableEntry*)((u8*)sTable + i))->mUpper = 0;
        ((VMTableEntry*)((u8*)sTable + i))->mLower = 0;
    }
    DCStoreRange(sTable, kTableBytes);
}

void VMClearLocks(void) {
    u32 i;

    for (i = 0; i < kVMFrames; i++) {
        *(u8*)((u32)sLocked + i) = 0;
    }
}

void VMClearFrames(void) {
    u32 i;

    for (i = 0; i < kVMFrames * sizeof(u32); i += sizeof(u32)) {
        *(u32*)((u32)sPageIn + i) = 0;
    }
}

void VMForEachWritten(void (*function)(u32 page)) {
    u32 i;

    for (i = 0; i < kTableBytes / sizeof(VMTableEntry); i++) {
        VMTableEntry* entry = &sTable[i];

        if ((entry->mUpper & kMapped) && (entry->mLower & kWritten)) {
            function(VMPageOfEntry(entry));
        }
    }
}

VMTableEntry* VMEntryOf(u32 page) {
    return (VMTableEntry*)((u32)sTable | (page >> 6 & 0xFFC0) | (page >> 19 & 0x38));
}

u32 VMPageOfEntry(VMTableEntry* entry) {
    u32 at = (u32)entry - (u32)sTable;

    return kVMStart | (at << 19 & 0x01C00000) | (at << 6 & 0x003FF000);
}

void VMForgetAllPages(void) {
    u32 i;
    register u32 page = 0;

    TLBSYNC();
    for (i = 0; i < 64; i++) {
        TLBIE(page);
        page += kVMPageSize;
    }
}

/* Segment 7 goes through the page table from here on. */
void VMUseTable(void) {
    register u32 segment, msr, table;
    register u32 none = 0;

#ifdef __MWERKS__
    asm {
        mfsr segment, 7
        mtsr 7, none
    }
#else
    __asm__ volatile("mfsr %0, 7\n mtsr 7, %1" : "=&r"(segment) : "r"(none));
#endif
    sOldSegment = segment;
#ifdef __MWERKS__
    asm {
        mfmsr msr
        mfsdr1 table
    }
#else
    msr = __builtin_ppc_mfmsr();
    table = __builtin_ppc_mfspr(25);
#endif
    sOldTable = table;
    table = (table & 0xFFFF) + ((u32)sTable & 0x7FFF0000);
    msr &= ~kMsrTranslation;
    VMSetSdr1(msr, table, 0);
}

#ifdef __MWERKS__
/* The table can be exchanged only while no address is translated. rfi changes the state and jumps in one instruction. */
asm void VMSetSdr1(register u32 msr, register u32 table, register u32 to) {
    nofralloc
    mtsrr1 msr
    lis to, VMSetSdr1Real@ha
    addi to, to, VMSetSdr1Real@l
    clrlwi to, to, 1
    mtsrr0 to
    rfi
}

asm void VMSetSdr1Real(register u32 msr, register u32 table, register u32 to) {
    nofralloc
    sync
    mtsdr1 table
    sync
    mfmsr msr
    ori msr, msr, 0x30
    mtsrr1 msr
    lis to, VMSetSdr1End@ha
    addi to, to, VMSetSdr1End@l
    mtsrr0 to
    rfi
}

asm void VMSetSdr1End(void) {
    nofralloc
    nop
    blr
}
#else
/* Stand-ins from here on: only what the game's compiler makes of the assembly was compared. */
void VMSetSdr1(u32 msr, u32 table, u32 to) { VMSetSdr1Real(msr, table, to); }
void VMSetSdr1Real(u32 msr, u32 table, u32 to) {
    __builtin_ppc_sync();
    __builtin_ppc_mtspr(25, table);
    __builtin_ppc_sync();
    VMSetSdr1End();
}
void VMSetSdr1End(void) {}
#endif

/* The processor may still have the old instruction in its cache. */
#ifdef __MWERKS__
#define FORGET_INSTRUCTION(at)                  \
    PPC_SYNC();                                 \
    {                                           \
        register void* place = (void*)(at);     \
        register u32 offset;                    \
        asm {                                   \
            li offset, 0;                       \
            isync;                              \
            icbi place, offset                  \
        }                                       \
    }
#else
#define FORGET_INSTRUCTION(at) __asm__ volatile("sync\n isync\n icbi 0, %0" : : "r"(at))
#endif

/* The first instruction of an exception's vector becomes a branch to ours. If the fault isn't ours, ours does that instruction and goes
   back to the second one. */
#define INSTALL(vector, ours, first, back)                              \
    old = *(u32*)(vector);                                              \
    offset = (u32)ours - (vector);                                      \
    *(u32*)(vector) = offset | kBranch;                                 \
    DCFlushRangeNoSync((void*)(vector), 4);                             \
    FORGET_INSTRUCTION(vector);                                         \
    at = (u32*)first;                                                   \
    *at = old;                                                          \
    DCFlushRangeNoSync(at, 4);                                          \
    FORGET_INSTRUCTION(at);                                             \
    at = (u32*)back;                                                    \
    distance = (u32)at - ((vector) + 4);                                \
    *at = (-distance & kBranchTo) | kBranch;                              \
    DCFlushRangeNoSync(at, 4);                                          \
    FORGET_INSTRUCTION(at)

void VMInstallVectors(void) {
    u32* at;
    u32 old;
    u32 offset;
    u32 distance;

    INSTALL(kDsiVector, VMDsiVector, VMDsiFirst, VMDsiBack);
    INSTALL(kIsiVector, VMIsiVector, VMIsiFirst, VMIsiBack);
}

/* Addresses are not translated here. A fault is ours if it is at 0x7Exxxxxx or 0x7Fxxxxxx and because no entry was found; then the
   system's context gets what the system's own vector would save there. `why` is the register that tells the reason. */
#ifdef __MWERKS__
#define VECTOR(why, save, goOn)                                     \
    mtsprg 0, r4;                                                   \
    mtsprg 1, r5;                                                   \
    mtsprg 2, r6;                                                   \
    mfcr r4;                                                        \
    mtsprg 3, r4;                                                   \
    mfdar r5;                                                       \
    li r6, 0x7E;                                                    \
    slwi r6, r6, 24;                                                \
    cmplw r5, r6;                                                   \
    blt save;                                                       \
    mfdar r5;                                                       \
    li r6, 0x80;                                                    \
    slwi r6, r6, 24;                                                \
    cmplw r5, r6;                                                   \
    bge save;                                                       \
    why r5;                                                         \
    rlwinm r6, r5, 0, 1, 1;                                         \
    cmplwi r6, 0;                                                   \
    beq save;                                                       \
    mfsprg r4, 3;                                                   \
    mtcrf 0xFF, r4;                                                 \
    mfsprg r4, 0;                                                   \
    mfsprg r5, 1;                                                   \
    mfsprg r6, 2;                                                   \
    mtsprg 0, r4;                                                   \
    lwz r4, 0xC0(r0);                                               \
    stw r3, OSContext.mGpr[3](r4);                                  \
    mfsprg r3, 0;                                                   \
    stw r3, OSContext.mGpr[4](r4);                                  \
    stw r5, OSContext.mGpr[5](r4);                                  \
    lhz r3, OSContext.mState(r4);                                   \
    ori r3, r3, 2;                                                  \
    sth r3, OSContext.mState(r4);                                   \
    mfcr r3;                                                        \
    stw r3, OSContext.mCr(r4);                                      \
    mflr r3;                                                        \
    stw r3, OSContext.mLr(r4);                                      \
    mfctr r3;                                                       \
    stw r3, OSContext.mCtr(r4);                                     \
    mfxer r3;                                                       \
    stw r3, OSContext.mXer(r4);                                     \
    mfsrr0 r3;                                                      \
    stw r3, OSContext.mSrr0(r4);                                    \
    mfsrr1 r3;                                                      \
    stw r3, OSContext.mSrr1(r4);                                    \
    mr r5, r3;                                                      \
    mfmsr r3;                                                       \
    ori r3, r3, 0x30;                                               \
    mtsrr1 r3;                                                      \
    lwz r3, 0xD4(r0);                                               \
    lis r5, goOn@ha;                                                \
    addi r5, r5, goOn@l;                                            \
    mtsrr0 r5;                                                      \
    rfi

/* Its first half is for the faults that aren't ours, the second goes on with ours, with translation. */
#define SAVE(first, back, goOn, handler)                            \
    mfsprg r4, 3;                                                   \
    mtcrf 0xFF, r4;                                                 \
    mfsprg r4, 0;                                                   \
    mfsprg r5, 1;                                                   \
    mfsprg r6, 2;                                                   \
    entry first;                                                    \
    nop;                                                            \
    entry back;                                                     \
    nop;                                                            \
    entry goOn;                                                     \
    SAVE_REGISTERS(context);                                        \
    mfdar r4;                                                       \
    b handler

asm void VMDsiVector(void) {
    nofralloc
    VECTOR(mfdsisr, VMDsiSave, VMDsiGoOn)
}

asm void VMDsiSave(register OSContext* context) {
    nofralloc
    SAVE(VMDsiFirst, VMDsiBack, VMDsiGoOn, VMDsiHandler)
}
#else
void VMDsiVector(void) {}
void VMDsiSave(OSContext* context) {}
#endif

void VMDsiHandler(OSContext* context, u32 address) {
    OSContext own;

    OSClearContext(&own);
    OSSetCurrentContext(&own);
    sPager(address);
    OSSetCurrentContext(context);
    OSLoadContext(context);
}

#ifdef __MWERKS__
asm void VMIsiVector(void) {
    nofralloc
    VECTOR(mfsrr1, VMIsiSave, VMIsiGoOn)
}

asm void VMIsiSave(register OSContext* context) {
    nofralloc
    SAVE(VMIsiFirst, VMIsiBack, VMIsiGoOn, VMFetchFault)
}
#else
void VMIsiVector(void) {}
void VMIsiSave(OSContext* context) {}
#endif
