#ifndef LIB_WAVECODER_H
#define LIB_WAVECODER_H

#include "Lib/WavePicture.h"

/* A photo is packed in three steps: the wavelet transform (Wavelet.c) turns each plane into coefficients, most of them near 0; they are
 * rounded; then they are written bit by bit, the highest bit of all of them first, until the file is full (WaveCoder.c). What is cut off
 * only makes the picture less sharp. */

/* How the coefficients were rounded. */
typedef struct Quantizer {
    u32 mHasStep;                   /* 0x0 */
    s32 x4_;                        /* 0x4  0 */
    f32 mStep;                      /* 0x8  only there if mHasStep */
} Quantizer;
CHECK_SIZEOF(Quantizer, 0xC);

/* A quarter of a band: the picture at half the size, or what that lost across, down or both ways. */
typedef struct WaveBand {
    u32 mIsLeaf;                    /* 0x00 */
    struct WaveBand* mParent;       /* 0x04 */
    s32 mWidth, mHeight;            /* 0x08 */
    s32 mGap;                       /* 0x10  points between the end of a row and the next one */
    s32 mBits;                      /* 0x14  what a coefficient costs on average, in 1/16 bits */
    s32 mLargest;                   /* 0x18 */
    s32 mKind;                      /* 0x1C  0: small, 1: down, 2: across, 3: both */
    s32 x20_;                       /* 0x20  1 for the kind 1 */
    s16* mPoints;                   /* 0x24 */
    u8 x28_[0x14];
    struct WaveBand* mSmall;        /* 0x3C  at the top of the tree: the first plane */
    struct WaveBand* mAcross;       /* 0x40  the third plane */
    struct WaveBand* mDown;         /* 0x44  the second plane */
    struct WaveBand* mBoth;         /* 0x48 */
} WaveBand;
CHECK_SIZEOF(WaveBand, 0x4C);

/* In the file the quantizer (without its step) and the data follow it. */
typedef struct WaveFile {
    s32 mSize;                      /* 0x00  of the data */
    s32 mLevels[kWavePlanes];       /* 0x04  how often a plane was halved */
    s32 mWidth[kWavePlanes];        /* 0x10 */
    s32 mHeight[kWavePlanes];       /* 0x1C */
    s32 mPlanes;                    /* 0x28 */
    s32 mLimit;                     /* 0x2C  no more bytes than about that many */
    s32 mLastRow;                   /* 0x30  where writing stopped, -1: not yet */
    u8* mData;                      /* 0x34 */
    WavePicture* mPicture;          /* 0x38 */
    Quantizer* mQuantizer;          /* 0x3C */
    u8 x40_[4];
    WaveBand* mBands;               /* 0x44 */
    u16 mPartSizes[20];             /* 0x48  after each part the coder begins anew */
} WaveFile;
CHECK_SIZEOF(WaveFile, 0x70);

enum { kWaveFileData = sizeof(WaveFile) + 8 };

/* Wavelet.c */
void WaveUnpack(u8* pixels, u8* packed, s32 size);                                          /* 7F42763C  what PhotoPack made */
Quantizer* NewQuantizer(s32 r3, f64 step);                                                  /* 7F4277E4 */
void WaveTransformPlane(WavePicture* picture, f32** to, s32 plane);                         /* 7F4286F8 */
void WaveTransform(WavePicture* picture, WaveTable* table, u32 isBack, u8* pixels);         /* 7F428734 */
void WaveRound(f32** from, s16** to, s32 width, s32 height, s32 pitch, s32 first, f32 step);    /* 7F4287E0 */
void WaveBandsToFloats(WavePicture* picture, WaveTable* table);                             /* 7F428AD8 */

/* WaveCoder.c */
void WaveFail(char* why);                                                                   /* 7F428E00  prints it and ends the program */
void WaveRead(WavePicture* picture, WaveFile* file);                                        /* 7F429BC4 */
void WaveFileToPixels(WaveFile* file, u8* pixels);                                          /* 7F429C9C */
WaveFile* NewWaveFile(WavePicture* picture, s32 r4, f64 step, s32 limit);                   /* 7F42A7EC  with the transformed picture */
void WaveFileFree(WaveFile* file);                                                          /* 7F42A970 */
void WaveWrite(WavePicture* picture, WaveFile* file, s32 limit);                            /* 7F42AFAC */

#endif
