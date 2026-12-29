#ifndef GAME_DRIFTSMOKE_H
#define GAME_DRIFTSMOKE_H

#include "Engine/Actor.h"
#include "Engine/Prim.h"

typedef struct DriftPuff {
    f32 mDelay;                     /* 0x00  frames until it starts */
    f32 mLife;                      /* 0x04  frames that are left */
    f32 mWholeLife;                 /* 0x08 */
    f32 xc_;
    Vec4 mVelocity;                 /* 0x10 */
    s16 mSize;                      /* 0x20 */
    f32 mAngle;                     /* 0x24  radians */
    s16 mAlpha;                     /* 0x28 */
    f32 mGround;                    /* 0x2C  its lower edge stays there */
    s16 mState;                     /* 0x30  kDrift... */
} DriftPuff;
CHECK_SIZEOF(DriftPuff, 0x34);

enum { kDriftWaits = 0, kDriftFlies = 1, kDriftIsOver = 2 };

/* Smoke that goes off to one side from a place that can be moved, puff after puff. */
typedef struct DriftSmoke {
    Actor mActor;                   /* 0x00 */
    Prim* mPrim;                    /* 0x30 */
    u8 x34_[4];
    u32 mColor;                     /* 0x38  red is the lowest byte, alpha the highest */
    Vec4 mSnake;                    /* 0x3C  where Snake was when it was made; nobody reads it */
    Matrix mMatrix;                 /* 0x4C */
    s32 mLife;                      /* 0x8C  frames */
    u8 mIsOn;                       /* 0x90  new puffs come */
    s32 mCount;                     /* 0x94 */
    s32 mPieces;                    /* 0x98 */
    s32 mPiecePuffs;                /* 0x9C */
    f32 mTime;                      /* 0xA0  the part of the next frame that is over */
    DriftPuff mPuffs[1];            /* 0xA4  mCount */
} DriftSmoke;
CHECK_OFFSETOF(DriftSmoke, mPuffs, 0xA4);

/* life: 300 are a second. From 64 on the count is rounded up to the next 64. It is off at first. Messages: 0 shows it, 0x8000 moves it. */
DriftSmoke* NewDriftSmoke(s32 count, s32 life, u32 color);      /* 7F3D2FEC */
void DriftSmokePlace(DriftSmoke* self, Matrix* at);             /* 7F3D3120 */
void DriftSmokeTurnOn(DriftSmoke* self, u8 isOn);               /* 7F3D3148 */

#endif
