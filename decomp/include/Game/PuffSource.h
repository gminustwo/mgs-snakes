#ifndef GAME_PUFFSOURCE_H
#define GAME_PUFFSOURCE_H

#include "Engine/Actor.h"
#include "Engine/Math.h"

/* A place that sends out turned sprites: message 0 starts it, 1 takes all away at once, 2 lets no more out, 0x8000 moves it. */

/* Message 0's list. Lengths are hundredths of a millimeter, angles degrees; what has two values is a random one between them. */
typedef struct PuffSourceStart {
    s32 x00_;
    s32 mCount;                     /* 0x04  a frame */
    s32 mTime;                      /* 0x08  how long it goes on, 5 a frame; -1000: always */
    s32 mAngle;                     /* 0x0C  not used after that */
    s32 mLife[2];                   /* 0x10 */
    s32 mSpeed[2];                  /* 0x18 */
    s32 mPitch, mYaw;               /* 0x20  the way they go */
    s32 mPitchOff[2];               /* 0x28  so far to either side */
    s32 mYawOff[2];                 /* 0x30 */
    s32 mRadius;                    /* 0x38  they begin at most so far from the middle */
    s32 mSize[2];                   /* 0x3C */
    s32 mGrowth[2];                 /* 0x44  a frame */
    s32 mRise;                      /* 0x4C  they go up faster and faster */
    f32* mAlphas;                   /* 0x50  over their life, 21 values (Game/EffectMath.h) */
    f32* mSpeeds;                   /* 0x54  their speed is multiplied by it each frame */
} PuffSourceStart;
CHECK_SIZEOF(PuffSourceStart, 0x58);

/* color, step: red is the lowest byte. step: what is added for each of the puffs that come out together, -1: as much as there is room for.
   texture: a name's hash. blend: see BlendOf. */
void* NewPuffSource(Matrix* at, s32 count, s32 groups, u32 color, s32 step, s32 texture, s32 blend);       /* 7F3EAA90 */

#endif
