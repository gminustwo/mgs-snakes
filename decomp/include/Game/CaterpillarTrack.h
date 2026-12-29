#ifndef GAME_CATERPILLARTRACK_H
#define GAME_CATERPILLARTRACK_H

#include "Engine/Actor.h"
#include "Engine/Prim.h"
#include "Game/DriftSmoke.h"

/* The track that a caterpillar leaves behind on the ground, half a meter wide: another 20 cm whenever it has moved that far. */
typedef struct CaterpillarTrack {
    Actor mActor;                   /* 0x00 */
    Prim* mPrim;                    /* 0x30 */
    Matrix mMatrix;                 /* 0x34 */
    s32 mPieces;                    /* 0x74  strips of 16 pairs of points */
    s32 mMost;                      /* 0x78  pairs there are */
    s32 mUsed;                      /* 0x7C  pairs so far; the newest one comes first */
    s32 mAlpha;                     /* 0x80 */
    Vec4 mLast;                     /* 0x84  where the newest pair is */
    u8 mIsChanged;                  /* 0x94  the other buffer lacks the newest pairs */
    f32 mHeight;                    /* 0x98  above the matrix */
    f32 mFull;                      /* 0x9C  this part of its length doesn't fade */
    u8 mIsOn;                       /* 0xA0 */
    DriftSmoke* mSmoke;             /* 0xA4 */
    u8 mSmokes;                     /* 0xA8 */
} CaterpillarTrack;
CHECK_SIZEOF(CaterpillarTrack, 0xAC);

/* pieces: 1 to 64, each 3 meters. color: red is the lowest byte. fading: the part of it that fades, 0 to 1. Messages: 0 begins anew,
 * 1 stops it, 2 clears it as well, 3 makes smoke (count, life, r, g, b, a), 4 stops the smoke, 0x8000 moves it. */
CaterpillarTrack* NewCaterpillarTrack(Matrix* at, s32 pieces, u32 color, f32 height, f32 fading);               /* 7F3D468C */

#endif
