#ifndef LIB_WAVEPICTURE_H
#define LIB_WAVEPICTURE_H

#include "types.h"

/* The photos are packed as wavelets: a picture of three planes (brightness, then two colors at half the size) is turned into
 * another one of the same form with the coefficients. */

enum { kWavePlanes = 3 };

/* An 8-bit picture, one s16 for each point. */
typedef struct WavePicture {
    s32 mWidth[kWavePlanes];        /* 0x00 */
    s32 mHeight[kWavePlanes];       /* 0x0C */
    s32 mPlanes;                    /* 0x18 */
    s32 mLevels[kWavePlanes];          /* 0x1C  3 each */
    s32 mPoints[kWavePlanes];       /* 0x28 */
    s32 mAllPoints;                 /* 0x34 */
    s32 mBytes[kWavePlanes];        /* 0x38 */
    s32 mAllBytes;                  /* 0x44 */
    u16 mPartSizes[20];             /* 0x48 */
    s16*** mRows;                   /* 0x70  [plane][row][column] */
} WavePicture;
CHECK_SIZEOF(WavePicture, 0x74);

/* The same with floats, for the coefficients. */
typedef struct WaveTable {
    s32 mWidth[kWavePlanes];        /* 0x00 */
    s32 mHeight[kWavePlanes];       /* 0x0C */
    s32 mPlanes;                    /* 0x18 */
    s32 mLevels[kWavePlanes];          /* 0x1C */
    s32 mPoints[kWavePlanes];       /* 0x28 */
    s32 mAllPoints;                 /* 0x34 */
    s32 mBytes[kWavePlanes];        /* 0x38 */
    s32 mAllBytes;                  /* 0x44 */
    f32*** mRows;                   /* 0x48  [plane][row][column] */
    u8 x4c_[0x74 - 0x4C];
} WaveTable;
CHECK_SIZEOF(WaveTable, 0x74);

void* AllocClear(s32 size);                                 /* 7F426BC0  NULL: no memory */
WavePicture* NewWavePicture(s32* widths, s32* heights);     /* 7F426C0C  of three planes */
void WavePictureClear(WavePicture* self);                   /* 7F426E4C */
void WavePictureFree(WavePicture* self);                    /* 7F426ECC */
void WaveTableFree(WaveTable* self);                        /* 7F426F70 */
WaveTable* NewWaveTable(s32* widths, s32* heights, s32 planes);     /* 7F427014 */
WaveTable* NewWaveTableFor(WavePicture* picture);           /* 7F427298 */
WavePicture* WavePictureFromPixels(u8* pixels, s32 width, s32 height);      /* 7F4272F0 */

#endif
