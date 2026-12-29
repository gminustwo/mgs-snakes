#include "Engine/CRSystem.h"
#include "Engine/Display.h"
#include "Engine/FrameBars.h"
#include "Engine/ObjectDraw.h"
#include "Engine/SystemMemory.h"
#include "Engine/gcn_dgd.h"
#include "Game/Boot.h"
#include "Runtime/String.h"
#include "Sdk/PAD.h"

/* The main program's part of the drawing: memory for the pictures, the queue to the graphics chip, and the order in which frames are
   drawn, finished and shown. What is asked of it after that is in CR_SystemView.c (one file in the original). */

enum { kFifoSize = 0xFA000, kFifoHigh = 0xF6000, kFifoLow = 0xEE000, kFirstFifoSize = 0x10000 };
enum { kCounter = 0x0FFFFFFF };

enum { kModeEurope, kModeEurope60, kModeInterlaced, kModeProgressive };         /* sModes */

#define SAMPLES {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}

static GXRenderModeObj sModes[] = {
    {kViPal * 4 + kViInterlaced, 512, 448, 528, 40, 23, 640, 528, 1, 0, 0, {SAMPLES}, {8, 8, 10, 12, 10, 8, 8}},
    {kViEurgb60 * 4 + kViInterlaced, 512, 448, 528, 40, 16, 640, 448, 1, 0, 0, {SAMPLES}, {8, 8, 10, 12, 10, 8, 8}},
    {kViNtsc * 4 + kViInterlaced, 512, 448, 448, 40, 16, 640, 448, 1, 0, 0, {SAMPLES}, {8, 8, 10, 12, 10, 8, 8}},
    {kViNtsc * 4 + kViProgressive, 512, 448, 448, 40, 16, 640, 448, 0, 0, 0, {SAMPLES}, {4, 4, 16, 16, 16, 4, 4}},
};

CRSystem gSystem;
static GXFifoObj* sFirstFifo;       /* the library starts with a queue of its own */
static s32 sPixelFormat;            /* wanted from the next frame on */
static s32 sBlack;

void FifoStart(void);
void CopySetClear(s32 buffer, s32 quarter, s32 clear);
void NextFrame(volatile u32* frame);
void SetQuantizers(void);
void OnDsi(u16 error, OSContext* context, u32 dsisr, u32 address);
void OnIsi(u16 error, OSContext* context, ...);
void OnProgram(u16 error, OSContext* context, ...);
void OnProtection(u16 error, OSContext* context, u32 dsisr, u32 address);
void* GxFifoThread(void* argument);
void GxFifoWork(void);
void BeforeRetrace(u32 count);
s32 StartFrame(void);
void AfterRetrace(u32 count);
s32 SetBlack(s32 black);
void ChangePixelFormat(void);
void BreakpointReached(void);
void DrawIsDone(void);
void WaitForFrames(void);
void XfbToTexture(u8* from, u16* to);

#define ROUND_UP(x) (((u32)(x) + 31) & ~31)
#define ROUND_DOWN(x) ((u32)(x) & ~31)

void fn_8004AC68(void* memory, u32 size) {
    GXColor black = {0, 0, 0, 255};
    MemoryGet get;
    MemoryFree release;
    u8* lo;
    u8* hi;
    u8* start;
    u32 width;
    s32 cold;
    s32 i;
    u32 bytes;

    FrameBarsInit();
    memset(&gSystem, 0, sizeof(gSystem));
    gSystem.mBlack = 2;
    gSystem.mPhase = 3;
    gSystem.mFramesShown = 0;
    OSInit();
    DVDInit();
    DVDSetAutoInvalidation(1);
    fn_8004BCB0();
    VIInit();
    VISetBlack(1);
    SetBlack(1);
    VIFlush();
    VIWaitForRetrace();
    OSSetErrorHandler(2, (OSErrorHandler)OnDsi);
    OSSetErrorHandler(3, OnIsi);
    OSSetErrorHandler(7, OnProgram);
    OSSetErrorHandler(15, (OSErrorHandler)OnProtection);
    gSystem.mDisk = *DVDGetCurrentDiskID();

    /* only if nobody has set others */
    get = fn_8004DDEC(GetFromHeapToo);
    if (get != NULL) {
        fn_8004DDEC(get);
    }
    release = fn_8004DE00(FreeToHeapToo);
    if (release != NULL) {
        fn_8004DE00(release);
    }

    switch (VIGetTvFormat()) {
    case kViNtsc:
    case kViMpal:
        cold = OSGetResetCode() == 0x80000000;
        if (cold && VIGetDTVStatus() != 0 && OSGetProgressiveMode() == 1) {
            gSystem.mModeNumber = kModeProgressive;
        } else {
            gSystem.mModeNumber = kModeInterlaced;
        }
        gSystem.mPictures = 60;
        break;
    case kViPal:
    case kViEurgb60:
        gSystem.mModeNumber = kModeEurope;
        gSystem.mPictures = 50;
        break;
    }
    gSystem.mMode = &sModes[gSystem.mModeNumber];

    lo = OSGetArenaLo();
    hi = OSGetArenaHi();
    memset(lo, 0, hi - lo);
    width = (u16)(gSystem.mMode->mWidth + 15) & ~15;
    gSystem.mCopyBytes = width * gSystem.mMode->mHeight * 2;
    gSystem.mBufferBytes = width * gSystem.mMode->mCopiedHeight * 2;
    if (memory != NULL) {
        for (i = 0; i < kCRBuffers; i++) {
            switch (i) {
            case 0:
            case 2:
                bytes = ROUND_UP(gSystem.mBufferBytes);
                break;
            case 1:
            default:
                bytes = ROUND_UP(gSystem.mCopyBytes);
                break;
            }
            gSystem.mBuffers[i] = memory;
            memory = (u8*)memory + bytes;
        }
    } else {
        for (i = 0; i < kCRBuffers; i++) {
            switch (i) {
            case 0:
            case 2:
                bytes = gSystem.mBufferBytes;
                break;
            case 1:
            default:
                bytes = gSystem.mCopyBytes;
                break;
            }
            gSystem.mBuffers[i] = lo;
            lo = (u8*)ROUND_UP(lo + bytes);
        }
        OSSetArenaLo(lo);
    }

    lo = OSGetArenaLo();
    hi = OSGetArenaHi();
    start = OSInitAlloc(lo, hi, 1);
    OSSetArenaLo(start);
    lo = (u8*)ROUND_UP(start);
    hi = (u8*)ROUND_DOWN(hi);
    memset(lo, 0, hi - lo);
    OSSetCurrentHeap(OSCreateHeap(lo, hi));
    OSSetArenaLo(hi);

    VIConfigure(gSystem.mMode);
    gSystem.mShown = gSystem.mNext = gSystem.mBuffers[0];
    VISetNextFrameBuffer(gSystem.mBuffers[0]);
    gSystem.mShowState = kCRNothing;
    gSystem.mDrawn = gSystem.mBuffers[2];
    VIFlush();
    VIWaitForRetrace();

    gSystem.mFifos[0] = fn_8004DD4C(2 * sizeof(GXFifoObj), 1, "CR_System.c", 668);
    gSystem.mFifos[1] = gSystem.mFifos[0] + 1;
    gSystem.mFifoMemory = fn_8004DD4C(kFifoSize, 1, "CR_System.c", 671);
    GXInitFifoBase(gSystem.mFifos[gSystem.mFifo], gSystem.mFifoMemory, kFifoSize);
    GXInitFifoLimits(gSystem.mFifos[gSystem.mFifo], kFifoHigh, kFifoLow);
    sFirstFifo = fn_8004DD4C(kFirstFifoSize, 1, "CR_System.c", 681);
    GXInit(sFirstFifo, kFirstFifoSize);

    gSystem.mPixelFormat = 0;
    sPixelFormat = 0;
    fn_8004D778(0, 0, gSystem.mMode->mWidth, gSystem.mMode->mHeight);           /* the wrong way round: a frame sets it again */
    GXSetDispCopySrc(0, 0, gSystem.mMode->mWidth, gSystem.mMode->mHeight);
    GXSetDispCopyDst(gSystem.mMode->mWidth, gSystem.mMode->mCopiedHeight);
    GXSetDispCopyYScale((f32)gSystem.mMode->mCopiedHeight / (f32)gSystem.mMode->mHeight);
    GXSetCopyFilter(gSystem.mMode->mAntialias, gSystem.mMode->mPattern, 1, gSystem.mMode->mFilter);
    GXSetCopyClamp(3);
    GXSetPixelFmt(gSystem.mPixelFormat, 0);
    GXSetDither(1);
    GXSetCopyClear(black, 0x00FFFFFF);
    GXSetColorUpdate(1);
    GXSetAlphaUpdate(1);
    GXCopyDisp(gSystem.mBuffers[0], 1);
    GXCopyDisp(gSystem.mBuffers[0], 1);
    GXCopyDisp(gSystem.mBuffers[2], 1);
    CopySetClear(0, kCRAllQuarters, -1);
    CopySetClear(2, kCRAllQuarters, -1);
    GXSetColorUpdate(1);
    GXSetAlphaUpdate(0);
    GXDrawDone();
    if (gSystem.mMode->mTvMode & 1) {
        VIWaitForRetrace();
    }
    PADSetSpec(5);
    FifoStart();
    OSInitSemaphore(&gSystem.mPlaces, 1);
    OSInitSemaphore(&gSystem.mRetraces, 0);
    GXSetBreakPtCallback(BreakpointReached);
    GXSetDrawDoneCallback(DrawIsDone);
    VISetPreRetraceCallback(BeforeRetrace);
    VISetPostRetraceCallback(AfterRetrace);
    if (OSCreateThread(&gSystem.mThread, GxFifoThread, NULL, &gSystem.mStack[sizeof(gSystem.mStack) - 4], sizeof(gSystem.mStack) - 4, 31, 0)) {
        OSResumeThread(&gSystem.mThread);
    }
}

/* From the library's own queue to ours. */
void FifoStart(void) {
    void* read;
    void* write;

    GXWaitDrawDone();
    GXSetCPUFifo(gSystem.mFifos[gSystem.mFifo]);
    GXSetGPFifo(gSystem.mFifos[gSystem.mFifo]);
    fn_8004DDC0(sFirstFifo, "CR_System.c", 465);
    GXGetFifoPtrs(GXGetCPUFifo(), &read, &write);
    GXEnableBreakPt(write);
    gSystem.mChip = kCRChipWaits;
    gSystem.mFifoEnd = gSystem.mBreak = write;
    GXSetMisc(2, 0);
}

void fn_8004B44C(void) {
    gSystem.mUntimed = 1;
}

void fn_8004B460(void) {
    GXInvalidateTexAll();
    memset(gSystem.mWritten, 0, sizeof(gSystem.mWritten));
}

/* The memory of a copy is reused in the same frame: the chip's texture cache may still have what was there before. */
void CopySetClear(s32 buffer, s32 quarter, s32 clear) {
    s32 i;

    if (quarter == kCRAllQuarters) {
        for (i = 0; i < kCRQuarters; i++) {
            gSystem.mClear[buffer][i] = clear;
            if (clear != -1) {
                if (gSystem.mWritten[buffer][i]) {
                    fn_8004B460();
                } else {
                    gSystem.mWritten[buffer][i] = 1;
                }
            }
        }
    } else {
        gSystem.mClear[buffer][quarter] = clear;
        if (clear != -1) {
            if (gSystem.mWritten[buffer][quarter]) {
                GXInvalidateTexAll();
                memset(gSystem.mWritten, 0, sizeof(gSystem.mWritten));
            } else {
                gSystem.mWritten[buffer][quarter] = 1;
            }
        }
    }
}

/* The memory that fn_8004C3D0 gives lies over the end of one buffer and the start of the next (a guess). */
void fn_8004B588(s32 part, s32 clear) {
    if (gSystem.mDrawn == gSystem.mBuffers[0]) {
        switch (part) {
        case 4:
            CopySetClear(0, kCRAllQuarters, clear);
            CopySetClear(1, kCRAllQuarters, clear);
            break;
        case 0:
            CopySetClear(0, 0, clear);
            CopySetClear(0, 1, clear);
            break;
        case 1:
            CopySetClear(0, 1, clear);
            CopySetClear(0, 2, clear);
            break;
        case 2:
            CopySetClear(1, 0, clear);
            CopySetClear(1, 1, clear);
            break;
        case 3:
            CopySetClear(1, 2, clear);
            CopySetClear(1, 3, clear);
            break;
        }
    } else {
        switch (part) {
        case 4:
            CopySetClear(1, kCRAllQuarters, clear);
            CopySetClear(2, kCRAllQuarters, clear);
            break;
        case 0:
            CopySetClear(1, 0, clear);
            CopySetClear(1, 1, clear);
            break;
        case 1:
            CopySetClear(1, 1, clear);
            CopySetClear(1, 2, clear);
            break;
        case 2:
            CopySetClear(2, 0, clear);
            CopySetClear(2, 1, clear);
            break;
        case 3:
            CopySetClear(2, 2, clear);
            CopySetClear(2, 3, clear);
            break;
        }
    }
}

void fn_8004B784(s32 quarter, s32 clear) {
    if (gSystem.mDrawn == gSystem.mBuffers[0]) {
        CopySetClear(0, quarter, clear);
    } else {
        CopySetClear(2, quarter, clear);
    }
}

void fn_8004B7D8(s32 quarter, s32 clear) {
    CopySetClear(1, quarter, clear);
}

void BufferTake(s32 buffer, s32 quarter, s32 taken) {
    if (quarter == kCRAllQuarters) {
        gSystem.mTaken[buffer][0] = taken;
        gSystem.mTaken[buffer][1] = taken;
        gSystem.mTaken[buffer][2] = taken;
        gSystem.mTaken[buffer][3] = taken;
    } else {
        gSystem.mTaken[buffer][quarter] = taken;
    }
}

void fn_8004B850(s32 quarter, s32 taken) {
    BufferTake(1, quarter, taken);
}

void BuffersSwap(void) {
    if (gSystem.mDrawn == gSystem.mBuffers[0]) {
        gSystem.mDrawn = gSystem.mBuffers[2];
    } else {
        gSystem.mDrawn = gSystem.mBuffers[0];
    }
}

/* Ends a frame. show 1: the television gets it; 0: not; -1: it isn't even counted, nor waited for. */
void fn_8004B8A8(s32 show) {
    void* read;
    s32 enabled;
    s32 drawn;

    if (show != -1) {
        if (!gSystem.mUntimed) {
            FrameBarsFrameEnd();
        }
        if (!gSystem.mUntimed) {
            FrameBarsPlaceBegin();
        }
        OSWaitSemaphore(&gSystem.mPlaces);
        if (!gSystem.mUntimed) {
            FrameBarsPlaceEnd();
        }
    }
    while (gSystem.mFrames[gSystem.mFrameDrawn].mEnd != NULL) {
    }
    enabled = OSDisableInterrupts();
    drawn = gSystem.mFrameDrawn;
    gSystem.mFrames[drawn].mPixels = gSystem.mDrawn;
    if (show == -1) {
        gSystem.mFrames[drawn].mShow = 0;
        gSystem.mFrames[drawn].mUntimed = 1;
        gSystem.mFrames[drawn].mWaited = 0;
        gSystem.mFrames[drawn].mStarted = 0;
    } else {
        gSystem.mFrames[drawn].mShow = show;
        gSystem.mFrames[drawn].mUntimed = gSystem.mUntimed;
        gSystem.mFrames[drawn].mWaited = 1;
        gSystem.mFrames[drawn].mStarted = 0;
        if (show == 1) {
            BuffersSwap();
        }
    }
    GXSetDrawDone();
    GXInvalidateVtxCache();
    GXInvalidateTexAll();
    fn_8004D778(gSystem.mMode->mWidth, gSystem.mMode->mHeight, 0, 0);
    GXFlush();
    GXGetFifoPtrs(GXGetCPUFifo(), &read, &gSystem.mFifoEnd);
    gSystem.mFramesDrawn++;
    gSystem.mFrames[drawn].mEnd = gSystem.mFifoEnd;
    NextFrame((volatile u32*)&gSystem.mFrameDrawn);
    if (gSystem.mChip >= kCRChipWaits && gSystem.mShowState == kCRNothing) {
        StartFrame();
    }
    OSRestoreInterrupts(enabled);
    ChangePixelFormat();
}

void NextFrame(volatile u32* frame) {
    (*frame)++;
    if (*frame >= kCRFrames) {
        *frame = 0;
    }
}

/* Whether at most one frame is on its way. */
s32 fn_8004BA98(void) {
    u32 shown = gSystem.mFramesShown;

    if (gSystem.mFramesDrawn - 1 == shown || gSystem.mFramesDrawn == shown) {
        return 1;
    }
    return 0;
}

/* Begins a frame. */
void fn_8004BACC(void) {
    if (!gSystem.mUntimed) {
        FrameBarsFrameBegin();
    }
    memset(gSystem.mWritten, 0, sizeof(gSystem.mWritten));
    gSystem.mCopies = 0;
    gSystem.mPhase = 0;
    fn_8000697C(gSystem.mDrawn, GetFromHeap, FreeToHeap);
}

void fn_8004BB44(void) {
    switch (VIGetTvFormat()) {
    case kViNtsc:
    case kViMpal:
        gSystem.mModeNumber = kModeProgressive;
        gSystem.mPictures = 60;
        break;
    case kViPal:
    case kViEurgb60:
        gSystem.mModeNumber = kModeEurope60;
        gSystem.mPictures = 60;
        break;
    }
    gSystem.mMode = &sModes[gSystem.mModeNumber];
    VIConfigure(gSystem.mMode);
    fn_8004D778(0, 0, gSystem.mMode->mWidth, gSystem.mMode->mHeight);
    GXSetDispCopySrc(0, 0, gSystem.mMode->mWidth, gSystem.mMode->mHeight);
    GXSetDispCopyDst(gSystem.mMode->mWidth, gSystem.mMode->mCopiedHeight);
    GXSetDispCopyYScale((f32)gSystem.mMode->mCopiedHeight / (f32)gSystem.mMode->mHeight);
    GXSetCopyFilter(gSystem.mMode->mAntialias, gSystem.mMode->mPattern, 1, gSystem.mMode->mFilter);
    GXSetCopyClamp(3);
    VIFlush();
    VIWaitForRetrace();
    if (gSystem.mMode->mTvMode & 1) {
        VIWaitForRetrace();
    }
    SetBlack(0);
}

/* How the paired-single loads and stores convert: 2 to 5 u8, u16, s8, s16; 6 and 7 are the game's own, s16 with 4096 for 1 and
   s16 with 1/8192 for 1 (both a guess). */
#ifdef __MWERKS__
#define SET_SPR(number, value) asm { mtspr number, value }
#else
#define SET_SPR(number, value) __builtin_ppc_mtspr(number, value)
#endif

void fn_8004BCB0(void) {
    SetQuantizers();
#ifdef __MWERKS__
    asm {
        lis r3, 0x3007
        addi r3, r3, 0x3007
        mtspr 918, r3
        lis r3, 0x0E07
        addi r3, r3, 0x0E07
        mtspr 919, r3
    }
#else
    __builtin_ppc_mtspr(918, 0x30073007);
    __builtin_ppc_mtspr(919, 0x0E070E07);
#endif
}

void SetQuantizers(void) {
#ifdef __MWERKS__
    asm {
        li r3, 4
        oris r3, r3, 4
        mtspr 914, r3
        li r3, 5
        oris r3, r3, 5
        mtspr 915, r3
        li r3, 6
        oris r3, r3, 6
        mtspr 916, r3
        li r3, 7
        oris r3, r3, 7
        mtspr 917, r3
    }
#else
    __builtin_ppc_mtspr(914, 0x00040004);
    __builtin_ppc_mtspr(915, 0x00050005);
    __builtin_ppc_mtspr(916, 0x00060006);
    __builtin_ppc_mtspr(917, 0x00070007);
#endif
}

/* After a crash the program goes on in one of these: a place for a breakpoint. */
void FaultWrite(void) {}
void FaultRead(void) {}
void FaultInstruction(void) {}
void FaultProgram(void) {}
void FaultOther(void) {}

s32 FaultShow(OSContext* context, u32 address, const char* what) {
    return 0;
}

void OnDsi(u16 error, OSContext* context, u32 dsisr, u32 address) {
    gSystem.mFaultAddress = address;
    gSystem.mFaultCode = context->mSrr0;
    FaultShow(context, address, "DSI");
    if (address == 0) {
        context->mSrr0 = (u32)FaultWrite;
    } else {
        context->mSrr0 = (u32)FaultRead;
    }
}

void OnIsi(u16 error, OSContext* context, ...) {
    gSystem.mFaultCode = context->mSrr0;
    FaultShow(context, 0, "ISI");
    context->mSrr0 = (u32)FaultInstruction;
}

void OnProgram(u16 error, OSContext* context, ...) {
    context->mSrr0 = (u32)FaultProgram;
}

void OnProtection(u16 error, OSContext* context, u32 dsisr, u32 address) {
    gSystem.mFaultAddress = address + 0x80000000;
    context->mSrr0 = (u32)FaultOther;
}

void* GxFifoThread(void* argument) {
    for (;;) {
        GxFifoWork();
        OSYieldThread();
    }
}

/* Nothing else to do: lets the chip go on into the frame that is being drawn, if the queue was too full. */
void GxFifoWork(void) {
    void* read;
    void* write;
    s32 enabled = OSDisableInterrupts();

    GXGetFifoPtrs(gSystem.mFifos[gSystem.mFifo], &read, &write);
    if (gSystem.mChip >= kCRChipWaits && gSystem.mShowState == kCRNothing && !StartFrame() && GXGetOverflowCount() != 0 &&
        gSystem.mChip != kCRChipRuns) {
        GXResetOverflowCount();
        if (gSystem.mChipTimed) {
            FrameBarsChipStarts();
            gSystem.mChipTimed = 0;
        }
        FrameBarsDrawBegin();
        gSystem.mChip = kCRChipRunsOn;
        GXEnableBreakPt(write);
        gSystem.mBreak = write;
    }
    OSRestoreInterrupts(enabled);
}

void BeforeRetrace(u32 count) {
    if (gSystem.mShowState == kCRReady) {
        gSystem.mShown = gSystem.mNext;
        VISetNextFrameBuffer(gSystem.mShown);
        if (gSystem.mBlack > 0 && --gSystem.mBlack == 0) {
            VISetBlack(0);
        }
        VIFlush();
        FrameBarsShown();
        gSystem.mShowState = kCRSent;
        gSystem.mChipTimed = 1;
        gSystem.mFramesShown++;
    }
    if (gSystem.mBeforeRetrace != NULL) {
        gSystem.mBeforeRetrace(count);
    }
}

/* Lets the chip work on the next frame, if one is there. */
s32 StartFrame(void) {
    void* end = gSystem.mFrames[gSystem.mFrameStarted].mEnd;

    if (end != NULL && !gSystem.mFrames[gSystem.mFrameStarted].mStarted) {
        if (gSystem.mChipTimed) {
            FrameBarsChipStarts();
            gSystem.mChipTimed = 0;
        }
        FrameBarsDrawBegin();
        gSystem.mChip = kCRChipRuns;
        GXEnableBreakPt(end);
        gSystem.mBreak = end;
        gSystem.mFrames[gSystem.mFrameStarted].mStarted = 1;
        NextFrame((volatile u32*)&gSystem.mFrameStarted);
        return 1;
    }
    return 0;
}

/* Counts for how many of the television's pictures the chip hasn't moved. */
void WatchChip(void) {
    void* read;
    void* write;
    u32 stuck;

    if (gSystem.mSeenFrame == gSystem.mFrameDone) {
        GXGetFifoPtrs(GXGetGPFifo(), &read, &write);
        if (gSystem.mSeenRead == read) {
            if (OSGetSemaphoreCount(&gSystem.mPlaces) == 0) {
                stuck = gSystem.mStuckFrames;
                gSystem.mStuckFrames = (stuck + 1) & kCounter;
            }
            if (gGxBreakpoint != read && gSystem.mShowState == kCRNothing) {
                stuck = gSystem.mStuck;
                gSystem.mStuck = (stuck + 1) & kCounter;
                return;
            }
        }
        gSystem.mSeenRead = read;
    } else {
        gSystem.mSeenFrame = gSystem.mFrameDone;
        gSystem.mSeenRead = NULL;
    }
    gSystem.mStuck = 0;
}

void AfterRetrace(u32 count) {
    if (gSystem.mShowState == kCRSent) {
        gSystem.mShowState = kCRNothing;
        gSystem.mMessageShown = 0;
    }
    GxFifoWork();
    if (gSystem.mAfterRetrace != NULL) {
        gSystem.mAfterRetrace(count);
    }
    OSSignalSemaphore(&gSystem.mRetraces);
    WatchChip();
}

void fn_8004C2F0(s32 frames) {
    s32 i;

    if (!gSystem.mUntimed) {
        FrameBarsRetraceBegin();
    }
    for (i = 0; i < frames; i++) {
        OSWaitSemaphore(&gSystem.mRetraces);
    }
    if (!gSystem.mUntimed) {
        FrameBarsRetraceEnd();
    }
    gSystem.mUntimed = 0;
}

void fn_8004C388(void) {
    OSInitSemaphore(&gSystem.mRetraces, 0);
}

VIRetraceCallback fn_8004C3B8(VIRetraceCallback callback) {
    VIRetraceCallback before = gSystem.mBeforeRetrace;

    gSystem.mBeforeRetrace = callback;
    return before;
}

u8* fn_8004C3D0(void) {
    s32 i;

    for (i = 0; i < kCRQuarters; i++) {
        if (gSystem.mTaken[1][i] == 1) {
            return NULL;
        }
    }
    gSystem.mCopies++;
    if (gSystem.mDrawn == gSystem.mBuffers[2]) {
        return gSystem.mBuffers[1];
    }
    return gSystem.mBuffers[0];
}

u8* fn_8004C45C(s32 quarter) {
    u32 offset = quarter * (gSystem.mCopyBytes / 4);

    if (quarter == kCRAllQuarters) {
        offset = 0;
    }
    return gSystem.mBuffers[1] + offset;
}

u8* fn_8004C490(s32 quarter, u8 mipmap, u8 clear) {
    u8* to = fn_8004C45C(quarter);

    GXSetTexCopySrc(0, 0, gSystem.mMode->mWidth, gSystem.mMode->mHeight);
    GXSetTexCopyDst(gSystem.mMode->mWidth >> 1, gSystem.mMode->mHeight >> 1, 4, mipmap);
    GXCopyTex(to, clear);
    GXPixModeSync();
    return to;
}

s32 SetBlack(s32 black) {
    s32 before = sBlack;

    VISetBlack(black);
    sBlack = black;
    return before;
}

void ChangePixelFormat(void) {
    if (sPixelFormat != gSystem.mPixelFormat) {
        gSystem.mPixelFormat = sPixelFormat;
        GXSetPixelFmt(gSystem.mPixelFormat, 0);
    }
}

u32 fn_8004C5CC(void) {
    return gSystem.mPixelFormat;
}

void BreakpointReached(void) {
    gSystem.mChip++;
}

s32 fn_8004C5F4(void) {
    return 1 - OSGetSemaphoreCount(&gSystem.mPlaces);
}

void FrameIsDone(void) {
    s32 done = gSystem.mFrameDone;

    if (gSystem.mFrames[done].mShow) {
        gSystem.mNext = gSystem.mFrames[done].mPixels;
        gSystem.mShowState = kCRReady;
        FrameBarsReady();
    } else {
        gSystem.mFramesShown++;
    }
    if (gSystem.mFrames[done].mStarted != -1 && !gSystem.mFrames[done].mUntimed) {
        FrameBarsDrawEnd();
    }
    gSystem.mFrames[done].mStarted = -1;
    gSystem.mFrames[done].mEnd = NULL;
    NextFrame((volatile u32*)&gSystem.mFrameDone);
}

u8* fn_8004C6F0(void) {
    return gSystem.mDrawn;
}

void DrawIsDone(void) {
    s32 waited = gSystem.mFrames[gSystem.mFrameDone].mWaited;

    FrameIsDone();
    gSystem.mChip = kCRChipWaits;
    if (gSystem.mShowState == kCRNothing) {
        StartFrame();
    }
    if (waited) {
        OSSignalSemaphore(&gSystem.mPlaces);
        gSystem.mStuckFrames = 0;
    }
}

void fn_8004C788(void) {
    while (fn_8004C5F4() > 0) {
        if (gSystem.mShowState != kCRNothing) {
            VIWaitForRetrace();
        }
    }
}

void WaitForFrames(void) {
    while (fn_8004C5F4() > 0) {
        if (gSystem.mShowState != kCRNothing) {
            VIWaitForRetrace();
        }
    }
}

void fn_8004C820(void) {
    gSystem.mPhase = 1;
}

/* The drawing is over: copies the picture out for the television. */
void fn_8004C830(s32 copy, u8 clear) {
    if (fn_8004DCDC()) {
        clear = 0;
    } else if (gSystem.mFlags & kCROffsetChanged) {
        gSystem.mFlags &= ~kCROffsetChanged;
        clear = 1;
    }
    FrameBarsDraw();
    GXSetZMode(1, 3, 1);
    GXSetColorUpdate(1);
    GXSetAlphaUpdate(0);
    if (copy) {
        fn_8004B784(kCRAllQuarters, -1);
        GXCopyDisp(gSystem.mDrawn, clear);
    }
    gSystem.mPhase = 2;
}

u8* fn_8004C8F0(void) {
    u8* to = gSystem.mBuffers[1];

    WaitForFrames();
    DCInvalidateRange(gSystem.mShown, gSystem.mBufferBytes);
    XfbToTexture(gSystem.mShown, (u16*)to);
    DCFlushRange(to, gSystem.mCopyBytes);
    return to;
}

/* The buffer for the television may have more lines than the picture. */
u8* fn_8004C964(s32 height) {
    s32 lines;
    u32 lineBytes;
    u8* to;
    u8* from;
    u8* at;
    s32 y;
    s32 top;

    lines = gSystem.mMode->mHeight;
    lineBytes = gSystem.mMode->mWidth * 2;
    to = gSystem.mBuffers[1];
    at = to;
    WaitForFrames();
    from = gSystem.mShown;
    DCInvalidateRange(from, gSystem.mBufferBytes);
    top = (lines - height) >> 1;
    for (y = top; y < height + top; y++) {
        memcpy(at, from + lineBytes * (y * gSystem.mMode->mCopiedHeight / gSystem.mMode->mHeight), lineBytes);
        at += lineBytes;
    }
    return to;
}

void* fn_8004CA18(void) {
    return gSystem.mShown;
}

#define CLAMP(x) ((x) < 0 ? 0 : (x) > 255 ? 255 : (x))

/* yuv: brightness from 16, blue and red from 128 */
void YuvToRgb(const u8* yuv, u8* r, u8* g, u8* b) {
    s32 value;

    value = ((yuv[0] - 16) * 1164 + (yuv[2] - 128) * 1596 + 500) / 1000;
    *r = CLAMP(value);
    value = ((yuv[0] - 16) * 1164 - (yuv[2] - 128) * 813 - (yuv[1] - 128) * 391 + 500) / 1000;
    *g = CLAMP(value);
    value = ((yuv[0] - 16) * 1164 + (yuv[1] - 128) * 2018 + 500) / 1000;
    *b = CLAMP(value);
}

#define RGB565(r, g, b) ((r & 0xF8) << 8 | (g & 0xFC) << 3 | (b & 0xF8) >> 3)

/* Two dots share their colors: Y0 U Y1 V. The second gets the middle of its own and the next pair's. A texture lies in tiles of
   4 x 4 dots. */
void XfbToTexture(u8* from, u16* to) {
    s32 x, y;
    s32 width, height, black;
    u8* line;
    u16* dot;
    u8* at;
    u8 yuv[3];
    u8 r, g, b;
    u16 color;

    black = gSystem.mMessageShown;
    width = gSystem.mMode->mWidth;
    height = gSystem.mMode->mHeight;

    for (y = 0; y < height; y++) {
        line = (u8*)to + (y >> 2) * (width >> 2) * 32;
        at = from + width * 2 * (y * gSystem.mMode->mCopiedHeight / gSystem.mMode->mHeight);

        for (x = 0; x < width; x += 2) {
            dot = (u16*)((line + (x >> 2) * 32) + ((y & 3) * 8 + (x & 3) * 2));
            yuv[0] = at[x * 2 + 0];
            yuv[1] = at[x * 2 + 1];
            yuv[2] = at[x * 2 + 3];
            if (black) {
                color = 0;
            } else {
                YuvToRgb(yuv, &r, &g, &b);
                color = RGB565(r, g, b);
            }
            dot[0] = color;
            yuv[0] = at[x * 2 + 2];
            if (x != width - 2) {
                yuv[1] = (at[x * 2 + 1] + at[x * 2 + 5]) / 2;
                yuv[2] = (at[x * 2 + 3] + at[x * 2 + 7]) / 2;
            } else {
                yuv[1] = at[x * 2 + 1];
                yuv[2] = at[x * 2 + 3];
            }
            if (black) {
                color = 0;
            } else {
                YuvToRgb(yuv, &r, &g, &b);
                color = RGB565(r, g, b);
            }
            dot[1] = color;
        }
    }
}

/* The same with 32 bits for a dot; a tile has alpha and red first, then green and blue. */
void fn_8004CD08(u8* pixels, void* to) {
    s32 x, y;
    u8* at = pixels;
    s32 width = gSystem.mMode->mWidth;
    s32 height = gSystem.mMode->mHeight;
    s32 tileLine = (width >> 2) * 64;
    u8* dot;
    u8* red;
    u8* green;
    u8* blue;
    u8 yuv[3];

    for (y = 0; y < height; y++) {
        for (x = 0; x < width; x += 2) {
dot = (u8*)to + ((y >> 2) * tileLine + (x >> 2) * 64) + (y & 3) * 8 + (x & 3) * 2;
            red = dot + 1;
            green = dot + 32;
            blue = green + 1;
            yuv[0] = at[0];
            yuv[1] = at[1];
            yuv[2] = at[3];
            YuvToRgb(yuv, red, green, blue);
            dot[0] = 255;
            yuv[0] = at[2];
            if (x != width - 2) {
                yuv[1] = (at[1] + at[5]) >> 1;
                yuv[2] = (at[3] + at[7]) >> 1;
            } else {
                yuv[1] = at[1];
                yuv[2] = at[3];
            }
            YuvToRgb(yuv, red + 2, green + 2, blue + 2);
            dot[2] = 255;
            at += 4;
        }
    }
    DCFlushRange(to, width * height * 4);
}

/* Unpacks what was packed by giving the bytes that a block doesn't use to its most frequent pairs. A block: the pairs, each byte that
   stands for itself left out; the length; the packed bytes. Returns how many it wrote. */
s32 fn_8004CE60(const u8* from, u32 size, u8* to) {
    u8 left[256];
    u8 right[256];
    u8 waiting[32];
    u8* at = to;
    u32 read = 0;
    s32 written = 0;
    s32 count, i, waits, code, bytes;

    while (read < size) {
        count = *from++;
        read++;
        for (i = 0; i < 256; i++) {
            left[i] = i;
        }
        code = 0;
        for (;;) {
            if (count > 127) {
code = count + code;
                code -= 127;
                count = 0;
            }
            if (code == 256) {
                break;
            }
            for (i = 0; i <= count; i++) {
                left[code] = *from++;
                read++;
                if (code != left[code]) {
                    right[code] = *from++;
                    read++;
                }
                code++;
            }
            if (code == 256) {
                break;
            }
            count = *from++;
            read++;
        }
        bytes = from[0] << 8 & 0xFF00;
        bytes += from[1];
        from += 2;
        read += 2;
        waits = 0;
        for (;;) {
            if (waits != 0) {
                code = waiting[--waits];
            } else {
                if (bytes-- == 0) {
                    break;
                }
                code = *from++;
                read++;
            }
            if (code == left[code]) {
                *at++ = code;
                written++;
            } else {
                waiting[waits++] = right[code];
                waiting[waits++] = left[code];
            }
        }
    }
    DCFlushRange(to, written);
    return written;
}

u32 fn_8004D070(void) {
    return gSystem.mMode->mWidth;
}

u32 fn_8004D084(void) {
    return gSystem.mMode->mCopiedHeight;
}

enum { kMessageWidth = 512, kMessageHeight = 64 };
enum { kBlackDot = 0x1080, kGrayDot = 0x2880 };             /* brightness, and a color of none */

/* Clears the television's picture and draws a frame for the message in the middle. */
void fn_8004D098(void) {
    u16 x, y;
    u16* at;
    s32 left;
    s32 top = (gSystem.mMode->mCopiedHeight - kMessageHeight) >> 1;
    u8* shown = gSystem.mShown;
    s32 black = gSystem.mBlack;

    left = (gSystem.mMode->mWidth - kMessageWidth) >> 1;
    if (black != 0) {
        at = (u16*)shown;
        for (y = 0; y < gSystem.mMode->mCopiedHeight; y++) {
            if (y < top || y > top + kMessageHeight) {
                for (x = 0; x < gSystem.mMode->mWidth; x++) {
                    at[x] = kBlackDot;
                }
            }
            at += gSystem.mMode->mWidth;
        }
    }
    at = (u16*)(shown + top * (gSystem.mMode->mWidth / 2u) * 4 + left / 2 * 4);
    for (y = 0; y < kMessageHeight; y++) {
        for (x = 0; x < kMessageWidth; x++) {
            if (x == 0 || y == 0 || x == kMessageWidth - 1 || y == kMessageHeight - 1) {
                at[x] = kGrayDot;
            } else {
                at[x] = kBlackDot;
            }
        }
        at += gSystem.mMode->mWidth;
    }
    VISetBlack(0);
    VIFlush();
}

/* What a dot at one of the eight places around this one adds. Outside of the picture the dots of its edge go on. */
#define INTO(value, size) ((value) < 0 ? 0 : (value) > (size) - 1 ? (size) - 1 : (value))
#define GLOW(x, y)                                                                              \
    column = INTO(x, width);                                                                    \
    if (1 << (column & 7) & message[(column >> 3) + INTO(y, height) * lineBytes]) light += kGlow

enum { kGlow = 20, kBright = 150 };

/* Draws the message, with a soft edge around its dots. */
void fn_8004D21C(s32 width, s32 height) {
    s32 dot;
    u16 x;
    u8* message;
    s32 light, lineBytes;
    s32 row, under, lowest;
    u16* at;
    u16 y;
    u8* shown;
    s32 side, column;

    message = gSystem.mMessage;
    shown = gSystem.mShown;
    lineBytes = width >> 3;
    at = (u16*)(shown + ((gSystem.mMode->mCopiedHeight - height) >> 1) * (gSystem.mMode->mWidth / 2u) * 4 +
                ((gSystem.mMode->mWidth - width) >> 1) / 2 * 4);
    for (y = 0; y < height; y++) {
        row = height - y;                                   /* the lowest line is the first */
        under = row - 1;
        lowest = row - 2;
        for (x = 0; x < width; x++) {
            dot = x;
            light = 0;
            GLOW(dot, row);
            GLOW(dot, lowest);
            side = dot + 1;
            GLOW(side, row);
            GLOW(side, under);
            GLOW(side, lowest);
            side = dot - 1;
            GLOW(side, row);
            GLOW(side, under);
            GLOW(side, lowest);
            if (1 << (dot & 7) & message[under * lineBytes + (dot >> 3)]) {
                light = kBright;
            }
            if (light > kBright) {
                light = kBright;
            }
            at[x] = light << 8 | 0x80;
        }
        at += gSystem.mMode->mWidth;
    }
    DCStoreRange(shown, gSystem.mBufferBytes);
}
