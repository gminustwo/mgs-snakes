#ifndef SDK_AX_H
#define SDK_AX_H

#include "types.h"

/* The mixer: 64 voices that the sound processor plays, resamples and adds up, 5 ms (160 samples) at a time. The meanings are read from
   the code; what a voice's block holds for the sound processor alone is partly a guess. */

#define kAxVoices 64
#define kAxPriorities 32
#define kAxSamples 160              /* of one frame */

enum { kAxStop, kAxPlay };          /* AXParams::mState */

/* one volume and what is added to it with every sample */
typedef struct AXVolume {
    u16 mVolume;
    s16 mStep;
} AXVolume;

/* the volumes to the left, right and surround of the output and of the two effects, in the order
   that the mixer (Sdk/MIX) writes them */
typedef struct AXMix {
    u16 mLeft, mLeftStep;           /* 0x00 */
    u16 mRight, mRightStep;
    u16 mAuxALeft, mAuxALeftStep;   /* 0x08 */
    u16 mAuxARight, mAuxARightStep;
    u16 mAuxBLeft, mAuxBLeftStep;   /* 0x10 */
    u16 mAuxBRight, mAuxBRightStep;
    u16 mAuxBSurround, mAuxBSurroundStep;   /* 0x18 */
    u16 mSurround, mSurroundStep;
    u16 mAuxASurround, mAuxASurroundStep;   /* 0x20 */
} AXMix;
CHECK_SIZEOF(AXMix, 0x24);

/* one ear hears the sound a little later */
typedef struct AXDelay {
    u16 mOn;                        /* 0x0 */
    u16 mBufferHigh, mBufferLow;    /* 0x2  AXVoice::mDelayBuffer */
    u16 mLeft, mRight;              /* 0x6  in samples */
    u16 mGoalLeft, mGoalRight;      /* 0xA */
} AXDelay;
CHECK_SIZEOF(AXDelay, 0xE);

/* changes of the block within a frame: how many for each of its 5 ms */
typedef struct AXUpdates {
    u16 mCount[5];                  /* 0x0 */
    u16 mDataHigh, mDataLow;        /* 0xA */
} AXUpdates;
CHECK_SIZEOF(AXUpdates, 0xE);

/* the last sample on each way: what is left standing when the voice stops at once */
typedef struct AXDepop {
    s16 mLeft, mAuxALeft, mAuxBLeft;
    s16 mRight, mAuxARight, mAuxBRight;
    s16 mSurround, mAuxASurround, mAuxBSurround;
} AXDepop;
CHECK_SIZEOF(AXDepop, 0x12);

enum { kAxAdpcm = 0, kAxPcm16 = 10, kAxPcm8 = 25 };     /* AXAddress::mFormat */

/* where the samples are, in units of the format */
typedef struct AXAddress {
    u16 mLoops;                     /* 0x0 */
    u16 mFormat;
    u16 mLoopHigh, mLoopLow;        /* 0x4 */
    u16 mEndHigh, mEndLow;          /* 0x8 */
    u16 mCurrentHigh, mCurrentLow;  /* 0xC */
} AXAddress;
CHECK_SIZEOF(AXAddress, 0x10);

typedef struct AXAdpcm {
    u16 mCoefficients[8][2];        /* 0x00 */
    u16 mGain;                      /* 0x20 */
    u16 mPredictor;                 /* 0x22  and scale */
    u16 mLast1, mLast2;             /* 0x24 */
} AXAdpcm;
CHECK_SIZEOF(AXAdpcm, 0x28);

/* the change of the sample rate */
typedef struct AXSrc {
    u16 mRatioHigh, mRatioLow;      /* 0x0  0x10000: 32 kHz */
    u16 mFraction;                  /* 0x4 */
    u16 mLast[4];                   /* 0x6 */
} AXSrc;
CHECK_SIZEOF(AXSrc, 0xE);

/* what the decoder starts again with at the loop's begin */
typedef struct AXAdpcmLoop {
    u16 mPredictor;
    u16 mLast1, mLast2;
} AXAdpcmLoop;
CHECK_SIZEOF(AXAdpcmLoop, 0x6);

typedef struct AXLowPass {
    u16 mOn;
    u16 mLast;
    u16 mA0, mB0;                   /* 0x4 */
} AXLowPass;
CHECK_SIZEOF(AXLowPass, 0x8);

/* A voice as the sound processor sees it. */
typedef struct AXParams {
    u16 mNextHigh, mNextLow;        /* 0x00  the next voice's, 0: the last */
    u16 mSelfHigh, mSelfLow;        /* 0x04 */
    u16 mSrcSelect;                 /* 0x08  0: a filter, 1: straight between two samples, 2: no change of the rate */
    u16 mSrcFilter;                 /* 0x0A  0 to 2 */
    u16 mMixerControl;              /* 0x0C  which of AXMix's ways are on */
    u16 mState;                     /* 0x0E */
    u16 mType;                      /* 0x10 */
    AXMix mMix;                     /* 0x12 */
    AXDelay mDelay;                 /* 0x36 */
    AXUpdates mUpdates;             /* 0x44 */
    AXDepop mDepop;                 /* 0x52 */
    AXVolume mVolume;               /* 0x64  of all the ways together */
    u16 mFilterCount;               /* 0x68 */
    u16 mFilterHigh, mFilterLow;    /* 0x6A */
    AXAddress mAddress;             /* 0x6E */
    AXAdpcm mAdpcm;                 /* 0x7E */
    AXSrc mSrc;                     /* 0xA6 */
    AXAdpcmLoop mAdpcmLoop;         /* 0xB4 */
    AXLowPass mLowPass;             /* 0xBA */
    u16 xc2_[25];
} AXParams;
CHECK_OFFSETOF(AXParams, mDelay, 0x36);
CHECK_OFFSETOF(AXParams, mAddress, 0x6E);
CHECK_OFFSETOF(AXParams, mLowPass, 0xBA);
CHECK_SIZEOF(AXParams, 0xF4);

/* AXVoice::mSync: which parts of the block changed */
#define kAxSyncSrcSelect 0x1
#define kAxSyncMixerControl 0x2
#define kAxSyncState 0x4
#define kAxSyncType 0x8
#define kAxSyncMix 0x10
#define kAxSyncDelay 0x20
#define kAxSyncDelayGoal 0x40
#define kAxSyncUpdates 0x80
#define kAxSyncDepop 0x100
#define kAxSyncVolume 0x200
#define kAxSyncVolumeStep 0x400
#define kAxSyncFilter 0x800
#define kAxSyncAddress 0x1000
#define kAxSyncLoops 0x2000
#define kAxSyncLoopAddress 0x4000
#define kAxSyncEndAddress 0x8000
#define kAxSyncCurrentAddress 0x10000
#define kAxSyncAdpcm 0x20000
#define kAxSyncSrc 0x40000
#define kAxSyncSrcRatio 0x80000
#define kAxSyncAdpcmLoop 0x100000
#define kAxSyncLowPass 0x200000
#define kAxSyncLowPassFactors 0x400000
#define kAxSyncAll 0x80000000

struct AXVoice;
typedef void (*AXVoiceCallback)(struct AXVoice* voice);

typedef struct AXVoice {
    struct AXVoice* mNext;          /* 0x000  of the same priority */
    struct AXVoice* mPrev;          /* 0x004 */
    struct AXVoice* mNextStopped;   /* 0x008 */
    u32 mPriority;                  /* 0x00C  0: free */
    AXVoiceCallback mCallback;      /* 0x010  another one takes it, or it was stopped */
    void* mUser;                    /* 0x014 */
    u32 mIndex;                     /* 0x018 */
    u32 mSync;                      /* 0x01C */
    u32 mDepop;                     /* 0x020  it was stopped: fade out what is left standing */
    u32 x24_;                       /* 0x024  only cleared */
    u32 mUpdateWords;               /* 0x028 */
    u32 x2c_;
    u32* mUpdateWrite;              /* 0x030  into mUpdates */
    u32 mUpdates[64];               /* 0x034 */
    u32* mDelayBuffer;              /* 0x134 */
    AXParams mParams;               /* 0x138 */
} AXVoice;
CHECK_OFFSETOF(AXVoice, mParams, 0x138);
CHECK_SIZEOF(AXVoice, 0x22C);

typedef void (*AXCallback)(void);
typedef void (*AXAuxCallback)(void* channels, void* user);      /* channels: pointers to 160 s32 for each of left, right, surround */

/* AX */
void AXInit(void);
void AXInitEx(u32 mode);                        /* 1: three buffers for the output instead of two */

/* AXStacks: the voices by priority */
AXVoice* AXAcquireVoice(u32 priority, AXVoiceCallback lost, void* user);       /* NULL: all have a higher one */
void AXFreeVoice(AXVoice* voice);

/* AXAux */
void AXRegisterAuxACallback(AXAuxCallback effect, void* user);

/* AXCommands */
void AXSetMode(u32 mode);                       /* 2: Dolby Pro Logic II, with a second surround channel */

/* AXOut */
AXCallback AXRegisterCallback(AXCallback callback);        /* every 5 ms; returns the one before */

/* AXVoices */
void AXSetVoiceSrcType(AXVoice* voice, u32 type);          /* 0: none, 1: straight between two samples, 2 to 4: a filter */
void AXSetVoiceState(AXVoice* voice, u16 state);
void AXSetVoiceType(AXVoice* voice, u16 type);
void AXSetVoiceDelayOn(AXVoice* voice);
void AXSetVoiceDelayGoal(AXVoice* voice, u16 left, u16 right);
void AXSetVoiceAddress(AXVoice* voice, AXAddress* address);
void AXSetVoiceLoopAddress(AXVoice* voice, u32 address);
void AXSetVoiceEndAddress(AXVoice* voice, u32 address);
void AXSetVoiceAdpcm(AXVoice* voice, AXAdpcm* adpcm);
void AXSetVoiceSrcRatio(AXVoice* voice, f32 ratio);        /* 1: 32 kHz, at most 4 */
void AXSetVoiceAdpcmLoop(AXVoice* voice, AXAdpcmLoop* loop);
void AXSetVoiceLowPass(AXVoice* voice, AXLowPass* lowPass);

/* AXProfile: when a frame's work was done */
typedef struct AXProfile {
    s64 mStart;                     /* 0x00 */
    s64 mAuxStart;                  /* 0x08 */
    s64 mAuxEnd;                    /* 0x10 */
    s64 mCallbackStart;             /* 0x18 */
    s64 mCallbackEnd;               /* 0x20 */
    s64 mEnd;                       /* 0x28 */
    u32 mVoices;                    /* 0x30 */
} AXProfile;
CHECK_SIZEOF(AXProfile, 0x38);

/* Between the library's own files */
void AXInitStacks(void);
AXVoice* AXGetStackHead(u32 priority);
void AXCallStopped(void);
void AXPushFree(AXVoice* voice);
void AXPushStopped(AXVoice* voice);

void AXInitAux(void);
void AXGetAuxAInput(u32* at);
void AXGetAuxAInputSurround(u32* at);
void AXGetAuxAOutput(u32* at);
void AXGetAuxAOutputRight(u32* at);
void AXGetAuxAOutputSurround(u32* at);
void AXGetAuxBOutputSurround(u32* at);
void AXGetAuxBInput(u32* at);
void AXGetAuxBOutput(u32* at);
void AXGetSecondOutput(u32* at);
void AXGetSecondOutputNext(u32* at);
void AXProcessAux(void);

void AXInitCommands(void);
u32 AXGetCommandCycles(void);
u32 AXGetCommandList(void);
void AXBuildCommandList(u32 surround, u32 output);
extern u32 gAxMode;                             /* of AXSetMode */
extern u16 gAxCompressorTable[];                /* 801E1C80 */

void AXOutInit(u32 mode);
void AXOutNewFrame(u32 lost);                   /* lost: how much later it starts than it should */

void AXInitDepop(void);
void AXAddDepop(AXParams* params);
u32 AXGetDepop(void);
void AXPrintDepop(void);

void AXInitVoices(void);
void AXClearVoice(AXVoice* voice);
u32 AXGetVoiceCount(void);
u32 AXGetVoiceParams(void);
void AXPrintVoices(u32 lost);

AXProfile* AXGetProfile(void);                  /* where to note this frame, or NULL */

#endif
