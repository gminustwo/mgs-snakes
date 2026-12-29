#include "Runtime/Trk.h"
#include "Runtime/TrkVectors.h"
#include "Sdk/DebuggerPort.h"
#include "Sdk/OS.h"
#include "Sdk/PPCArch.h"

/* The cable to the other computer, whichever it is. */

typedef struct TrkDriver {
    s32 (*mInit)(volatile u8** pending, TrkInterruptFn interrupt);
    s32 (*mEnableInterrupts)(void);             /* 0x04 */
    s32 (*mShutdown)(void);
    s32 (*mPoll)(void);                         /* 0x0C */
    s32 (*mRead)(void* data, u32 size);
    s32 (*mWrite)(const void* data, u32 size);  /* 0x14 */
    s32 (*mOpen)(void);
    s32 (*mClose)(void);                        /* 0x1C */
    s32 (*mBeforeRun)(void);
    s32 (*mAfterRun)(void);                     /* 0x24 */
} TrkDriver;

static TrkDriver gTrkDriver = { 0 };
static u8 sNetwork;

static const u8 sMark[4] = { 0, 'E', 'N', 'D' };

/* Assembly in the game, and no C for it: the test runs know nothing of this one. */
#ifdef __MWERKS__

asm void TrkEnterWithContext(register void* context, register u32 exception) {
    nofralloc
    lwz r0, OSContext.mGpr[0](context)
    lwz r1, OSContext.mGpr[1](context)
    lwz r2, OSContext.mGpr[2](context)
    lhz r5, OSContext.mState(context)
    rlwinm. r6, r5, 0, 30, 30
    beq some
    rlwinm r5, r5, 0, 31, 29
    sth r5, OSContext.mState(context)
    lmw r5, OSContext.mGpr[5](context)
    b rest
some:
    lmw r13, OSContext.mGpr[13](context)
rest:
    mr r31, context
    mr r3, exception
    lwz r4, OSContext.mCr(r31)
    mtcrf 0xFF, r4
    lwz r4, OSContext.mLr(r31)
    mtlr r4
    lwz r4, OSContext.mCtr(r31)
    mtctr r4
    lwz r4, OSContext.mXer(r31)
    mtxer r4
    mfmsr r4
    rlwinm r4, r4, 0, 17, 15
    rlwinm r4, r4, 0, 31, 29
    mtmsr r4
    mtspr SPRG1, r2
    lwz r4, OSContext.mGpr[3](r31)
    mtspr SPRG2, r4
    lwz r4, OSContext.mGpr[4](r31)
    mtspr SPRG3, r4
    lwz r2, OSContext.mSrr0(r31)
    lwz r4, OSContext.mSrr1(r31)
    lwz r31, OSContext.mGpr[31](r31)
    b TrkInterrupt
}

#endif

void TrkOnCable(s32 interrupt, void* context) {
    OSEnableScheduler();
    TrkEnterWithContext(context, 0x500);
}

s32 TrkChooseCable(s32 hardware) {
    s32 result = 1;
    OSReport("Devkit set to : %ld\n", hardware);
    sNetwork = 0;
    if (hardware == kTrkHardwareNetwork) {
        OSReport("MetroTRK : Set to BBA\n");
        sNetwork = 1;
        gTrkDriver.mInit = TrkNetInit;
        gTrkDriver.mOpen = TrkNetOpen;
        gTrkDriver.mClose = TrkNetClose;
        gTrkDriver.mRead = TrkNetRead;
        gTrkDriver.mWrite = TrkNetWrite;
        gTrkDriver.mShutdown = TrkNetShutdown;
        gTrkDriver.mPoll = TrkNetPoll;
        gTrkDriver.mBeforeRun = TrkNetBeforeRun;
        gTrkDriver.mAfterRun = TrkNetAfterRun;
        gTrkDriver.mEnableInterrupts = NULL;
        return 0;
    } else if (hardware == kTrkHardwareGdev) {
        OSReport("MetroTRK : Set to GDEV hardware\n");
        result = DbgPortIsStub();
        gTrkDriver.mInit = TrkGdevInit;
        gTrkDriver.mOpen = TrkGdevOpen;
        gTrkDriver.mClose = TrkGdevClose;
        gTrkDriver.mRead = TrkGdevRead;
        gTrkDriver.mWrite = TrkGdevWrite;
        gTrkDriver.mShutdown = TrkGdevShutdown;
        gTrkDriver.mPoll = TrkGdevPoll;
        gTrkDriver.mBeforeRun = TrkGdevBeforeRun;
        gTrkDriver.mAfterRun = TrkGdevAfterRun;
        gTrkDriver.mEnableInterrupts = TrkGdevEnableInterrupts;
    } else if (hardware == kTrkHardwareAmc) {
        OSReport("MetroTRK : Set to AMC DDH hardware\n");
        result = DbgStubIsStub();
        gTrkDriver.mInit = TrkAmcInit;
        gTrkDriver.mOpen = TrkAmcOpen;
        gTrkDriver.mClose = TrkAmcClose;
        gTrkDriver.mRead = TrkAmcRead;
        gTrkDriver.mWrite = TrkAmcWrite;
        gTrkDriver.mShutdown = TrkAmcShutdown;
        gTrkDriver.mPoll = TrkAmcPoll;
        gTrkDriver.mBeforeRun = TrkAmcBeforeRun;
        gTrkDriver.mAfterRun = TrkAmcAfterRun;
        gTrkDriver.mEnableInterrupts = TrkAmcEnableInterrupts;
    } else {
        OSReport("MetroTRK : Set to UNKNOWN hardware. (%ld)\n", hardware);
        OSReport("MetroTRK : Invalid hardware ID passed from OS\n");
        OSReport("MetroTRK : Defaulting to GDEV Hardware\n");
    }
    return result;
}

s32 TrkOpenCable(u32 rate, u32 r4, u32 r5, volatile u8** pending) {
    gTrkDriver.mInit(pending, TrkOnCable);
    gTrkDriver.mOpen();
    return 0;
}

void TrkEnableCable(void) {
    if (!sNetwork && gTrkDriver.mEnableInterrupts) gTrkDriver.mEnableInterrupts();
}

s32 TrkPollCable(void) {
    return gTrkDriver.mPoll();
}

s32 TrkReadCable(void* data, u32 size) {
    return gTrkDriver.mRead(data, size) == 0 ? 0 : -1;
}

s32 TrkWriteCable(const void* data, u32 size) {
    return gTrkDriver.mWrite(data, size) == 0 ? 0 : -1;
}

void TrkAfterRun(void) {
    gTrkDriver.mAfterRun();
}

void TrkBeforeRun(void) {
    gTrkDriver.mBeforeRun();
}

void TrkReportLine(const char* text) {
    OSReport("%s\n", text);
}

/* writes a mark into the code of the OS where a program that has ended stands: in place of its second instruction */
void TrkMarkHalt(void) {
    u32* halt = (u32*)PPCHalt;
    fn_80003130(halt + 1, sMark, sizeof(sMark));
    ICInvalidateRange(halt + 1, sizeof(sMark));
    DCFlushRange(halt + 1, sizeof(sMark));
}

void TrkCableHook(void) {
}
