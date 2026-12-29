#include "Runtime/Convert.h"
#include "Sdk/OSRegisters.h"
#include "Sdk/PPCArch.h"

/* What the processor holds, saved and loaded. The assembly functions are the original's: C can't reach the registers. */

#define FPU_SAVED 1u                            /* OSContext::mState */
#define STOPPED 2u
enum { kMsrRecoverable = 2, kMsrFloat = 0x2000, kThreadMsr = 0x9032 };

static void OSSwitchFpuContext(u8 exception, OSContext* context);

#ifdef __MWERKS__

void OSDisableInterruptsEnd(void);              /* a place inside OSDisableInterrupts: its last instruction */

#define EACH_FLOAT(X)                                                                                                       \
    X(0); X(1); X(2); X(3); X(4); X(5); X(6); X(7); X(8); X(9); X(10); X(11); X(12); X(13); X(14); X(15);                   \
    X(16); X(17); X(18); X(19); X(20); X(21); X(22); X(23); X(24); X(25); X(26); X(27); X(28); X(29); X(30); X(31)
#define LOAD_FLOAT(n) lfd f##n, context->mFpr[n]
#define LOAD_PAIR(n) psq_l f##n, OSContext.mPsf[n](context), 0, 0
#define STORE_FLOAT(n) stfd f##n, context->mFpr[n]
#define STORE_PAIR(n) psq_st f##n, OSContext.mPsf[n](context), 0, 0

asm void OSLoadFpuRegisters(register u32 unused, register OSContext* context) {
    nofralloc
    lhz r5, context->mState
    clrlwi. r5, r5, 31
    beq end
    lfd f0, OSContext.x190_(context)
    mtfsf 0xFF, f0
    mfspr r5, 920
    rlwinm. r5, r5, 3, 31, 31
    beq floats
    EACH_FLOAT(LOAD_PAIR)
floats:
    EACH_FLOAT(LOAD_FLOAT)
end:
    blr
}

asm void OSSaveFpuRegisters(register u32 unused, register u32 unused2, register OSContext* context) {
    nofralloc
    lhz r3, context->mState
    ori r3, r3, 1
    sth r3, context->mState
    EACH_FLOAT(STORE_FLOAT)
    mffs f0
    stfd f0, OSContext.x190_(context)
    lfd f0, context->mFpr[0]
    mfspr r3, 920
    rlwinm. r3, r3, 3, 31, 31
    beq end
    EACH_FLOAT(STORE_PAIR)
end:
    blr
}

asm void OSSaveFpuContext(register OSContext* context) {
    nofralloc
    addi r5, context, 0
    b OSSaveFpuRegisters
}

asm void OSSetCurrentContext(register OSContext* context) {
    nofralloc
    lis r4, 0x8000
    stw context, 0xD4(r4)                       /* gThreadContext, */
    clrlwi r5, context, 2
    stw r5, 0xC0(r4)                            /* gPhysicalContext */
    lwz r5, 0xD8(r4)                            /* and gFpuContext */
    cmpw r5, context
    bne other
    lwz r6, context->mSrr1
    ori r6, r6, 0x2000
    stw r6, context->mSrr1
    mfmsr r6
    ori r6, r6, 2
    mtmsr r6
    blr
other:
    lwz r6, context->mSrr1                      /* its first float instruction shall call OSSwitchFpuContext */
    rlwinm r6, r6, 0, 19, 17
    stw r6, context->mSrr1
    mfmsr r6
    rlwinm r6, r6, 0, 19, 17
    ori r6, r6, 2
    mtmsr r6
    isync
    blr
}

#else

/* Stand-ins that only do the bookkeeping. */
void OSLoadFpuRegisters(u32 unused, OSContext* context) {}
void OSSaveFpuRegisters(u32 unused, u32 unused2, OSContext* context) { context->mState |= FPU_SAVED; }
void OSSaveFpuContext(OSContext* context) { OSSaveFpuRegisters(0, 0, context); }

void OSSetCurrentContext(OSContext* context) {
    gThreadContext = context;
    gPhysicalContext = (OSContext*)((u32)context & 0x3FFFFFFF);
    if (gFpuContext == context) {
        context->mSrr1 |= kMsrFloat;
        PPCMtmsr(PPCMfmsr() | kMsrRecoverable);
    } else {
        context->mSrr1 &= ~kMsrFloat;
        PPCMtmsr((PPCMfmsr() & ~kMsrFloat) | kMsrRecoverable);
        __builtin_ppc_isync();
    }
}

#endif

OSContext* OSGetCurrentContext(void) { return gThreadContext; }

#ifdef __MWERKS__

asm u32 OSSaveContext(register OSContext* context) {
    nofralloc
    stmw r13, context->mGpr[13]
    SAVE_GQRS(context)
    mfcr r0
    stw r0, context->mCr
    mflr r0
    stw r0, context->mLr
    stw r0, context->mSrr0
    mfmsr r0
    stw r0, context->mSrr1
    mfctr r0
    stw r0, context->mCtr
    mfxer r0
    stw r0, context->mXer
    stw r1, context->mGpr[1]
    stw r2, context->mGpr[2]
    li r0, 1
    stw r0, context->mGpr[3]
    li r3, 0
    blr
}

#define LOAD_GQR(n) lwz r4, context->mGqr[n]; mtspr GQR##n, r4

asm void OSLoadContext(register OSContext* context) {
    nofralloc
    lis r4, OSDisableInterrupts@ha              /* stopped inside OSDisableInterrupts: begin it again */
    lwz r6, context->mSrr0
    addi r5, r4, OSDisableInterrupts@l
    cmplw r6, r5
    ble load
    lis r4, OSDisableInterruptsEnd@ha
    addi r0, r4, OSDisableInterruptsEnd@l
    cmplw r6, r0
    bge load
    stw r5, context->mSrr0
load:
    lwz r0, context->mGpr[0]
    lwz r1, context->mGpr[1]
    lwz r2, context->mGpr[2]
    lhz r4, context->mState
    rlwinm. r5, r4, 0, 30, 30
    beq few
    rlwinm r4, r4, 0, 31, 29
    sth r4, context->mState
    lmw r5, context->mGpr[5]
    b special
few:
    lmw r13, context->mGpr[13]
special:
    LOAD_GQR(1)
    LOAD_GQR(2)
    LOAD_GQR(3)
    LOAD_GQR(4)
    LOAD_GQR(5)
    LOAD_GQR(6)
    LOAD_GQR(7)
    lwz r4, context->mCr
    mtcrf 0xFF, r4
    lwz r4, context->mLr
    mtlr r4
    lwz r4, context->mCtr
    mtctr r4
    lwz r4, context->mXer
    mtxer r4
    mfmsr r4
    rlwinm r4, r4, 0, 17, 15
    rlwinm r4, r4, 0, 31, 29
    mtmsr r4
    lwz r4, context->mSrr0
    mtsrr0 r4
    lwz r4, context->mSrr1
    mtsrr1 r4
    lwz r4, context->mGpr[4]
    lwz r3, context->mGpr[3]
    rfi
}

asm u32 OSGetStackPointer(void) {
    nofralloc
    mr r3, r1
    blr
}

asm void OSCallOnStack(register void (*function)(void), register void* stackEnd) {
    nofralloc
    mflr r0
    mr r5, r1
    stwu r5, -8(stackEnd)
    mr r1, stackEnd
    stw r0, 4(r5)
    mtlr function
    blrl
    lwz r5, 0(r1)
    lwz r0, 4(r5)
    mtlr r0
    mr r1, r5
    blr
}

#else

/* Stand-ins: C can't keep the registers and come back a second time, nor go on somewhere else or with another stack. */
u32 OSSaveContext(OSContext* context) {
    context->mGpr[3] = 1;
    return 0;
}

void OSLoadContext(OSContext* context) { context->mState &= ~STOPPED; }
u32 OSGetStackPointer(void) { return (u32)__builtin_frame_address(0); }
void OSCallOnStack(void (*function)(void), void* stackEnd) { function(); }

#endif

void OSClearContext(OSContext* context) {
    context->mMode = 0;
    context->mState = 0;
    if (context == gFpuContext) gFpuContext = NULL;
}

#ifdef __MWERKS__

#define CLEAR_GPR(n) stw r0, context->mGpr[n]

asm void OSInitContext(register OSContext* context, register u32 start, register u32 stack) {
    nofralloc
    stw start, context->mSrr0
    stw stack, context->mGpr[1]
    li r11, 0
    ori r11, r11, 0x9032
    stw r11, context->mSrr1
    li r0, 0
    stw r0, context->mCr
    stw r0, context->mXer
    stw r2, context->mGpr[2]
    stw r13, context->mGpr[13]
    CLEAR_GPR(3); CLEAR_GPR(4); CLEAR_GPR(5); CLEAR_GPR(6); CLEAR_GPR(7); CLEAR_GPR(8); CLEAR_GPR(9)
    CLEAR_GPR(10); CLEAR_GPR(11); CLEAR_GPR(12); CLEAR_GPR(14); CLEAR_GPR(15); CLEAR_GPR(16); CLEAR_GPR(17)
    CLEAR_GPR(18); CLEAR_GPR(19); CLEAR_GPR(20); CLEAR_GPR(21); CLEAR_GPR(22); CLEAR_GPR(23); CLEAR_GPR(24)
    CLEAR_GPR(25); CLEAR_GPR(26); CLEAR_GPR(27); CLEAR_GPR(28); CLEAR_GPR(29); CLEAR_GPR(30); CLEAR_GPR(31)
    stw r0, context->mGqr[0]
    stw r0, context->mGqr[1]
    stw r0, context->mGqr[2]
    stw r0, context->mGqr[3]
    stw r0, context->mGqr[4]
    stw r0, context->mGqr[5]
    stw r0, context->mGqr[6]
    stw r0, context->mGqr[7]
    b OSClearContext
}

#else

void OSInitContext(OSContext* context, u32 start, u32 stack) {
    int i;
    for (i = 3; i < 32; i++) context->mGpr[i] = 0;
    context->mSrr0 = start;
    context->mSrr1 = kThreadMsr;
    context->mCr = 0;
    context->mXer = 0;
    context->mGpr[1] = stack;
    context->mGpr[2] = 0x802864A0;              /* the bases of the small data; the game copies its own r2 and r13 */
    context->mGpr[13] = 0x80285DC0;
    for (i = 0; i < 8; i++) context->mGqr[i] = 0;
    OSClearContext(context);
}

#endif

void OSDumpContext(const OSContext* context) {
    u32 i;
    const u32* frame;

    OSReport("------------------------- Context 0x%08x -------------------------\n", context);
    for (i = 0; i < 16; i++) {
        OSReport("r%-2d  = 0x%08x (%14d)  r%-2d  = 0x%08x (%14d)\n", i, context->mGpr[i], context->mGpr[i], i + 16,
                 context->mGpr[i + 16], context->mGpr[i + 16]);
    }
    OSReport("LR   = 0x%08x                   CR   = 0x%08x\n", context->mLr, context->mCr);
    OSReport("SRR0 = 0x%08x                   SRR1 = 0x%08x\n", context->mSrr0, context->mSrr1);
    OSReport("\nGQRs----------\n");
    for (i = 0; i < 4; i++) OSReport("gqr%d = 0x%08x \t gqr%d = 0x%08x\n", i, context->mGqr[i], i + 4, context->mGqr[i + 4]);

    if (context->mState & FPU_SAVED) {
        OSContext own;                          /* for the floats used here */
        OSContext* current;
        s32 enabled = OSDisableInterrupts();
        current = OSGetCurrentContext();
        OSClearContext(&own);
        OSSetCurrentContext(&own);

        OSReport("\n\nFPRs----------\n");
        for (i = 0; i < 32; i += 2) {
            OSReport("fr%d \t= %d \t fr%d \t= %d\n", i, TO_U32(context->mFpr[i]), i + 1, TO_U32(context->mFpr[i + 1]));
        }
        OSReport("\n\nPSFs----------\n");
        for (i = 0; i < 32; i += 2) {
            OSReport("ps%d \t= 0x%x \t ps%d \t= 0x%x\n", i, TO_U32(context->mPsf[i]), i + 1, TO_U32(context->mPsf[i + 1]));
        }

        OSClearContext(&own);
        OSSetCurrentContext(current);
        OSRestoreInterrupts(enabled);
    }

    OSReport("\nAddress:      Back Chain    LR Save\n");
    for (i = 0, frame = (const u32*)context->mGpr[1]; frame != NULL && (u32)frame != 0xFFFFFFFF && i++ < 16; frame = (const u32*)*frame) {
        OSReport("0x%08x:   0x%08x    0x%08x\n", frame, frame[0], frame[1]);
    }
}

#ifdef __MWERKS__

static asm void OSSwitchFpuContext(register u8 exception, register OSContext* context) {
    nofralloc
    mfmsr r5
    ori r5, r5, 0x2000
    mtmsr r5
    isync
    lwz r5, context->mSrr1
    ori r5, r5, 0x2000
    mtsrr1 r5
    lis r3, 0x8000
    lwz r5, 0xD8(r3)                            /* gFpuContext */
    stw context, 0xD8(r3)
    cmpw r5, r4
    beq loaded
    cmpwi r5, 0
    beq load
    bl OSSaveFpuRegisters
load:
    bl OSLoadFpuRegisters
loaded:
    lwz r3, context->mCr
    mtcrf 0xFF, r3
    lwz r3, context->mLr
    mtlr r3
    lwz r3, context->mSrr0
    mtsrr0 r3
    lwz r3, context->mCtr
    mtctr r3
    lwz r3, context->mXer
    mtxer r3
    lhz r3, context->mState
    rlwinm r3, r3, 0, 31, 29
    sth r3, context->mState
    lwz r5, context->mGpr[5]
    lwz r3, context->mGpr[3]
    lwz r4, context->mGpr[4]
    rfi
}

#else

/* A stand-in: does everything but go back to where the exception came from. */
static void OSSwitchFpuContext(u8 exception, OSContext* context) {
    OSContext* last;
    PPCMtmsr(PPCMfmsr() | kMsrFloat);
    __builtin_ppc_isync();
    last = gFpuContext;
    gFpuContext = context;
    if (last != context) {
        if (last != NULL) OSSaveFpuRegisters(exception, (u32)context, last);
        OSLoadFpuRegisters(exception, context);
    }
    context->mState &= ~STOPPED;
}

#endif

void OSInitContexts(void) {
    OSSetExceptionHandler(7, OSSwitchFpuContext);
    gFpuContext = NULL;
    DBPrintf("FPU-unavailable handler installed\n");
}
