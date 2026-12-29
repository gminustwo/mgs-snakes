#ifndef GAME_DOWNWASHGUST_H
#define GAME_DOWNWASHGUST_H

#include "Engine/Actor.h"
#include "Engine/Prim.h"

/* Puffs that a helicopter's rotor blows at the camera. They start 11 meters behind the rotor's place as the camera sees it. */
typedef struct GustPuff {
    f32 mDelay;                     /* 0x00  frames until it starts */
    s32 mAge;                       /* 0x04  goes up by 5 a frame */
    f32 mLife;                      /* 0x08  goes down by 5 a frame */
    Vec4 mVelocity;                 /* 0x0C */
    s16 mSize;                      /* 0x1C */
    f32 mAngle;                     /* 0x20  radians */
    u8 mAlpha;                      /* 0x24 */
    u8 mFullAlpha;                  /* 0x25 */
    u8 mIsAlive;                    /* 0x26 */
} GustPuff;
CHECK_SIZEOF(GustPuff, 0x28);

enum { kGustPuffs = 60 };

typedef struct DownwashGust {
    Actor mActor;                   /* 0x000 */
    Prim* mPrim;                    /* 0x030 */
    GustPuff mPuffs[kGustPuffs];    /* 0x034 */
    Vec4 mPlace;                    /* 0x994 */
    u8 mAlpha;                      /* 0x9A4  of new puffs */
    s32 mCount;                     /* 0x9A8  nobody reads it */
    s32 x9ac_[3];
} DownwashGust;
CHECK_OFFSETOF(DownwashGust, mPlace, 0x994);
CHECK_SIZEOF(DownwashGust, 0x9B8);

/* Messages: 0 shows it with the alpha value[1], 1 hides it. */
DownwashGust* NewDownwashGust(Vec4* place);                     /* 7F3D0E58 */

#endif
