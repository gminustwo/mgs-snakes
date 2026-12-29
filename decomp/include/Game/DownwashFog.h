#ifndef GAME_DOWNWASHFOG_H
#define GAME_DOWNWASHFOG_H

#include "Engine/Actor.h"
#include "Engine/Prim.h"

/* Puffs of dust or fog driven away along the ground, each from the middle out in a direction of its own, again and again. */
typedef struct FogPuff {
    f32 mDelay;                     /* 0x00  frames until it starts */
    s32 mAge;                       /* 0x04  goes up by 5 a frame */
    f32 mLife;                      /* 0x08  frames that are left */
    Vec4 mVelocity;                 /* 0x0C */
    Vec4 mPlace;                    /* 0x1C  at the last full frame */
    s16 mSize;                      /* 0x2C */
    f32 mAngle;                     /* 0x30  radians */
    u8 mAlpha;                      /* 0x34 */
    u8 mFullAlpha;                  /* 0x35 */
    u8 mIsAlive;                    /* 0x36 */
} FogPuff;
CHECK_SIZEOF(FogPuff, 0x38);

enum { kFogPieces = 5, kFogPiecePuffs = 64, kFogPuffs = kFogPieces * kFogPiecePuffs };

typedef struct DownwashFog {
    Actor mActor;                   /* 0x0000 */
    Prim* mPrim;                    /* 0x0030 */
    FogPuff mPuffs[kFogPuffs];      /* 0x0034 */
    s32 x4634_;
    Vec4 mPlace;                    /* 0x4638 */
    u8 mAlpha;                      /* 0x4648  of new puffs */
    s32 mCount;                     /* 0x464C  how many are used */
    f32 mTime;                      /* 0x4650  the part of the next frame that is over */
    s32 mFadeTime;                  /* 0x4654 */
    s32 mFadeLength;                /* 0x4658  0: it isn't changing */
    u8 mFadeFrom, mFadeTo;          /* 0x465C */
} DownwashFog;
CHECK_OFFSETOF(DownwashFog, mPlace, 0x4638);
CHECK_SIZEOF(DownwashFog, 0x4660);

/* blended: how it is drawn; only 0 is used. Messages: 0 shows it, 1 with 0: 100 puffs, otherwise all 320, 2 changes its alpha to value[1] within value[2] (300 are a second). */
DownwashFog* NewDownwashFog(s32 blended, const Vec4* place, u8 alpha);         /* 7F3CFB3C */

#endif
