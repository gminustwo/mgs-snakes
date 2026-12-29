#ifndef GAME_SPRITEFOUNTAIN_H
#define GAME_SPRITEFOUNTAIN_H

#include "Engine/Actor.h"
#include "Engine/Math.h"

/* The message that starts a fountain. Distances are 1/100 mm, angles degrees, times 5 a frame. */
typedef struct FountainOrder {
    s32 x0_;                        /* 0x00  not looked at */
    s32 mCount;                     /* 0x04  sprites a frame */
    s32 mTime;                      /* 0x08  -1000: until it is told to end */
    s32 xc_;                        /* 0x0C  an angle; nobody reads it */
    s32 mLifeMin, mLifeMax;         /* 0x10 */
    s32 mSpeedMin, mSpeedMax;       /* 0x18 */
    s32 mPitch, mYaw;               /* 0x20  its direction, from the matrix's */
    s32 mPitchMin, mPitchRange;     /* 0x28  how far they go off it, to either side */
    s32 mYawMin, mYawRange;         /* 0x30 */
    s32 mBack;                      /* 0x38  they start up to this far behind the place */
    s32 mSizeMin, mSizeMax;         /* 0x3C */
    s32 mGrowMin, mGrowMax;         /* 0x44  a frame */
    s32 mRise;                      /* 0x4C */
    f32* mAlphas;                   /* 0x50  21 values from birth to death, NULL: the usual ones (CurveAt) */
    f32* mSlowing;                  /* 0x54  what the speed is multiplied with every frame */
} FountainOrder;
CHECK_SIZEOF(FountainOrder, 0x58);

enum {
    kFountainStart = 0,             /* a FountainOrder */
    kFountainHide = 1,              /* all are gone at once */
    kFountainEnd = 2,               /* no new ones */
    kFountainPlace = 0x8000         /* a matrix: they go along its z */
};

/* color: alpha is the highest byte, red the lowest; step: added to it for the second of each pair, -1: as much as it can be;
   blend: a number for BlendOf */
void* NewSpriteFountain(Matrix* matrix, s32 count, s32 perPlace, s32 color, s32 step, s32 texture, s32 blend);      /* 7F3E5470 */

#endif
