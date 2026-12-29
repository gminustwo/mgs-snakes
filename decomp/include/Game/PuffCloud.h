#ifndef GAME_PUFFCLOUD_H
#define GAME_PUFFCLOUD_H

#include "Engine/Math.h"

/* A cloud of sprites that fly out of one place along its z, grow and fade. Several effects are made of such clouds alone. */

typedef struct PuffCloudKind {
    s32 mFlags;                     /* 0x00  kCloudPlain ... */
    s32 mCount;                     /* 0x04  sprites, 255 at most */
    u64 mBlend;                     /* 0x08  Prim.mAlpha */
    u32 mColor;                     /* 0x10  r is the lowest byte, a the highest */
    u32 mColor2;                    /* 0x14 */
    u32 mTexture;                   /* 0x18 */
    f32 mSizeFirst, mSizeLast;      /* 0x1C */
    s32 mSpread;                    /* 0x24  degrees */
    f32 mSpeedLeast, mSpeedMost;    /* 0x28 */
    f32 mFrames;                    /* 0x30  how long it lives */
    f32 mGravity;                   /* 0x34  what it falls faster each frame */
    f32 mFadeIn, mFadeOut;          /* 0x38  parts of its life: whole from the first to the second */
    f32 x40_;                       /* 0x40  kept, but nothing looks at it */
    f32 mGrowIn, mGrowOut;          /* 0x44  the same for the size: mSizeLast from the first to the second */
    f32 mDrag;                      /* 0x4C  what is left of the speed after a frame, 1: all */
    f32 mWind;                      /* 0x50  how much of the wind it takes */
} PuffCloudKind;
CHECK_SIZEOF(PuffCloudKind, 0x58);

enum {                              /* mFlags. Without the first two: one picture that sways */
    kCloudPlain = 1,                /* one picture, straight */
    kCloudFilm = 2,                 /* a film of smoke that sways */
    kCloudTurned = 4,               /* the directions are turned by the matrix */
    kCloudTwoColors = 8             /* a plain one: mColor2 where it is thickest, mColor where it fades */
};

/* 7F412BBC  Makes one; NULL if there is no memory. It keeps the address of the matrix. Messages: 0 {.., x, y, z, strength}: a push away from
 * that place, weaker farther off, 1, 2: the push works, or doesn't, 3: it ends. */
void* NewPuffCloud(Matrix* at, PuffCloudKind* kind);

#endif
