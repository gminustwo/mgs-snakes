#include "Runtime/String.h"
#include "Runtime/Trk.h"

/* How the debugger looks at the stopped program and changes it, and how it gets there and back. */

enum { kMsrTranslate = 0x10, kMsrFloats = 0x2000, kMsrTrace = 0x400 };
enum { kSprGqr0 = 912, kSprHid2 = 920, kSprFpecr = 1022, kPairedOn = 0xA0000000 };
enum { kTrapVector = 0x700, kTraceVector = 0xD00 };
enum { kSupportCall = 0x0FE00000 };             /* the instruction (twi) that asks for a file of the other side */

typedef struct TrkMemory {
    u32 mStart, mEnd;
    s32 mReadable, mWritable;
} TrkMemory;

static const TrkMemory sMemory[1] = { { 0, 0xFFFFFFFF, 1, 1 } };

enum { kCodeSize = 10, kNop = 0x60000000, kReturn = 0x4E800020 };

typedef void (*TrkCode)(void* value, void* keep);

enum { kStepCount = 0, kStepRange = 1, kStepCountOver = 0x10 };

typedef struct TrkStepState {
    s32 mActive;
    s32 mKind;
    u32 mCount;                     /* steps to go */
    u32 mStart, mEnd;               /* goes on as long as it is in there */
} TrkStepState;

TrkRestoreFlags gTrkRestore = { 0 };
TrkExceptionInfo gTrkException = { 0, 0, 0, 0, 1 };
static TrkStepState sStep = { 0 };

u16 gTrkVector;                                 /* the vector that came last */
TrkState gTrkState;
TrkRegisters gTrkRegisters;
u8 gTrkOther[0x94];                             /* what TrkInterrupt gives back, but nothing here ever sets it */
static u32 sKeep[5];                            /* where a piece of code can keep a register */

/* Assembly in the game, and no C for it: the test runs know nothing of these. */
#ifdef __MWERKS__

asm u32 TrkGetMsr(void) {
    nofralloc
    mfmsr r3
    blr
}

asm void TrkSetMsr(register u32 msr) {
    nofralloc
    mtmsr msr
    blr
}

asm void TrkCopyMemory(register void* to, register const void* from, register s32 size, register u32 msrTo, register u32 msrFrom) {
    nofralloc
    mfmsr r8
    li r10, 0
next:
    cmpw r10, size
    beq end
    mtmsr msrFrom
    sync
    lbzx r9, r10, from
    mtmsr msrTo
    sync
    stbx r9, r10, to
    addi r10, r10, 1
    b next
end:
    mtmsr r8
    sync
    blr
}

asm void TrkInterrupt(void) {
    nofralloc
    mtspr SRR0, r2
    mtspr SRR1, r4
    mfspr r4, SPRG3
    mfcr r2
    mtspr SPRG3, r2
    lis r2, gTrkState@h
    ori r2, r2, gTrkState@l
    lwz r2, TrkState.mMsr(r2)
    ori r2, r2, 0x8002
    xori r2, r2, 0x8002    /* no interrupts */
    sync
    mtmsr r2
    sync
    lis r2, gTrkVector@h
    ori r2, r2, gTrkVector@l
    sth r3, 0(r2)
    cmpwi r3, 0x500
    bne TrkException                /* the code behind this one */
    lis r2, gTrkRegisters@h
    ori r2, r2, gTrkRegisters@l
    mflr r3
    stw r3, TrkRegisters.mHeldLr(r2)
    bl TrkCableHook
    lis r2, gTrkRegisters@h
    ori r2, r2, gTrkRegisters@l
    lwz r3, TrkRegisters.mHeldLr(r2)
    mtlr r3
    lis r2, gTrkState@h
    ori r2, r2, gTrkState@l
    lwz r2, TrkState.mInputPending(r2)
    lbz r2, 0(r2)
    cmpwi r2, 0
    beq back
    lis r2, gTrkException@h
    ori r2, r2, gTrkException@l
    lbz r2, TrkExceptionInfo.mInDebugger(r2)
    cmpwi r2, 1
    beq back
    lis r2, gTrkState@h
    ori r2, r2, gTrkState@l
    li r3, 1
    stb r3, TrkState.mInterrupted(r2)
    b TrkException
back:
    lis r2, gTrkOther@h
    ori r2, r2, gTrkOther@l
    lwz r3, 0x88(r2)
    mtcrf 0xFF, r3
    lwz r3, 0xC(r2)
    lwz r2, 8(r2)
    rfi
}

asm void TrkException(void) {
    nofralloc
    lis r2, gTrkVector@h
    ori r2, r2, gTrkVector@l
    lhz r3, 0(r2)
    lis r2, gTrkException@h
    ori r2, r2, gTrkException@l
    lbz r2, TrkExceptionInfo.mInDebugger(r2)
    cmpwi r2, 0
    bne ours
    lis r2, gTrkRegisters@h    /* the program was running: keep its registers, take the debugger's */
    ori r2, r2, gTrkRegisters@l
    stw r0, TrkRegisters.mGpr[0](r2)
    stw r1, TrkRegisters.mGpr[1](r2)
    mfspr r0, SPRG1
    stw r0, TrkRegisters.mGpr[2](r2)
    sth r3, TrkRegisters.mException(r2)
    sth r3, 0x2FA(r2)
    mfspr r0, SPRG2
    stw r0, TrkRegisters.mGpr[3](r2)
    stmw r4, TrkRegisters.mGpr[4](r2)
    mfspr r27, SRR0
    mflr r28
    mfspr r29, SPRG3
    mfctr r30
    mfxer r31
    stmw r27, TrkRegisters.mPc(r2)
    bl TrkSaveSpecial
    lis r2, gTrkException@h
    ori r2, r2, gTrkException@l
    li r3, 1
    stb r3, TrkExceptionInfo.mInDebugger(r2)
    lis r2, gTrkState@h
    ori r2, r2, gTrkState@l
    lwz r0, TrkState.mMsr(r2)
    sync
    mtmsr r0
    sync
    lwz r0, TrkState.mLr(r2)
    mtlr r0
    lwz r0, TrkState.mCtr(r2)
    mtctr r0
    lwz r0, TrkState.mXer(r2)
    mtxer r0
    lwz r0, TrkState.mDsisr(r2)
    mtdsisr r0
    lwz r0, TrkState.mDar(r2)
    mtdar r0
    lmw r3, TrkState.mGpr[3](r2)
    lwz r0, TrkState.mGpr[0](r2)
    lwz r1, TrkState.mGpr[1](r2)
    lwz r2, TrkState.mGpr[2](r2)
    b TrkProgramStopped
ours:    /* the debugger itself did it: note that, and go on behind the instruction */
    lis r2, gTrkException@h
    ori r2, r2, gTrkException@l
    sth r3, TrkExceptionInfo.mId(r2)
    mfspr r3, SRR0
    stw r3, TrkExceptionInfo.mPc(r2)
    lhz r3, TrkExceptionInfo.mId(r2)
    cmpwi r3, 0x200
    beq skip
    cmpwi r3, 0x300
    beq skip
    cmpwi r3, 0x400
    beq skip
    cmpwi r3, 0x600
    beq skip
    cmpwi r3, 0x700
    beq skip
    cmpwi r3, 0x800
    beq skip
    cmpwi r3, 0x1000
    beq skip
    cmpwi r3, 0x1100
    beq skip
    cmpwi r3, 0x1200
    beq skip
    cmpwi r3, 0x1300
    beq skip
    b noted
skip:
    mfspr r3, SRR0
    addi r3, r3, 4
    mtspr SRR0, r3
noted:
    lis r2, gTrkException@h
    ori r2, r2, gTrkException@l
    li r3, 1
    stb r3, TrkExceptionInfo.mHappened(r2)
    mfspr r3, SPRG3
    mtcrf 0xFF, r3
    mfspr r2, SPRG1
    mfspr r3, SPRG2
    rfi
}

asm void TrkRunProgram(void) {
    nofralloc
    lis r3, gTrkState@h
    ori r3, r3, gTrkState@l
    stmw r0, TrkState.mGpr[0](r3)
    mfmsr r0
    stw r0, TrkState.mMsr(r3)
    mflr r0
    stw r0, TrkState.mLr(r3)
    mfctr r0
    stw r0, TrkState.mCtr(r3)
    mfxer r0
    stw r0, TrkState.mXer(r3)
    mfdsisr r0
    stw r0, TrkState.mDsisr(r3)
    mfdar r0
    stw r0, TrkState.mDar(r3)
    li r1, 0x8002
    nor r1, r1, r1
    mfmsr r3
    and r3, r3, r1    /* no interrupts */
    mtmsr r3
    lis r2, gTrkState@h
    ori r2, r2, gTrkState@l
    lwz r2, TrkState.mInputPending(r2)
    lbz r2, 0(r2)
    cmpwi r2, 0
    beq run
    lis r2, gTrkState@h
    ori r2, r2, gTrkState@l
    li r3, 1
    stb r3, TrkState.mInterrupted(r2)
    b stay
run:
    lis r2, gTrkException@h
    ori r2, r2, gTrkException@l
    li r3, 0
    stb r3, TrkExceptionInfo.mInDebugger(r2)
    bl TrkRestoreSpecial
    lis r2, gTrkRegisters@h
    ori r2, r2, gTrkRegisters@l
    lmw r27, TrkRegisters.mPc(r2)
    mtspr SRR0, r27
    mtlr r28
    mtcrf 0xFF, r29
    mtctr r30
    mtxer r31
    lmw r3, TrkRegisters.mGpr[3](r2)
    lwz r0, TrkRegisters.mGpr[0](r2)
    lwz r1, TrkRegisters.mGpr[1](r2)
    lwz r2, TrkRegisters.mGpr[2](r2)
    rfi
stay:
    lis r2, gTrkState@h
    ori r2, r2, gTrkState@l
    lwz r0, TrkState.mMsr(r2)
    sync
    mtmsr r0
    sync
    lwz r0, TrkState.mLr(r2)
    mtlr r0
    lwz r0, TrkState.mCtr(r2)
    mtctr r0
    lwz r0, TrkState.mXer(r2)
    mtxer r0
    lwz r0, TrkState.mDsisr(r2)
    mtdsisr r0
    lwz r0, TrkState.mDar(r2)
    mtdar r0
    lmw r3, TrkState.mGpr[3](r2)
    lwz r0, TrkState.mGpr[0](r2)
    lwz r1, TrkState.mGpr[1](r2)
    lwz r2, TrkState.mGpr[2](r2)
    b TrkProgramStopped
}

#endif

#define SPR(number) (0x7C800000 | ((number) & 0x1F) << 16 | ((number) >> 5 & 0x1F) << 11)

static inline s32 RunCode(void* value, u32* code) {
    code[kCodeSize - 1] = kReturn;
    TrkFlushCache((u32)code, kCodeSize * sizeof(u32));
    ((TrkCode)code)(value, sKeep);
    return 0;
}

static inline s32 CodeSpecial(void* value, u32 number, s32 read) {
    u32 code[kCodeSize] = { kNop, kNop, kNop, kNop, kNop, kNop, kNop, kNop, kNop, kNop };
    if (read) {
        code[0] = SPR(number) | 0x2A6;          /* mfspr r4, number */
        code[1] = 0x90830000;                   /* stw r4, 0(r3) */
    } else {
        code[0] = 0x80830000;                   /* lwz r4, 0(r3) */
        code[1] = SPR(number) | 0x3A6;          /* mtspr number, r4 */
    }
    return RunCode(value, code);
}

static inline s32 CodePaired(void* value, u32 number, s32 read) {
    u32 code[kCodeSize] = { kNop, kNop, kNop, kNop, kNop, kNop, kNop, kNop, kNop, kNop };
    if (read) {
        code[0] = number << 21 | 0xF0030000;    /* psq_st number, 0(r3) */
    } else {
        code[0] = number << 21 | 0xE0030000;    /* psq_l number, 0(r3) */
    }
    return RunCode(value, code);
}

static inline s32 CodeFloat(void* value, u32 number, s32 read) {
    s32 error = 0;
    u32 code[kCodeSize] = { kNop, kNop, kNop, kNop, kNop, kNop, kNop, kNop, kNop, kNop };
    if (number < 32) {
        if (read) {
            code[0] = number << 21 | 0xD8030000;    /* stfd number, 0(r3) */
        } else {
            code[0] = number << 21 | 0xC8030000;    /* lfd number, 0(r3) */
        }
        error = RunCode(value, code);
    } else if (number == 32) {                      /* the status: nothing reads or writes it */
        *(u64*)value &= 0xFFFFFFFF;
    } else if (number == 33) {
        if (!read) *(u32*)value = ((u32*)value)[1];
        error = CodeSpecial(value, kSprFpecr, read);
        if (read) *(u64*)value = *(u32*)value & 0xFFFFFFFFull;
    }
    return error;
}

s32 TrkCheckMemory(const u8* start, u32 size, s32 write) {
    const u8* end = start + (size - 1);
    s32 error = kTrkBadRange;
    s32 i;
    if (end < start) return kTrkBadRange;
    for (i = 0; i < (s32)(sizeof(sMemory) / sizeof(sMemory[0])); i++) {
        if (start <= (const u8*)sMemory[i].mEnd && end >= (const u8*)sMemory[i].mStart) {
            if ((write == 0 && !sMemory[i].mReadable) || (write == 1 && !sMemory[i].mWritable)) {
                error = kTrkBadRange;
            } else {
                error = 0;
                if (start < (const u8*)sMemory[i].mStart) {
                    error = TrkCheckMemory(start, sMemory[i].mStart - (u32)start, write);
                }
                if (error == 0 && end > (const u8*)sMemory[i].mEnd) {
                    error = TrkCheckMemory((const u8*)sMemory[i].mEnd, (u32)end - sMemory[i].mEnd, write);
                }
            }
            break;
        }
    }
    return error;
}

s32 TrkAccessMemory(void* data, u32 address, u32* size, s32 option, s32 read) {
    TrkExceptionInfo kept = gTrkException;
    u32 at;
    s32 error;
    u32 msr;
    u32 msrProgram;
    gTrkException.mHappened = 0;
    at = TrkAddress(address);
    error = TrkCheckMemory((const u8*)at, *size, read == 0);
    if (error != 0) {
        *size = 0;
    } else {
        msr = TrkGetMsr();
        msrProgram = msr | (gTrkRegisters.mMsr & kMsrTranslate);
        if (read) {
            TrkCopyMemory(data, (void*)at, *size, msr, msrProgram);
        } else {
            TrkCopyMemory((void*)at, data, *size, msrProgram, msr);
            TrkFlushCache(at, *size);
            if (address != at) TrkFlushCache(address, *size);
        }
    }
    if (gTrkException.mHappened) {
        *size = 0;
        error = kTrkFaulted;
    }
    gTrkException = kept;
    return error;
}

s32 TrkReadInstruction(u32* out, u32 address) {
    u32 size = sizeof(*out);
    s32 error = TrkAccessMemory(out, address, &size, 0, 1);
    if (error == 0 && size != sizeof(*out)) error = kTrkBadRange;
    return error;
}

s32 TrkAccessRegisters(u32 first, u32 last, TrkBuffer* buffer, u32* size, s32 read) {
    TrkExceptionInfo kept;
    s32 error;
    u32 count;
    u32* at;
    if (last > 36) return kTrkBadRegister;
    kept = gTrkException;
    gTrkException.mHappened = 0;
    at = &gTrkRegisters.mGpr[first];
    count = last - first + 1;
    *size = count * sizeof(u32);
    if (read) {
        error = TrkAppendU32s(buffer, at, count);
    } else {
        error = TrkReadU32s(buffer, at, count);
    }
    if (gTrkException.mHappened) {
        *size = 0;
        error = kTrkFaulted;
    }
    gTrkException = kept;
    return error;
}

s32 TrkAccessFloats(u32 first, u32 last, TrkBuffer* buffer, u32* size, s32 read) {
    u64 value;
    TrkExceptionInfo kept;
    s32 error;
    u32 i;
    if (last > 33) return kTrkBadRegister;
    kept = gTrkException;
    gTrkException.mHappened = 0;
    TrkSetMsr(TrkGetMsr() | kMsrFloats);
    *size = 0;
    error = 0;
    for (i = first; i <= last && error == 0; i++) {
        if (read) {
            CodeFloat(&value, i, read);
            error = TrkAppendU64(buffer, value);
        } else {
            TrkReadU64(buffer, &value);
            error = CodeFloat(&value, i, read);
        }
        *size += sizeof(value);
    }
    if (gTrkException.mHappened) {
        *size = 0;
        error = kTrkFaulted;
    }
    gTrkException = kept;
    return error;
}

/* `last` is never before `first`: the requests are checked for that. If it were, nothing would set the result. */
s32 TrkAccessSpecial(u32 first, u32 last, TrkBuffer* buffer, u32* size, s32 read) {
    TrkExceptionInfo kept;
    s32 error;
    u32* at;
    u32 count;
    if (last > 96) return kTrkBadRegister;
    kept = gTrkException;
    gTrkException.mHappened = 0;
    *size = 0;
    if (first <= last) {
        at = (u32*)&gTrkRegisters.mSr + first;          /* these and all that follow */
        count = last - first + 1;
        *size += count * sizeof(u32);
        if (read) {
            error = TrkAppendU32s(buffer, at, count);
        } else {
            if (at <= &gTrkRegisters.mTimeHigh && at + count - 1 >= &gTrkRegisters.mTimeLow) gTrkRestore.mTime = 1;
            if (at <= &gTrkRegisters.mDec && at + count - 1 >= &gTrkRegisters.mDec) gTrkRestore.mDec = 1;
            error = TrkReadU32s(buffer, at, count);
        }
    }
    if (gTrkException.mHappened) {
        *size = 0;
        error = kTrkFaulted;
    }
    gTrkException = kept;
    return error;
}

s32 TrkAccessPaired(u32 first, u32 last, TrkBuffer* buffer, u32* size, s32 read) {
    u32 value[2];
    TrkExceptionInfo kept;
    u32 special;
    s32 error;
    u32 i;
    if (last > 31) return kTrkBadRegister;
    kept = gTrkException;
    gTrkException.mHappened = 0;
    CodeSpecial(&special, kSprHid2, 1);
    special |= kPairedOn;
    CodeSpecial(&special, kSprHid2, 0);
    special = 0;
    CodeSpecial(&special, kSprGqr0, 0);
    *size = 0;
    error = 0;
    for (i = first; i <= last && error == 0; i++) {
        if (read) {
            CodePaired(value, i, read);
            error = TrkAppendU64(buffer, *(u64*)value);
        } else {
            TrkReadU64(buffer, (u64*)value);
            error = CodePaired(value, i, read);
        }
        *size += sizeof(value);
    }
    if (gTrkException.mHappened) {
        *size = 0;
        error = kTrkFaulted;
    }
    gTrkException = kept;
    return error;
}

void TrkProgramStopped(void) {
    TrkEvent event;
    u32 instruction;
    s32 kind;
    if (gTrkState.mInterrupted) {
        gTrkState.mInterrupted = 0;
        return;
    }
    switch ((u16)gTrkRegisters.mException) {
    case kTrapVector:
    case kTraceVector:
        TrkReadInstruction(&instruction, gTrkRegisters.mPc);
        if (instruction == kSupportCall) {
            kind = kTrkSupport;
        } else {
            kind = kTrkBreakpoint;
        }
        break;
    default:
        kind = kTrkExceptionStop;
        break;
    }
    TrkMakeEvent(&event, kind);
    TrkPostEvent(&event);
}

static inline s32 TakeStep(void) {
    sStep.mActive = 1;
    TrkLog(1, "TargetDoStep()\n");
    gTrkRegisters.mMsr |= kMsrTrace;
    if (sStep.mKind == kStepCount || sStep.mKind == kStepCountOver) sStep.mCount--;
    gTrkState.mStopped = 0;
    return 0;
}

static inline s32 StepsDone(void) {
    s32 done = 1;
    gTrkRegisters.mMsr &= ~kMsrTrace;
    if (sStep.mActive && (u16)gTrkRegisters.mException == kTraceVector) {
        switch (sStep.mKind) {
        case kStepCount:
            if (sStep.mCount > 0) done = 0;
            break;
        case kStepRange:
            if (gTrkRegisters.mPc >= sStep.mStart && gTrkRegisters.mPc <= sStep.mEnd) done = 0;
            break;
        }
    }
    return done;
}

s32 TrkOnStopped(TrkEvent* event) {
    s32 error = 0;
    switch (event->mKind) {
    case kTrkBreakpoint:
    case kTrkExceptionStop:
        if (sStep.mActive) {
            if (StepsDone()) {
                sStep.mActive = 0;
            } else {
                TakeStep();
            }
        }
        if (!sStep.mActive) {
            gTrkState.mStopped = 1;
            error = TrkNotify(kTrkStopped);
        }
        break;
    }
    return error;
}

s32 TrkAddStop(TrkBuffer* buffer) {
    TrkStopMessage message;
    u32 instruction;
    memset(&message, 0, sizeof(message));
    message.mSize = sizeof(message);
    message.mKind = kTrkStopped;
    message.mPc = gTrkRegisters.mPc;
    TrkReadInstruction(&instruction, message.mPc);
    message.mInstruction = instruction;
    message.mException = (u16)gTrkRegisters.mException;
    return TrkAppendU8s(buffer, (u8*)&message, sizeof(message));
}

s32 TrkAddFault(TrkBuffer* buffer) {
    TrkStopMessage message;
    u32 instruction;
    memset(&message, 0, sizeof(message));
    message.mSize = sizeof(message);
    message.mKind = kTrkFaultedInside;
    message.mPc = gTrkException.mPc;
    TrkReadInstruction(&instruction, message.mPc);
    message.mInstruction = instruction;
    message.mException = gTrkException.mId;
    return TrkAppendU8s(buffer, (u8*)&message, sizeof(message));
}

s32 TrkStepCount(u32 count, s32 over) {
    if (over) return kTrkUnsupported;
    sStep.mKind = kStepCount;
    sStep.mCount = count;
    return TakeStep();
}

s32 TrkStepRange(u32 start, u32 end, s32 over) {
    if (over) return kTrkUnsupported;
    sStep.mKind = kStepRange;
    sStep.mStart = start;
    sStep.mEnd = end;
    return TakeStep();
}

u32 TrkGetPc(void) {
    return gTrkRegisters.mPc;
}

s32 TrkHandleSupport(void) {
    s32 result;
    s32 error;
    u32 place;
    u32* size;
    TrkEvent event;
    s32 call = gTrkRegisters.mGpr[3];
    if (call != kTrkReadFile && call != kTrkWriteFile && call != kTrkOpenFile && call != kTrkCloseFile && call != kTrkPlaceFile) {
        TrkMakeEvent(&event, kTrkExceptionStop);
        TrkPostEvent(&event);
        return 0;
    }
    if (call == kTrkOpenFile) {
        error = TrkOpen((const char*)gTrkRegisters.mGpr[4], gTrkRegisters.mGpr[5], (u32*)gTrkRegisters.mGpr[6], &result);
        if (result == 0 && error != 0) result = 1;
        gTrkRegisters.mGpr[3] = result;
    } else if (call == kTrkCloseFile) {
        error = TrkClose(gTrkRegisters.mGpr[4], &result);
        if (result == 0 && error != 0) result = 1;
        gTrkRegisters.mGpr[3] = result;
    } else if (call == kTrkPlaceFile) {
        place = *(u32*)gTrkRegisters.mGpr[5];
        error = TrkPlaceInFile(gTrkRegisters.mGpr[4], &place, gTrkRegisters.mGpr[6], &result);
        if (result == 0 && error != 0) result = 1;
        gTrkRegisters.mGpr[3] = result;
        *(u32*)gTrkRegisters.mGpr[5] = place;
    } else {
        size = (u32*)gTrkRegisters.mGpr[5];
        error = TrkAccessFile(gTrkRegisters.mGpr[4], (u8*)gTrkRegisters.mGpr[6], size, &result, 1, call == kTrkReadFile);
        if (result == 0 && error != 0) result = 1;
        gTrkRegisters.mGpr[3] = result;
        if (call == kTrkReadFile) TrkFlushCache(gTrkRegisters.mGpr[6], *size);
    }
    gTrkRegisters.mPc += 4;
    return error;
}

s32 TrkIsStopped(void) {
    return gTrkState.mStopped;
}

void TrkSetStopped(s32 stopped) {
    gTrkState.mStopped = stopped;
}

s32 TrkStopProgram(void) {
    gTrkState.mStopped = 1;
    return 0;
}

void TrkSetInputPending(volatile u8* pending) {
    gTrkState.mInputPending = pending;
}
