#ifndef GAME_RUSHSPARKS_H
#define GAME_RUSHSPARKS_H

#include "Engine/Actor.h"
#include "Engine/Prim.h"

/* Sparks as lines that fly off something that moves along with the camera: the camera's own way is added to theirs. */
typedef struct RushSparks {
    Actor mActor;                   /* 0x00 */
    Prim* mPrim;                    /* 0x30 */
    s32 mCount;                     /* 0x34 */
    f32 mFall;                      /* 0x38  how much faster they fall after each frame */
    s32 mLife;                      /* 0x3C  goes down by 5 a frame */
    s32 mWholeLife;                 /* 0x40 */
    Vec4 mColor;                    /* 0x44  0 to 255 */
    f32 mLength;                    /* 0x54  of the lines, in frames */
    Vec4 mTarget;                   /* 0x58  the camera's, one update ago */
    f32 mTime;                      /* 0x68  the part of the next frame that is over */
    Vec4 mVelocities[1];            /* 0x6C  mCount */
} RushSparks;
CHECK_OFFSETOF(RushSparks, mVelocities, 0x6C);

enum { kRushSparks = 256 };         /* the most there may be */

/* They start anywhere between the matrix's place and before, its place one frame ago. direction is turned by the matrix and by up to
 * half of spread each way. target: the camera's, one frame ago. */
RushSparks* NewRushSparks(s32 count, Matrix* at, Vec4* before, Angles* spread, Vec4* color, s32 life, Vec4* target, Vec4* direction,
                          f32 fall, f32 fastest, f32 slowest);                                                  /* 7F3D2004 */

#endif
