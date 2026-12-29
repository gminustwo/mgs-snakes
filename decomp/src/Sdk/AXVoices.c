#include "Runtime/Convert.h"
#include "Sdk/AX.h"
#include "Sdk/Hardware.h"
#include "Sdk/OS.h"

/* The voices, and the blocks that the sound processor reads. Between them only what changed is copied. */

/* How long the sound processor takes for a voice, in its own cycles. By mRatioHigh, by the lowest 4 bits of mMixerControl, and by the
   next 5 and the 5 after those */
static u32 sSrcCycles[5] = {3576, 3960, 5304, 6648, 6648};
static u32 sMainCycles[16] = {0, 760, 760, 1470, 760, 1520, 1520, 2230, 0, 1265, 1265, 2470, 1265, 2530, 2530, 3735};
static u32 sAuxCycles[32] = {
    0,   760,  760,  1470, 0, 1265, 1265, 2470, 760,  1520, 1520, 2230, 760,  2025, 2025, 3230,
    0,   760,  760,  1470, 0, 1265, 1265, 2470, 1265, 2025, 2025, 2735, 1265, 2530, 2530, 3735
};
enum { kVoiceCycles = 140, kLowPassCycles = 555 };
enum { kFrameCycles = 43536 };          /* of everything but the voices (a guess) */

static AXParams sParams[kAxVoices];
static u32 sDelays[kAxVoices][16];
static u32 sUpdates[kAxVoices][64];
static AXVoice sVoices[kAxVoices];
static u32 sMostCycles;
static u32 sCycles;
static u32 sCount;

#define COPY32(to, from) *(u32*)&(to) = *(u32*)&(from)

#define COPY_2(n) a[n] = b[n]; a[n + 1] = b[n + 1];
#define COPY_10(n) COPY_2(n) COPY_2(n + 2) COPY_2(n + 4) COPY_2(n + 6) COPY_2(n + 8)

u32 AXGetVoiceCount(void) { return sCount; }

static void SyncVoice(AXVoice* voice) {
    AXParams* to;
    AXParams* from;
    u32 sync;
    sCount++;
    from = &voice->mParams;
    to = &sParams[voice->mIndex];
    sync = voice->mSync;
    if (sync == 0) {
        from->mState = to->mState;
        from->mVolume.mVolume = to->mVolume.mVolume;
        from->mAddress.mCurrentHigh = to->mAddress.mCurrentHigh;
        from->mAddress.mCurrentLow = to->mAddress.mCurrentLow;
        return;
    }
    if (sync & kAxSyncAll) {
        u32* a = (u32*)to;
        u32* b = (u32*)from;
        u32 count;
        COPY_10(0) COPY_10(10) COPY_10(20) COPY_10(30) COPY_10(40) COPY_2(50)      /* all but what isn't known */
        if (voice->mUpdateWords != 0) {
            /* the wrong way round: what the game wrote is lost */
            a = voice->mUpdates;
            b = sUpdates[voice->mIndex];
            for (count = voice->mUpdateWords; count != 0; count--) *a++ = *b++;
        }
        return;
    }
    if (sync & kAxSyncSrcSelect) {
        to->mSrcSelect = from->mSrcSelect;
        to->mSrcFilter = from->mSrcFilter;
    }
    if (sync & kAxSyncMixerControl) to->mMixerControl = from->mMixerControl;
    if (sync & kAxSyncState) {
        to->mState = from->mState;
    } else {
        from->mState = to->mState;
    }
    if (sync & kAxSyncType) to->mType = from->mType;
    if (sync & kAxSyncMix) {
        u16* a = (u16*)&to->mMix;
        u16* b = (u16*)&from->mMix;
        COPY_10(0) COPY_2(10) COPY_2(12) COPY_2(14) COPY_2(16)
    }
    if (sync & kAxSyncDelayGoal) {
        to->mDelay.mGoalLeft = from->mDelay.mGoalLeft;
        to->mDelay.mGoalRight = from->mDelay.mGoalRight;
    } else if (sync & kAxSyncDelay) {
        u32* at;
        s32 i;
        to->mDelay.mOn = from->mDelay.mOn;
        to->mDelay.mBufferHigh = from->mDelay.mBufferHigh;
        to->mDelay.mBufferLow = from->mDelay.mBufferLow;
        to->mDelay.mLeft = from->mDelay.mLeft;
        to->mDelay.mRight = from->mDelay.mRight;
        to->mDelay.mGoalLeft = from->mDelay.mGoalLeft;
        to->mDelay.mGoalRight = from->mDelay.mGoalRight;
        at = voice->mDelayBuffer;
        for (i = 0; i < 16; i++) *at++ = 0;
    }
    if (sync & kAxSyncUpdates) {
        to->mUpdates.mCount[0] = from->mUpdates.mCount[0];
        to->mUpdates.mCount[1] = from->mUpdates.mCount[1];
        to->mUpdates.mCount[2] = from->mUpdates.mCount[2];
        to->mUpdates.mCount[3] = from->mUpdates.mCount[3];
        to->mUpdates.mCount[4] = from->mUpdates.mCount[4];
        if (voice->mUpdateWords != 0) {
            u32* a = sUpdates[voice->mIndex];
            u32* b = voice->mUpdates;
            u32 count;
            for (count = voice->mUpdateWords; count != 0; count--) *a++ = *b++;
        }
    }
    if (sync & kAxSyncDepop) {
        u16* a = (u16*)&to->mDepop;
        u16* b = (u16*)&from->mDepop;
        COPY_2(0) COPY_2(2) COPY_2(4) COPY_2(6)
        a[8] = b[8];
    }
    if (sync & kAxSyncVolumeStep) {
        from->mVolume.mVolume = to->mVolume.mVolume;
        to->mVolume.mStep = from->mVolume.mStep;
    } else if (sync & kAxSyncVolume) {
        to->mVolume.mVolume = from->mVolume.mVolume;
        to->mVolume.mStep = from->mVolume.mStep;
    }
    if (sync & kAxSyncFilter) {
        to->mFilterCount = from->mFilterCount;
        to->mFilterHigh = from->mFilterHigh;
        to->mFilterLow = from->mFilterLow;
    }
    if (sync & (kAxSyncLoops | kAxSyncLoopAddress | kAxSyncEndAddress | kAxSyncCurrentAddress)) {
        if (sync & kAxSyncLoops) to->mAddress.mLoops = from->mAddress.mLoops;
        if (sync & kAxSyncLoopAddress) COPY32(to->mAddress.mLoopHigh, from->mAddress.mLoopHigh);
        if (sync & kAxSyncEndAddress) COPY32(to->mAddress.mEndHigh, from->mAddress.mEndHigh);
        if (sync & kAxSyncCurrentAddress) {
            COPY32(to->mAddress.mCurrentHigh, from->mAddress.mCurrentHigh);
        } else {
            COPY32(from->mAddress.mCurrentHigh, to->mAddress.mCurrentHigh);
        }
    } else if (sync & kAxSyncAddress) {
        COPY32(to->mAddress.mLoops, from->mAddress.mLoops);
        COPY32(to->mAddress.mLoopHigh, from->mAddress.mLoopHigh);
        COPY32(to->mAddress.mEndHigh, from->mAddress.mEndHigh);
        COPY32(to->mAddress.mCurrentHigh, from->mAddress.mCurrentHigh);
    } else {
        from->mAddress.mCurrentHigh = to->mAddress.mCurrentHigh;
        from->mAddress.mCurrentLow = to->mAddress.mCurrentLow;
    }
    if (sync & kAxSyncAdpcm) {
        u32* a = (u32*)&to->mAdpcm;
        u32* b = (u32*)&from->mAdpcm;
        COPY_10(0)
    }
    if (sync & kAxSyncSrcRatio) {
        to->mSrc.mRatioHigh = from->mSrc.mRatioHigh;
        to->mSrc.mRatioLow = from->mSrc.mRatioLow;
    } else if (sync & kAxSyncSrc) {
        to->mSrc.mRatioHigh = from->mSrc.mRatioHigh;
        to->mSrc.mRatioLow = from->mSrc.mRatioLow;
        to->mSrc.mFraction = from->mSrc.mFraction;
        to->mSrc.mLast[0] = from->mSrc.mLast[0];
        to->mSrc.mLast[1] = from->mSrc.mLast[1];
        to->mSrc.mLast[2] = from->mSrc.mLast[2];
        to->mSrc.mLast[3] = from->mSrc.mLast[3];
    }
    if (sync & kAxSyncAdpcmLoop) {
        to->mAdpcmLoop.mPredictor = from->mAdpcmLoop.mPredictor;
        to->mAdpcmLoop.mLast1 = from->mAdpcmLoop.mLast1;
        to->mAdpcmLoop.mLast2 = from->mAdpcmLoop.mLast2;
    }
    if (sync & kAxSyncLowPassFactors) {
        to->mLowPass.mA0 = from->mLowPass.mA0;
        to->mLowPass.mB0 = from->mLowPass.mB0;
    } else if (sync & kAxSyncLowPass) {
        to->mLowPass.mOn = from->mLowPass.mOn;
        to->mLowPass.mLast = from->mLowPass.mLast;
        to->mLowPass.mA0 = from->mLowPass.mA0;
        to->mLowPass.mB0 = from->mLowPass.mB0;
    }
}

/* There is no time left for it in this frame. */
static inline void StopVoice(AXVoice* voice) {
    AXParams* params = &sParams[voice->mIndex];
    if (params->mState == kAxPlay) AXAddDepop(params);
    params->mState = params->mUpdates.mCount[0] = params->mUpdates.mCount[1] = params->mUpdates.mCount[2] =
        params->mUpdates.mCount[3] = params->mUpdates.mCount[4] = 0;
    voice->mParams.mState = kAxStop;
    AXPushStopped(voice);
}
void AXPrintVoices(u32 lost) {
    u32 cycles;
    u32 priority;
    AXVoice* voice;
    u32 control;
    sCount = 0;
    DCInvalidateRange(sParams, sizeof(sParams));
    DCInvalidateRange(sDelays, sizeof(sDelays));
    cycles = AXGetCommandCycles() + kFrameCycles + lost;
    for (priority = kAxPriorities - 1; priority != 0; priority--) {
        for (voice = AXGetStackHead(priority); voice != NULL; voice = voice->mNext) {
            if (voice->mDepop != 0) AXAddDepop(&sParams[voice->mIndex]);
            if (voice->mParams.mState == kAxPlay || voice->mUpdateWords != 0) {
                if (voice->mParams.mSrcSelect != 2) cycles += sSrcCycles[voice->mParams.mSrc.mRatioHigh];
                if (voice->mParams.mLowPass.mOn != 0) cycles += kLowPassCycles;
                control = voice->mParams.mMixerControl;
                cycles += sMainCycles[control & 0xF] + sAuxCycles[control >> 4 & 0x1F] + sAuxCycles[control >> 9 & 0x1F] + kVoiceCycles;
                if (sMostCycles > cycles) {
                    SyncVoice(voice);
                } else {
                    StopVoice(voice);
                }
            } else {
                SyncVoice(voice);
            }
            voice->mSync = 0;
            voice->mDepop = 0;
            voice->mUpdateWords = 0;
            voice->x24_ = 0;
            voice->mUpdateWrite = voice->mUpdates;
        }
    }
    sCycles = cycles;
    for (voice = AXGetStackHead(0); voice != NULL; voice = voice->mNext) {
        if (voice->mDepop != 0) AXAddDepop(&sParams[voice->mIndex]);
        voice->mDepop = 0;
        sParams[voice->mIndex].mUpdates.mCount[4] = 0;
        sParams[voice->mIndex].mUpdates.mCount[3] = 0;
        sParams[voice->mIndex].mUpdates.mCount[2] = 0;
        sParams[voice->mIndex].mUpdates.mCount[1] = 0;
        sParams[voice->mIndex].mUpdates.mCount[0] = 0;
        sParams[voice->mIndex].mState = kAxStop;
    }
    DCFlushRange(sParams, sizeof(sParams));
    DCFlushRange(sDelays, sizeof(sDelays));
    DCFlushRange(sUpdates, sizeof(sUpdates));
}

u32 AXGetVoiceParams(void) { return (u32)sParams; }

void AXClearVoice(AXVoice* voice) {
    voice->mParams.mState = kAxStop;
    voice->mParams.mDelay.mOn = 0;
    voice->mSync = kAxSyncState | kAxSyncDelay | kAxSyncUpdates;
    voice->mUpdateWords = 0;
    voice->x24_ = 0;
    voice->mUpdateWrite = voice->mUpdates;
    voice->mParams.mUpdates.mCount[0] = voice->mParams.mUpdates.mCount[1] = voice->mParams.mUpdates.mCount[2] =
        voice->mParams.mUpdates.mCount[3] = voice->mParams.mUpdates.mCount[4] = 0;
    voice->mParams.mLowPass.mOn = 0;
}

void AXInitVoices(void) {
    u32 i;
    u32* at;
    AXParams* params;
    u32* delay;
    u32* updates;
    AXVoice* voice;
    sMostCycles = gBusClock / 400;
    sCycles = 0;
    at = (u32*)sParams;
    for (i = sizeof(sParams) / 4; i != 0; i--) *at++ = 0;
    at = (u32*)sDelays;
    for (i = sizeof(sDelays) / 4; i != 0; i--) *at++ = 0;
    at = (u32*)sVoices;
    for (i = sizeof(sVoices) / 4; i != 0; i--) *at++ = 0;
    for (i = 0; i < kAxVoices; i++) {
        params = &sParams[i];
        delay = sDelays[i];
        updates = sUpdates[i];
        voice = &sVoices[i];
        voice->mIndex = i;
        voice->mUpdateWrite = voice->mUpdates;
        voice->mDelayBuffer = delay;
        AXClearVoice(voice);
        if (i == kAxVoices - 1) {
            voice->mParams.mNextHigh = voice->mParams.mNextLow = params->mNextHigh = params->mNextLow = 0;
        } else {
            voice->mParams.mNextHigh = (u16)((u32)(params + 1) >> 16);
            voice->mParams.mNextLow = (u16)(u32)(params + 1);
            params->mNextHigh = (u16)((u32)(params + 1) >> 16);
            params->mNextLow = (u16)(u32)(params + 1);
        }
        voice->mParams.mSelfHigh = (u16)((u32)params >> 16);
        voice->mParams.mSelfLow = (u16)(u32)params;
        params->mSelfHigh = (u16)((u32)params >> 16);
        params->mSelfLow = (u16)(u32)params;
        voice->mParams.mDelay.mBufferHigh = (u16)((u32)delay >> 16);
        voice->mParams.mDelay.mBufferLow = (u16)(u32)delay;
        params->mDelay.mBufferHigh = (u16)((u32)delay >> 16);
        params->mDelay.mBufferLow = (u16)(u32)delay;
        voice->mParams.mUpdates.mDataHigh = (u16)((u32)updates >> 16);
        voice->mParams.mUpdates.mDataLow = (u16)(u32)updates;
        params->mUpdates.mDataHigh = (u16)((u32)updates >> 16);
        params->mUpdates.mDataLow = (u16)(u32)updates;
        voice->mPriority = 1;
        AXPushFree(voice);
    }
    DCFlushRange(sParams, sizeof(sParams));
}

void AXSetVoiceSrcType(AXVoice* voice, u32 type) {
    s32 enabled = OSDisableInterrupts();
    AXParams* params = &voice->mParams;
    switch ((s32)type) {
    case 0:
        params->mSrcSelect = 2;
        break;
    case 1:
        params->mSrcSelect = 1;
        break;
    case 2:
        params->mSrcSelect = 0;
        params->mSrcFilter = 0;
        break;
    case 3:
        params->mSrcSelect = 0;
        params->mSrcFilter = 1;
        break;
    case 4:
        params->mSrcSelect = 0;
        params->mSrcFilter = 2;
        break;
    }
    voice->mSync |= kAxSyncSrcSelect;
    OSRestoreInterrupts(enabled);
}

void AXSetVoiceState(AXVoice* voice, u16 state) {
    s32 enabled = OSDisableInterrupts();
    voice->mParams.mState = state;
    voice->mSync |= kAxSyncState;
    if (state == kAxStop) voice->mDepop = 1;
    OSRestoreInterrupts(enabled);
}

void AXSetVoiceType(AXVoice* voice, u16 type) {
    s32 enabled = OSDisableInterrupts();
    voice->mParams.mType = type;
    voice->mSync |= kAxSyncType;
    OSRestoreInterrupts(enabled);
}

void AXSetVoiceDelayOn(AXVoice* voice) {
    s32 enabled = OSDisableInterrupts();
    voice->mParams.mDelay.mOn = 1;
    voice->mParams.mDelay.mLeft = voice->mParams.mDelay.mRight = voice->mParams.mDelay.mGoalLeft = voice->mParams.mDelay.mGoalRight = 0;
    voice->mSync &= ~kAxSyncDelayGoal;
    voice->mSync |= kAxSyncDelay;
    OSRestoreInterrupts(enabled);
}

void AXSetVoiceDelayGoal(AXVoice* voice, u16 left, u16 right) {
    s32 enabled = OSDisableInterrupts();
    voice->mParams.mDelay.mGoalLeft = left;
    voice->mParams.mDelay.mGoalRight = right;
    voice->mSync |= kAxSyncDelayGoal;
    OSRestoreInterrupts(enabled);
}

void AXSetVoiceAddress(AXVoice* voice, AXAddress* address) {
    u32* to = (u32*)&voice->mParams.mAddress;
    u32* from = (u32*)address;
    s32 enabled = OSDisableInterrupts();
    to[0] = from[0];
    to[1] = from[1];
    to[2] = from[2];
    to[3] = from[3];
    /* the other formats are decoded as ADPCM as well, with no prediction: AXParams::mAdpcm */
    switch (address->mFormat) {
    case kAxAdpcm:
        break;
    case kAxPcm16:
        to[4] = 0;
        to[5] = 0;
        to[6] = 0;
        to[7] = 0;
        to[8] = 0;
        to[9] = 0;
        to[10] = 0;
        to[11] = 0;
        to[12] = 0x8000000;
        to[13] = 0;
        break;
    case kAxPcm8:
        to[4] = 0;
        to[5] = 0;
        to[6] = 0;
        to[7] = 0;
        to[8] = 0;
        to[9] = 0;
        to[10] = 0;
        to[11] = 0;
        to[12] = 0x1000000;
        to[13] = 0;
        break;
    }
    voice->mSync &= ~(kAxSyncLoops | kAxSyncLoopAddress | kAxSyncEndAddress | kAxSyncCurrentAddress);
    voice->mSync |= kAxSyncAddress | kAxSyncAdpcm;
    OSRestoreInterrupts(enabled);
}

void AXSetVoiceLoopAddress(AXVoice* voice, u32 address) {
    s32 enabled = OSDisableInterrupts();
    voice->mParams.mAddress.mLoopHigh = (u16)(address >> 16);
    voice->mParams.mAddress.mLoopLow = (u16)address;
    voice->mSync |= kAxSyncLoopAddress;
    OSRestoreInterrupts(enabled);
}

void AXSetVoiceEndAddress(AXVoice* voice, u32 address) {
    s32 enabled = OSDisableInterrupts();
    voice->mParams.mAddress.mEndHigh = (u16)(address >> 16);
    voice->mParams.mAddress.mEndLow = (u16)address;
    voice->mSync |= kAxSyncEndAddress;
    OSRestoreInterrupts(enabled);
}

void AXSetVoiceAdpcm(AXVoice* voice, AXAdpcm* adpcm) {
    u32* to = (u32*)&voice->mParams.mAdpcm;
    u32* from = (u32*)adpcm;
    s32 enabled = OSDisableInterrupts();
    to[0] = from[0];
    to[1] = from[1];
    to[2] = from[2];
    to[3] = from[3];
    to[4] = from[4];
    to[5] = from[5];
    to[6] = from[6];
    to[7] = from[7];
    to[8] = from[8];
    to[9] = from[9];
    voice->mSync |= kAxSyncAdpcm;
    OSRestoreInterrupts(enabled);
}

void AXSetVoiceSrcRatio(AXVoice* voice, f32 ratio) {
    u32 fixed;
    s32 enabled = OSDisableInterrupts();
    ratio = 65536.0f * ratio;
    fixed = TO_U32(ratio);
    if (TO_U32(ratio) > 0x40000) fixed = 0x40000;
    voice->mParams.mSrc.mRatioHigh = (u16)(fixed >> 16);
    voice->mParams.mSrc.mRatioLow = (u16)fixed;
    voice->mSync |= kAxSyncSrcRatio;
    OSRestoreInterrupts(enabled);
}

void AXSetVoiceAdpcmLoop(AXVoice* voice, AXAdpcmLoop* loop) {
    u16* to = (u16*)&voice->mParams.mAdpcmLoop;
    u16* from = (u16*)loop;
    s32 enabled = OSDisableInterrupts();
    to[0] = from[0];
    to[1] = from[1];
    to[2] = from[2];
    voice->mSync |= kAxSyncAdpcmLoop;
    OSRestoreInterrupts(enabled);
}

void AXSetVoiceLowPass(AXVoice* voice, AXLowPass* lowPass) {
    u16* to = (u16*)&voice->mParams.mLowPass;
    u16* from = (u16*)lowPass;
    s32 enabled = OSDisableInterrupts();
    to[0] = from[0];
    to[1] = from[1];
    to[2] = from[2];
    to[3] = from[3];
    voice->mSync |= kAxSyncLowPass;
    OSRestoreInterrupts(enabled);
}
