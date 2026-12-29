#ifndef GAME_DOWNWASH_H
#define GAME_DOWNWASH_H

#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Game/DownwashFog.h"
#include "Game/DownwashRing.h"

enum { kDownwashRings = 4 };

typedef struct DownwashFade {
    s32 mTime;                      /* 0x00 */
    s32 mLength;                    /* 0x04  0: nothing changes */
    u8 mFrom, mTo;                  /* 0x08 */
} DownwashFade;
CHECK_SIZEOF(DownwashFade, 0xC);

/* A ring runs outwards, wider, slower and higher, and starts again at the middle. */
typedef struct DownwashMotion {
    f32 mRadius;                    /* 0x00 */
    f32 mSpeed;                     /* 0x04 */
    f32 mWidth;                     /* 0x08 */
    f32 mHeight;                    /* 0x0C */
    f32 mStartSpeed;                /* 0x10 */
    f32 mStartWidth;                /* 0x14 */
    f32 mStartHeight;               /* 0x18 */
    f32 mSpeedFactor;               /* 0x1C  each frame */
    f32 mWidthFactor;               /* 0x20 */
    f32 mHeightFactor;              /* 0x24  the height at a radius of 3000 */
    f32 mAngle;                     /* 0x28  radians, another one each time */
    s32 x2c_;
} DownwashMotion;
CHECK_SIZEOF(DownwashMotion, 0x30);

/* The wind of a helicopter's rotor on the ground: rings of snow, fog and flakes. */
typedef struct Downwash {
    Actor mActor;                   /* 0x000 */
    DownwashRing* mRings[kDownwashRings];   /* 0x030 */
    s32 x40_;
    DownwashFog* mFog;              /* 0x044 */
    s32 x48_;
    void* mSnow;                    /* 0x04C */
    s32 x50_;
    u8 mAlpha;                      /* 0x054  of the rings */
    DownwashFade mFade;             /* 0x058 */
    u8 mFogAlpha;                   /* 0x064 */
    Matrix mMatrix;                 /* 0x068 */
    DownwashMotion mMotions[kDownwashRings];    /* 0x0A8 */
    f32 mTime;                      /* 0x168  the part of the next frame that is over */
} Downwash;
CHECK_OFFSETOF(Downwash, mMotions, 0xA8);
CHECK_SIZEOF(Downwash, 0x16C);

/* Messages: 0 makes the parts, 1 changes the fog's alpha, 2 that of the rings (value[1] within value[2]; 300 are a second),
   3 and 5 are 0 and 1 for the snow, 4 goes to the fog, 0x8000 moves it. */
Downwash* NewDownwash(const Matrix* at);                    /* 7F3D047C */

#endif
