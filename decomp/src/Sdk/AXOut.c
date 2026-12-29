#include "Sdk/AI.h"
#include "Sdk/AX.h"
#include "Sdk/DSP.h"
#include "Sdk/OS.h"

/* The frames: every 5 ms the output buffer that was filled is played, and the sound processor gets the list for the next one. */
enum { kFrameBytes = kAxSamples * 2 * sizeof(s16) };
enum { kNewList = 0xBABE0180 };             /* mail: the list's address follows. 0x180 is its length in words */

enum { kDspWorks, kDspWaits, kFrameLate };  /* sState */

extern u16 gAxDspCode[];                    /* 801E36C0  the sound processor's program */
extern u16 gAxDspCodeLength;                /* 8027DED8 */

static s16 sOutput[3][kAxSamples * 2];
static s32 sSurround[kAxSamples];
static u8 sDspData[0x4000];                 /* the sound processor keeps its own memory here while another task runs */
static DSPTask sTask;
static AXProfile sProfile;
static volatile u32 sDspFrame;                      /* the buffer that is filled */
static volatile u32 sAiFrame;                       /* and the one that plays next, if there are three */
static volatile u32 sState;
static volatile s64 sLateTime;
static AXCallback sCallback;
static volatile s32 sDspStarted;
static volatile s32 sDspDone;
static volatile u32 lbl_8027E34C;                   /* only cleared */
static OSThreadQueue sDoneQueue;
static u32 sMode;

void AXOutNewFrame(u32 lost) {
    u32 list;
    u8* to;
    u8* from;
    s32 i;
    sProfile.mStart = OSGetTime();
    AXPrintVoices(lost);
    AXPrintDepop();
    list = AXGetCommandList();
    DSPSendMailToDSP(kNewList);
    while (DSPCheckMailToDSP() != 0) {}
    DSPSendMailToDSP(list);
    while (DSPCheckMailToDSP() != 0) {}
    AXCallStopped();
    sProfile.mAuxStart = OSGetTime();
    AXProcessAux();
    sProfile.mAuxEnd = OSGetTime();
    sProfile.mCallbackStart = OSGetTime();
    if (sCallback != NULL) sCallback();
    sProfile.mCallbackEnd = OSGetTime();
    AXBuildCommandList((u32)sSurround, (u32)sOutput[sDspFrame]);
    sDspFrame++;
    if (sMode == 1) {
        sDspFrame %= 3;
    } else {
        sDspFrame &= 1;
        AIInitDMA((u32)sOutput[sDspFrame], kFrameBytes);
    }
    sProfile.mEnd = OSGetTime();
    sProfile.mVoices = AXGetVoiceCount();
    to = (u8*)AXGetProfile();
    if (to != NULL) {
        from = (u8*)&sProfile;
        for (i = sizeof(AXProfile); i != 0; i--) *to++ = *from++;
    }
}

static void AXOutAiCallback(void) {
    if (sState == kDspWorks) sLateTime = OSGetTime();
    if (sState == kDspWaits) {
        sState = kDspWorks;
        AXOutNewFrame(0);
    } else {
        sState = kFrameLate;
        DSPAssertTask(&sTask);
    }
    if (sMode == 1) {
        AIInitDMA((u32)sOutput[sAiFrame], kFrameBytes);
        sAiFrame++;
        sAiFrame %= 3;
    }
}

static void AXOutInitCallback(DSPTask* task) { sDspStarted = 1; }

static void AXOutResumeCallback(DSPTask* task) {
    if (sState == kFrameLate) {
        sState = kDspWorks;
        AXOutNewFrame((u32)(OSGetTime() - sLateTime) / 4);
    } else {
        sState = kDspWaits;
    }
}

static void AXOutDoneCallback(DSPTask* task) {
    sDspDone = 1;
    OSWakeupThread(&sDoneQueue);
}

static void InitDsp(void) {
    sTask.mCode = (u32)gAxDspCode;
    sTask.mCodeLength = gAxDspCodeLength;
    sTask.mCodeAddress = 0;
    sTask.mData = (u32)sDspData;
    sTask.mDataLength = 0x2000;
    sTask.mDataAddress = 0;
    sTask.mInitVector = 0x10;
    sTask.mResumeVector = 0x30;
    sTask.mOnInit = AXOutInitCallback;
    sTask.mOnResume = AXOutResumeCallback;
    sTask.mOnDone = AXOutDoneCallback;
    sTask.mOnRequest = NULL;
    sTask.mPriority = 0;
    sDspStarted = 0;
    sDspDone = 0;
    OSInitThreadQueue(&sDoneQueue);
    if (!DSPCheckInit()) DSPInit();
    DSPAddTask(&sTask);
    while (!sDspStarted) {}
}

void AXOutInit(u32 mode) {
    s32 i;
    u32* at;
    sDspFrame = 0;
    sAiFrame = 0;
    sMode = mode;
    lbl_8027E34C = 0;
    at = (u32*)sOutput;
    for (i = 0; i < 3 * kAxSamples; i++) at[i] = 0;
    DCFlushRange(sOutput, sizeof(sOutput));
    for (i = 0; i < kAxSamples; i++) sSurround[i] = 0;
    DCFlushRange(sSurround, sizeof(sSurround));
    InitDsp();
    AIRegisterDMACallback(AXOutAiCallback);
    if (sMode == 1) {
        AXBuildCommandList((u32)sSurround, (u32)sOutput[2]);
    } else {
        AXBuildCommandList((u32)sSurround, (u32)sOutput[1]);
    }
    sState = kDspWaits;
    sCallback = NULL;
    if (sMode == 1) {
        AIInitDMA((u32)sOutput[sAiFrame], kFrameBytes);
        sAiFrame++;
        sAiFrame &= 1;
    } else {
        AIInitDMA((u32)sOutput[sDspFrame], kFrameBytes);
    }
    AIStartDMA();
}

AXCallback AXRegisterCallback(AXCallback callback) {
    AXCallback old;
    s32 enabled;
    old = sCallback;
    enabled = OSDisableInterrupts();
    sCallback = callback;
    OSRestoreInterrupts(enabled);
    return old;
}
