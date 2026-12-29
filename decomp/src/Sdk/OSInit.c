#include "Runtime/String.h"
#include "Runtime/Trk.h"
#include "Sdk/DVD.h"
#include "Sdk/EXI.h"
#include "Sdk/Hardware.h"
#include "Sdk/OSRegisters.h"
#include "Sdk/Start.h"
#include "Sdk/PAD.h"
#include "Sdk/PPCArch.h"
#include "Sdk/SI.h"

/* From the disk, with settings of the development tools. */
typedef struct DebugInfo {
    u8 x00_[0xC];
    u32 mLevel;                     /* 0x0C  from 2 on a debugger is there */
    u8 x10_[0x14];
    u32 mPadSpec;                   /* 0x24 */
} DebugInfo;
CHECK_SIZEOF(DebugInfo, 0x28);

/* What the disk drive says about itself. */
typedef struct DriveInfo {
    u16 mRevision;
    u16 mDevice;                    /* 0x2 */
    u32 mDate;
    u8 x08_[0x18];
} DriveInfo;
CHECK_SIZEOF(DriveInfo, 0x20);

enum { kNumExceptions = 15, kResetInterrupt = 22 };
enum { kMacEmulator = 0x10000000, kPcEmulator, kArthur, kMinnow };                  /* OSBootInfo::mConsoleType; 0x20000000: other development kits */

#define DEBUG_VECTOR ((u8*)0x80000060)
#define NOP 0x60000000u

/* Notes for whoever starts the program again. */
#define DRIVE_CODE (*(u16*)0x800030E6)
#define DEBUG_LEVEL (*(u8*)0x800030E8)
#define PAD_SPEC (*(u8*)0x800030E9)

extern u8 lbl_80290B40[], lbl_81700000[];       /* the end of the program (lbl_8028EB38: without its stack); the end of memory */

static const char* sVersion = "<< Dolphin SDK - OS\trelease build: Jul 23 2003 11:27:16 (0x2301) >>";
static OSBootInfo* sBoot;
static u32* sDebugLevel;                /* NULL without a debugger's data */
static u32 sOldDebugLevel;              /* of the program before */
s32 lbl_8027E004;                       /* (a guess) the drive has a program of its own, so leave it alone; never set */
static f64 sZero;
static f32 sZeroPair[2];
static s32 sInitialized;
static OSExceptionHandler* sHandlers;
static u8* sKeptEnd;                    /* copies of gLeftEnd, gLeftStart */
static u8* sKeptStart;
s32 lbl_8027E028;                       /* (a guess) the program is the console's own menu */
s64 gOSStartTime;
static DriveInfo sDrive __attribute__((aligned(32)));
static DVDCommandBlock sInquiry;

void OSInitExceptions(void);
void ResetButtonInterrupt(s16 interrupt, OSContext* context);
s32 DBIsExceptionMarked(u8 exception);

#ifdef __MWERKS__

#define EACH_FLOAT_BUT_FIRST(X)                                                                                             \
    X(1); X(2); X(3); X(4); X(5); X(6); X(7); X(8); X(9); X(10); X(11); X(12); X(13); X(14); X(15); X(16);                  \
    X(17); X(18); X(19); X(20); X(21); X(22); X(23); X(24); X(25); X(26); X(27); X(28); X(29); X(30); X(31)
#define COPY_PAIR(n) ps_mr f##n, f0
#define COPY_FLOAT(n) fmr f##n, f0

/* All float registers 0. */
asm void OSInitFloats(void) {
    nofralloc
    mfmsr r3
    ori r3, r3, 0x2000
    mtmsr r3
    mfspr r3, 920
    rlwinm. r3, r3, 3, 31, 31
    beq floats
    lis r3, sZeroPair@ha
    addi r3, r3, sZeroPair@l
    psq_l f0, 0(r3), 0, 0
    EACH_FLOAT_BUT_FIRST(COPY_PAIR)
floats:
    lfd f0, sZero
    EACH_FLOAT_BUT_FIRST(COPY_FLOAT)
    mtfsf 0xFF, f0
    blr
}

#else

void OSInitFloats(void) { PPCMtmsr(PPCMfmsr() | 0x2000); }      /* a stand-in: C can't reach the registers */

#endif

u32 OSGetConsoleType(void) {
    if (sBoot == NULL || sBoot->mConsoleType == 0) return kArthur;
    return sBoot->mConsoleType;
}

/* Clears the free memory but for what the program before left. */
static void ClearArena(void) {
    if (OSGetResetCode() != 0x80000000) {
        sKeptEnd = sKeptStart = NULL;
        memset(OSGetArenaLo(), 0, (u8*)OSGetArenaHi() - (u8*)OSGetArenaLo());
        return;
    }
    sKeptStart = gLeftStart;
    sKeptEnd = gLeftEnd;
    if (sKeptStart == NULL) {
        memset(OSGetArenaLo(), 0, (u8*)OSGetArenaHi() - (u8*)OSGetArenaLo());
        return;
    }
    if ((u8*)OSGetArenaLo() < sKeptStart) {
        if ((u8*)OSGetArenaHi() <= sKeptStart) {
            memset(OSGetArenaLo(), 0, (u8*)OSGetArenaHi() - (u8*)OSGetArenaLo());
        } else {
            memset(OSGetArenaLo(), 0, sKeptStart - (u8*)OSGetArenaLo());
            if ((u8*)OSGetArenaHi() > sKeptEnd) memset(sKeptEnd, 0, (u8*)OSGetArenaHi() - sKeptEnd);
        }
    }
}

static void OnInquiry(s32 result, DVDCommandBlock* block) {
    switch (block->mStatus) {
    case 0:
        DRIVE_CODE = sDrive.mDevice | 0x8000;
        break;
    default:
        DRIVE_CODE = 1;
        break;
    }
}

void OSInit(void) {
    DebugInfo* debug;
    u32 type;
    void* hi;

    if (sInitialized) return;
    sInitialized = 1;
    gOSStartTime = OSGetSystemTime();
    OSDisableInterrupts();

    PPCMtmmcr0(0);
    PPCMtmmcr1(0);
    PPCMtpmc1(0);
    PPCMtpmc2(0);
    PPCMtpmc3(0);
    PPCMtpmc4(0);
    PPCDisableSpeculation();
    PPCSetFpNonIEEEMode();

    sDebugLevel = NULL;
    sBoot = (OSBootInfo*)0x80000000;
    gDvdLongNames = 0;
    debug = *(DebugInfo**)0x800000F4;
    if (debug != NULL) {
        sDebugLevel = &debug->mLevel;
        gPadForcedSpec = debug->mPadSpec;
        DEBUG_LEVEL = *sDebugLevel;
        PAD_SPEC = gPadForcedSpec;
    } else if (sBoot->mArenaHi != NULL) {
        sOldDebugLevel = DEBUG_LEVEL;
        sDebugLevel = &sOldDebugLevel;
        gPadForcedSpec = PAD_SPEC;
    }
    gDvdLongNames = 1;

    OSSetArenaLo(sBoot->mArenaLo == NULL ? lbl_80290B40 : sBoot->mArenaLo);
    if (sBoot->mArenaLo == NULL && sDebugLevel != NULL && *sDebugLevel < 2) OSSetArenaLo((void*)(((u32)lbl_8028EB38 + 31) & ~31));
    OSSetArenaHi(sBoot->mArenaHi == NULL ? lbl_81700000 : sBoot->mArenaHi);

    OSInitExceptions();
    OSInitSystemCall();
    OSInitAlarm();
    OSInitModules();
    OSInitInterrupts();
    OSSetInterruptHandler(kResetInterrupt, ResetButtonInterrupt);
    OSInitContexts();
    OSInitCache();
    EXIInit();
    SIInit();
    OSInitSram();
    OSInitThreads();
    OSInitAudioSystem();
    PPCMthid2(PPCMfhid2() & ~0x40000000);
    if (!lbl_8027E028) OSInitMemory();

    OSReport("\nDolphin OS\n");
    OSReport("Kernel built : %s %s\n", "Jul 23 2003", "11:27:16");
    OSReport("Console Type : ");
    type = OSGetConsoleType();
    switch (type & 0xF0000000) {
    case 0:
        OSReport("Retail %d\n", type);
        break;
    case 0x10000000:
    case 0x20000000:
        switch (type & 0x0FFFFFFF) {            /* so the names are never found */
        case kMacEmulator: OSReport("Mac Emulator\n"); break;
        case kPcEmulator: OSReport("PC Emulator\n"); break;
        case kArthur: OSReport("EPPC Arthur\n"); break;
        case kMinnow: OSReport("EPPC Minnow\n"); break;
        default: OSReport("Development HW%d (%08x)\n", (type & 0x0FFFFFFF) - 3, type); break;
        }
        break;
    default:
        OSReport("%08x\n", type);
        break;
    }
    OSReport("Memory %d MB\n", sBoot->mMemorySize >> 20);
    hi = OSGetArenaHi();
    OSReport("Arena : 0x%x - 0x%x\n", OSGetArenaLo(), hi);
    OSRegisterVersion(sVersion);
    if (sDebugLevel != NULL && *sDebugLevel >= 2) TrkEnableInterrupts();
    ClearArena();
    OSEnableInterrupts();

    if (!lbl_8027E028) {
        DVDInit();
        if (lbl_8027E004) {
            DRIVE_CODE = 0x9000;
        } else {
            DCInvalidateRange(&sDrive, sizeof(sDrive));
            DVDInquiryAsync(&sInquiry, &sDrive, OnInquiry);
        }
    }
}

/* Where the processor goes for each of the exceptions. */
static u32 sVectors[kNumExceptions] = {
    0x100, 0x200, 0x300, 0x400, 0x500, 0x600, 0x700, 0x800, 0x900, 0xC00, 0xD00, 0xF00, 0x1300, 0x1400, 0x1700
};

/* These are code that gets copied; the places in the middle and at the end give the sizes. */
void OSDebugIntegrator(void);
void OSDebugJump(void);
void OSExceptionVector(void);
void OSExceptionVectorDebug(void);              /* goes to the debugger when it wants the exception, else nothing */
void OSExceptionVectorNumber(void);             /* its first instruction loads the exception's number */
void OSExceptionVectorEnd(void);

static inline void InstallDebugIntegrator(void) {
    u32 size;
    u8* to;
    to = DEBUG_VECTOR;
    if (*(u32*)DEBUG_VECTOR == 0) {
        DBPrintf("Installing OSDBIntegrator\n");
        size = (u8*)OSDebugJump - (u8*)OSDebugIntegrator;
        memcpy(to, (u8*)OSDebugIntegrator, size);
        DCFlushRangeNoSync(to, size);
        PPC_SYNC();
        ICInvalidateRange(to, size);
    }
}

void OSInitExceptions(void) {
    u32* number = (u32*)OSExceptionVectorNumber;
    const u32* at;
    u32 jumpSize;
    u8 exception;
    u8 last;
    u32 instruction = *number;
    const u8* vector = (u8*)OSExceptionVector;
    u32 size = (u8*)OSExceptionVectorEnd - (u8*)OSExceptionVector;
    u8* to;
    InstallDebugIntegrator();

    at = sVectors;
    jumpSize = (u8*)OSSetExceptionHandler - (u8*)OSDebugJump;
    for (exception = 0; exception < kNumExceptions; at++, exception++) {
        if (sDebugLevel != NULL && *sDebugLevel >= 2 && DBIsExceptionMarked(exception)) {
            DBPrintf(">>> OSINIT: exception %d commandeered by TRK\n", exception);
            continue;
        }
        *number = instruction | exception;
        if (DBIsExceptionMarked(exception)) {
            DBPrintf(">>> OSINIT: exception %d vectored to debugger\n", exception);
            memcpy((u8*)OSExceptionVectorDebug, (u8*)OSDebugJump, jumpSize);
        } else {
            u32* word = (u32*)OSExceptionVectorDebug;
            u32 i;
            for (i = 0; i < jumpSize; i += 4) *word++ = NOP;
        }
        to = (u8*)(*at + 0x80000000);
        memcpy(to, vector, size);
        DCFlushRangeNoSync(to, size);
        PPC_SYNC();
        ICInvalidateRange(to, size);
    }

    sHandlers = (OSExceptionHandler*)0x80003000;
    for (last = 0; last < kNumExceptions; last++) OSSetExceptionHandler(last, OSDefaultExceptionHandler);
    *number = instruction;
    DBPrintf("Exceptions initialized...\n");
}

#ifdef __MWERKS__

asm void OSDebugIntegrator(void) {
    nofralloc
    li r5, 0x40                                 /* what the debugger left there */
    mflr r3
    stw r3, 0xC(r5)
    lwz r3, 8(r5)
    oris r3, r3, 0x8000
    mtlr r3
    li r3, 0x30
    mtmsr r3
    blr
}

asm void OSDebugJump(void) {
    nofralloc
    bla 0x60
}

#else

/* Stand-ins: what is copied has to be this machine's instructions. */
void OSDebugIntegrator(void) {}
void OSDebugJump(void) {}

#endif

OSExceptionHandler OSSetExceptionHandler(u8 exception, OSExceptionHandler handler) {
    OSExceptionHandler old = sHandlers[exception];
    sHandlers[exception] = handler;
    return old;
}

OSExceptionHandler OSGetExceptionHandler(u8 exception) { return sHandlers[exception]; }

#ifdef __MWERKS__

/* Runs without address translation: keeps what the handler needs to start, and goes there with translation on. Four functions here, each
   running on into the next one: that gives names to the places inside. */
asm void OSExceptionVector(void) {
    nofralloc
    mtsprg 0, r4
    lwz r4, 0xC0(r0)                            /* gPhysicalContext */
    stw r3, OSContext.mGpr[3](r4)
    mfsprg r3, 0
    stw r3, OSContext.mGpr[4](r4)
    stw r5, OSContext.mGpr[5](r4)
    lhz r3, OSContext.mState(r4)
    ori r3, r3, 2
    sth r3, OSContext.mState(r4)
    mfcr r3
    stw r3, OSContext.mCr(r4)
    mflr r3
    stw r3, OSContext.mLr(r4)
    mfctr r3
    stw r3, OSContext.mCtr(r4)
    mfxer r3
    stw r3, OSContext.mXer(r4)
    mfsrr0 r3
    stw r3, OSContext.mSrr0(r4)
    mfsrr1 r3
    stw r3, OSContext.mSrr1(r4)
    mr r5, r3
}

asm void OSExceptionVectorDebug(void) {
    nofralloc
    nop
    mfmsr r3
    ori r3, r3, 0x30
    mtsrr1 r3
}

asm void OSExceptionVectorNumber(void) {
    nofralloc
    li r3, 0
    lwz r4, 0xD4(r0)                            /* gThreadContext */
    rlwinm. r5, r5, 0, 30, 30
    bne recoverable
    lis r5, OSDefaultExceptionHandler@ha
    addi r5, r5, OSDefaultExceptionHandler@l
    mtsrr0 r5
    rfi
recoverable:
    rlwinm r5, r3, 2, 22, 29
    lwz r5, 0x3000(r5)                          /* sHandlers */
    mtsrr0 r5
    rfi
}

asm void OSExceptionVectorEnd(void) {
    nofralloc
    nop
}

asm void OSDefaultExceptionHandler(register u8 exception, register OSContext* context) {
    nofralloc
    SAVE_REGISTERS(context)
    mfdsisr r5
    mfdar r6
    stwu r1, -8(r1)
    b OSUnhandledException
}

#else

/* Stand-ins; the last one doesn't keep the registers. */
void OSExceptionVector(void) {}
void OSExceptionVectorDebug(void) {}
void OSExceptionVectorNumber(void) {}
void OSExceptionVectorEnd(void) {}
void OSDefaultExceptionHandler(u8 exception, OSContext* context) {
    OSUnhandledException(exception, context, __builtin_ppc_mfspr(18), __builtin_ppc_mfspr(19));
}

#endif

/* The registers that say how pairs are loaded and stored: as plain floats. */
void OSInitPairedSingles(void) {
    PPCMthid2(PPCMfhid2() | 0xA0000000);
    ICFlashInvalidate();
    PPC_SYNC();
#ifdef __MWERKS__
    asm {
        li r3, 0
        mtspr GQR0, r3
        mtspr GQR1, r3
        mtspr GQR2, r3
        mtspr GQR3, r3
        mtspr GQR4, r3
        mtspr GQR5, r3
        mtspr GQR6, r3
        mtspr GQR7, r3
    }
#else
    __builtin_ppc_mtspr(912, 0);
    __builtin_ppc_mtspr(913, 0);
    __builtin_ppc_mtspr(914, 0);
    __builtin_ppc_mtspr(915, 0);
    __builtin_ppc_mtspr(916, 0);
    __builtin_ppc_mtspr(917, 0);
    __builtin_ppc_mtspr(918, 0);
    __builtin_ppc_mtspr(919, 0);
#endif
}

u32 OSGetDIConfig(void) { return gDiRegs[9] & 0xFF; }

void OSRegisterVersion(const char* text) { OSReport("%s\n", text); }
