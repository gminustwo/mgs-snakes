#ifndef GAME_SPARKSOURCE_H
#define GAME_SPARKSOURCE_H

#include "Engine/Actor.h"
#include "Game/DriftSmoke.h"
#include "Game/RushSparks.h"

/* A place that sprays sparks along its z every frame while it is on, with smoke. For something that scrapes along the ground (a guess). */
typedef struct SparkSource {
    Actor mActor;                   /* 0x00 */
    f32 mSpeed;                     /* 0x30  the fastest ones', the slowest have 48 */
    s32 mCount;                     /* 0x34 */
    u32 mColor;                     /* 0x38  red is the lowest byte */
    s32 mSmokeColor;                /* 0x3C */
    u8 mAlpha;                      /* 0x40 */
    u8 x41_[0xB];
    s32 mLife;                      /* 0x4C */
    Vec4 mBefore;                   /* 0x50  its place one update ago */
    u8 x60_;                        /* 0x60 */
    Matrix mMatrix;                 /* 0x64 */
    Vec4 mTarget;                   /* 0xA4  the camera's, one update ago */
    u8 mIsOn;                       /* 0xB4 */
    f32 mTime;                      /* 0xB8  the part of the next frame that is over */
    u8 xbc_[4];
    DriftSmoke* mSmoke;             /* 0xC0 */
} SparkSource;
CHECK_SIZEOF(SparkSource, 0xC4);

/* Messages: 0 turns it on, 1 off, 2 is another color, 0x8000 moves it. */
SparkSource* NewSparkSource(Matrix* at, s32 speed, s32 count, s32 life, u32 color, s32 smokeLife, s32 smokeColor);       /* 7F3D2508 */

#endif
