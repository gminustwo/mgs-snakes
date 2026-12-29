#ifndef SDK_AXFX_H
#define SDK_AXFX_H

#include "types.h"

/* The effects for the two auxiliary buses of Sdk/AX.h. */

/* What an effect gets of a bus: 160 samples (5 ms) for each channel, to be changed in place */
typedef struct AXFXBuffers {
    s32* mLeft;
    s32* mRight;
    s32* mSurround;
} AXFXBuffers;

typedef struct ReverbDelay {
    s32 mIn;                        /* 0x00  offsets into the line, in bytes */
    s32 mOut;                       /* 0x04 */
    s32 mBytes;                     /* 0x08  where both start over */
    f32* mLine;                     /* 0x0C */
    f32 mLast;                      /* 0x10  what came out last */
} ReverbDelay;
CHECK_SIZEOF(ReverbDelay, 0x14);

/* The larger reverb: each channel goes through three combs side by side and three all-pass filters, the last of them behind a low-pass. */
typedef struct ReverbHi {
    ReverbDelay mAllPass[3][3];     /* 0x000  the first index is the channel: left, right, surround */
    ReverbDelay mComb[3][3];        /* 0x0B4 */
    f32 mAllPassGain;               /* 0x168 */
    f32 mCombGain[3][3];            /* 0x16C */
    f32 mLowPass[3];                /* 0x190  what came out last */
    f32 mLevel;                     /* 0x19C */
    f32 mDamping;                   /* 0x1A0 */
    s32 mPreDelaySize;              /* 0x1A4  in samples, 0 for none */
    f32 mCrosstalk;                 /* 0x1A8  between left and right, 0 to 1 */
    f32* mPreDelayLine[3];          /* 0x1AC */
    f32* mPreDelayAt[3];            /* 0x1B8 */
} ReverbHi;
CHECK_OFFSETOF(ReverbHi, mAllPassGain, 0x168);
CHECK_SIZEOF(ReverbHi, 0x1C4);

/* The same with the settings it is made from, all 0 to 1 unless it says otherwise */
typedef struct AXFXReverbHi {
    ReverbHi mWork;
    u8 mOff;                        /* 0x1C4  set while it must not run */
    f32 mColoration;                /* 0x1C8 */
    f32 mMix;                       /* 0x1CC */
    f32 mTime;                      /* 0x1D0  seconds for 60 dB, 0.01 to 10 */
    f32 mDamping;                   /* 0x1D4 */
    f32 mPreDelay;                  /* 0x1D8  seconds, up to 0.1 */
    f32 mCrosstalk;                 /* 0x1DC */
} AXFXReverbHi;
CHECK_SIZEOF(AXFXReverbHi, 0x1E0);

s32 AXFXReverbHiInit(AXFXReverbHi* reverb);                             /* 0: a setting is out of range, or no memory */
void AXFXReverbHiCallback(AXFXBuffers* buffers, AXFXReverbHi* reverb);  /* for AXRegisterAuxACallback */

extern void* (*gAXFXAlloc)(u32 size);           /* from the current heap, unless the program sets others */
extern void (*gAXFXFree)(void* memory);

#endif
