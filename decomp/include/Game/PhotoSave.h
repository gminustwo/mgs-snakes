#ifndef GAME_PHOTOSAVE_H
#define GAME_PHOTOSAVE_H

#include "Engine/Math.h"

enum { kPhotoSize = 0x3FDC, kPhotoFile = 0x4000 };

/* What is written to the card. */
typedef struct PhotoHead {
    Vec4 mEye;                      /* 0x00  where it was taken, */
    Angles mAngles;                 /* 0x10 */
    s16 mStory;                     /* 0x18  and when: gState->x15b0_ */
    u8 r, g, b;                     /* 0x1A  what the album shows it with, 0x80: as it is */
    u8 x1d_;                        /* 0x1D  1: the album doesn't tell the place any more (a guess); 0xFF: there is no photo */
    u8 x1e_[2];
    u32 mSum;                       /* 0x20  of the picture */
} PhotoHead;
CHECK_SIZEOF(PhotoHead, 0x24);

typedef struct Photo {
    PhotoHead mHead;                /* 0x00 */
    u8 mPicture[kPhotoSize];        /* 0x24  packed by PhotoPack */
} Photo;
CHECK_SIZEOF(Photo, kPhotoFile);

/* The screen that saves the picture just taken with the camera to a memory card. It looks at none of the numbers. */
void* fn_7F279D40(s32 r3, s32 r4, s32 r5, s32 r6);

#endif
