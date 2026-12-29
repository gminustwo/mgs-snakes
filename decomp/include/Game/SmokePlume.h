#ifndef GAME_SMOKEPLUME_H
#define GAME_SMOKEPLUME_H

#include "Engine/Actor.h"
#include "Engine/Prim.h"

/* Smoke that rises from a place: five puffs, one after the other, each started again when it is gone. */

typedef struct SmokePuff {
    f32 mDelay;                     /* 0x00  frames until it starts */
    f32 mLife;                      /* 0x04  frames that are left */
    f32 mPicture;                   /* 0x08  one of 30 */
    Vec4 mVelocity;                 /* 0x0C */
    s32 mWidth, mHeight;            /* 0x1C */
    s32 mIsAlive;                   /* 0x24 */
    u8 mAlpha;                      /* 0x28 */
} SmokePuff;
CHECK_SIZEOF(SmokePuff, 0x2C);

enum { kSmokePuffs = 5 };

typedef struct SmokePlume {
    Actor mActor;                   /* 0x000 */
    Prim* mPrim;                    /* 0x030 */
    Texture* mTexture;              /* 0x034 */
    Matrix mMatrix;                 /* 0x038  only the place is used */
    s32 mLife;                      /* 0x078  goes down by 5 a frame; then no puff starts again */
    u8 mAlpha;                      /* 0x07C */
    SmokePuff mPuffs[kSmokePuffs];  /* 0x080 */
    s32 mState;                     /* 0x15C  -1: waits for the message to begin, 0: smokes, 1: no more puffs */
    s32 mFadeTime;                  /* 0x160 */
    s32 mFadeLength;                /* 0x164  0: it isn't changing */
    u8 mFadeFrom, mFadeTo;          /* 0x168 */
    u8 mEndsItself;                 /* 0x16A  when all puffs are gone */
    u8 mHasSize;                    /* 0x16B  mWidth and mHeight count */
    u8 mForever;                    /* 0x16C  whatever mLife says */
    u8 mInWind;                     /* 0x16D */
    s32 mWidth, mHeight;            /* 0x170  of a new puff */
} SmokePlume;
CHECK_SIZEOF(SmokePlume, 0x178);

extern Vec4 lbl_7F47ED28;           /* the wind: set by a stage's snow storm, 7F1C6744, */
extern Angles lbl_7F47ED38;         /* where it blows, */
extern s32 lbl_80575900;            /* and how strong it is */
extern s32 lbl_7F47ED40;            /* the wind is divided by it (a guess) */
void WindGet(Vec4* to, f32 scale);  /* 7F3CCB10  its way: that long in a stronger wind, shorter in a weak one */

/* Color: red in the lowest byte, alpha in the highest. It begins with message 0 and stops with message 1. */
SmokePlume* NewSmokePlume(const Matrix* at, s32 life, u32 color);   /* 7F3CD61C */
/* The same with puffs of that size, and it ends itself; life -1: never. maps: where it is drawn (CurrentTexture). */
SmokePlume* NewSmokePlumeSized(const Matrix* at, s32 life, u32 color, s32 width, s32 height, s32 inWind, s32 maps);     /* 7F3CD728 */

#endif
