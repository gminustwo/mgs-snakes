#include "Runtime/Stdio.h"
#include "Sdk/Hardware.h"
#include "Sdk/OSRegisters.h"
#include "Sdk/PPCArch.h"

enum { kProgram = 6, kDecrementer = 8, kFloatError = 16, kNumErrors = 17 };     /* the exceptions, and one for the floats */
enum { kFpuSaved = 1 };                         /* OSContext::mState */

#define MSR_FLOAT 0x2000u
#define MSR_FLOAT_ERRORS 0x900u                 /* a program exception for each float instruction that goes wrong */
#define FPSCR_ENABLE 0xF8u                      /* which errors count */
#define FPSCR_KEPT 0x6005F8FFu                  /* all but the notes of errors that happened */

OSErrorHandler gErrorHandlers[kNumErrors];
u32 gFpscrEnableBits = 0xF8;

void OSReport(const char* format, ...) {
    va_list arguments;
    va_start(arguments, format);
    vprintf(format, arguments);
    va_end(arguments);
}

void OSPanic(const char* file, s32 line, const char* format, ...) {
    va_list arguments;
    u32 i;
    const u32* frame;

    OSDisableInterrupts();
    va_start(arguments, format);
    vprintf(format, arguments);
    va_end(arguments);
    OSReport(" in \"%s\" on line %d.\n", file, line);

    OSReport("\nAddress:      Back Chain    LR Save\n");
    for (i = 0, frame = (const u32*)OSGetStackPointer(); frame != NULL && (u32)frame != 0xFFFFFFFF && i++ < 16; frame = (const u32*)*frame) {
        OSReport("0x%08x:   0x%08x    0x%08x\n", frame, frame[0], frame[1]);
    }
    PPCHalt();
}

/* The one for floats also switches those errors on, or off again without a handler, in every thread. */
OSErrorHandler OSSetErrorHandler(u16 error, OSErrorHandler handler) {
    OSErrorHandler old;
    OSThread* thread;
    u32 msr;
    u32 fpscr;
    s32 i;
    s32 enabled = OSDisableInterrupts();

    old = gErrorHandlers[error];
    gErrorHandlers[error] = handler;
    if (error == kFloatError) {
        msr = PPCMfmsr();
        PPCMtmsr(msr | MSR_FLOAT);
        fpscr = PPCMffpscr();
        if (handler != NULL) {
            for (thread = gAllThreads.mHead; thread != NULL; thread = thread->mInAll.mNext) {
                thread->mContext.mSrr1 |= MSR_FLOAT_ERRORS;
                if (!(thread->mContext.mState & kFpuSaved)) {
                    thread->mContext.mState |= kFpuSaved;
                    for (i = 0; i < 32; i++) {
                        *(u64*)&thread->mContext.mFpr[i] = 0xFFFFFFFFFFFFFFFFLL;        /* not a number */
                        *(u64*)&thread->mContext.mPsf[i] = 0xFFFFFFFFFFFFFFFFLL;
                    }
                    thread->mContext.mFpscr = 4;
                }
                thread->mContext.mFpscr |= gFpscrEnableBits & FPSCR_ENABLE;
                thread->mContext.mFpscr &= FPSCR_KEPT;
            }
            fpscr |= gFpscrEnableBits & FPSCR_ENABLE;
            msr |= MSR_FLOAT_ERRORS;
        } else {
            for (thread = gAllThreads.mHead; thread != NULL; thread = thread->mInAll.mNext) {
                thread->mContext.mSrr1 &= ~MSR_FLOAT_ERRORS;
                thread->mContext.mFpscr &= ~FPSCR_ENABLE;
                thread->mContext.mFpscr &= FPSCR_KEPT;
            }
            fpscr &= ~FPSCR_ENABLE;
            msr &= ~MSR_FLOAT_ERRORS;
        }
        fpscr &= FPSCR_KEPT;
        PPCMtfpscr(fpscr);
        PPCMtmsr(msr);
    }
    OSRestoreInterrupts(enabled);
    return old;
}

void OSUnhandledException(u8 exception, OSContext* context, u32 dsisr, u32 dar) {
    s64 now = OSGetTime();

    if (!(context->mSrr1 & 2)) {
        OSReport("Non-recoverable Exception %d", exception);
    } else {
        if (exception == kProgram && (context->mSrr1 & 0x100000) && gErrorHandlers[kFloatError] != NULL) {
            u32 msr;
            exception = kFloatError;
            msr = PPCMfmsr();
            PPCMtmsr(msr | MSR_FLOAT);
            if (gFpuContext != NULL) OSSaveFpuContext(gFpuContext);
            PPCMtfpscr(PPCMffpscr() & FPSCR_KEPT);
            PPCMtmsr(msr);
            if (gFpuContext == context) {
                OSDisableScheduler();
                gErrorHandlers[exception](exception, context, dsisr, dar);
                context->mSrr1 &= ~MSR_FLOAT;
                gFpuContext = NULL;
                context->mFpscr &= FPSCR_KEPT;
                OSEnableScheduler();
                OSReschedule();
            } else {
                context->mSrr1 &= ~MSR_FLOAT;
                gFpuContext = NULL;
            }
            OSLoadContext(context);
        }
        if (gErrorHandlers[exception] != NULL) {
            OSDisableScheduler();
            gErrorHandlers[exception](exception, context, dsisr, dar);
            OSEnableScheduler();
            OSReschedule();
            OSLoadContext(context);
        }
        if (exception == kDecrementer) OSLoadContext(context);
        OSReport("Unhandled Exception %d", exception);
    }
    OSReport("\n");
    OSDumpContext(context);
    OSReport("\nDSISR = 0x%08x                   DAR  = 0x%08x\n", dsisr, dar);
    OSReport("TB = 0x%016llx\n", now);

    switch (exception) {
    case 2:
        OSReport("\nInstruction at 0x%x (read from SRR0) attempted to access invalid address 0x%x (read from DAR)\n", context->mSrr0, dar);
        break;
    case 3:
        OSReport("\nAttempted to fetch instruction from invalid address 0x%x (read from SRR0)\n", context->mSrr0);
        break;
    case 5:
        OSReport("\nInstruction at 0x%x (read from SRR0) attempted to access unaligned address 0x%x (read from DAR)\n", context->mSrr0, dar);
        break;
    case 6:
        OSReport("\nProgram exception : Possible illegal instruction/operation at or around 0x%x (read from SRR0)\n", context->mSrr0, dar);
        break;
    case 15:                                    /* memory protection: whose transfer may it have been? */
        OSReport("\n");
        OSReport("AI DMA Address =   0x%04x%04x\n", gDspRegs[24], gDspRegs[25]);
        OSReport("ARAM DMA Address = 0x%04x%04x\n", gDspRegs[16], gDspRegs[17]);
        OSReport("DI DMA Address =   0x%08x\n", gDiRegs[5]);
        break;
    }
    OSReport("\nLast interrupt (%d): SRR0 = 0x%08x  TB = 0x%016llx\n", gLastInterrupt, gLastInterruptPlace, gLastInterruptTime);
    PPCHalt();
}
