#ifndef GAME_SPARKBURST_H
#define GAME_SPARKBURST_H

#include "Engine/Actor.h"
#include "Engine/Math.h"

/* Sparks that burst from a place each time it gets the message 0, with a flash of light. */
typedef struct SparkBurst {
    Actor mActor;                   /* 0x00 */
    Vec4 mFlashPlace;               /* 0x30 */
    u8 mColor[3];                   /* 0x40  red, green, blue */
    u8 x43_;
    u8 mAlpha;                      /* 0x44 */
    s32 mFlash;                     /* 0x48  what is left of the flash; goes down by 5 a frame */
    s32 mFlashLength;               /* 0x4C */
    f32 mFlashSize;                 /* 0x50  millimeters; 1 or less: no flash */
    Matrix mMatrix;                 /* 0x54  the sparks fly along its z */
    s32 mGoesWithSparks;            /* 0x94  the sparks are its children and it ends when they do; nothing here sets it */
    s32 mLife;                      /* 0x98 */
} SparkBurst;
CHECK_SIZEOF(SparkBurst, 0x9C);

/* color: red in the lowest byte, alpha in the highest. */
SparkBurst* NewSparkBurst(const Matrix* at, u32 color, f32 flashSize);      /* 7F3CDC44 */
SparkBurst* NewSparkBurstYellow(const Matrix* at);                          /* 7F3CDD2C */

#endif
