#ifndef GAME_MOTIONSTREAM_H
#define GAME_MOTIONSTREAM_H

#include "Engine/Math.h"

typedef struct BonePoseHead {
    s32 mType;                      /* 0x00  of the block it came in */
    s32 mSize;                      /* 0x04 */
    u8 x08_[8];
    s32 mName;                      /* 0x10  hash of who it is for */
    s32 mKind;                      /* 0x14  1: rotations, 2: places, 3: both; 4: packed */
    s32 x18_;                       /* 0x18 */
    s32 mBones;                     /* 0x1C */
    Vec4 mPlace;                    /* 0x20  of the whole figure (a guess) */
    Angles mAngles;                 /* 0x30 */
    u8 x38_[8];
} BonePoseHead;
CHECK_SIZEOF(BonePoseHead, 0x40);

typedef struct BonePose {
    BonePoseHead mHead;             /* 0x00 */
    Vec4 mVectors[2];               /* 0x40  for each bone a rotation (quaternion) and a place added to the skeleton's; in a block only
                                     *       those that mKind has */
} BonePose;

/* A bone's two of mVectors, in a pose that has both. */
typedef struct PosedBone {
    Vec4 mRotation;                 /* 0x00 */
    Vec4 mPlace;                    /* 0x10 */
} PosedBone;
CHECK_SIZEOF(PosedBone, 0x20);

typedef struct SkeletonBone {
    u8 x00_[4];
    s32 mParent;                    /* 0x04 */
    u8 x08_[0xC];
    Vec mPlace;                     /* 0x14 */
    u8 x20_[0x20];
} SkeletonBone;
CHECK_SIZEOF(SkeletonBone, 0x40);

typedef struct Skeleton {
    u8 x00_[0x38];
    SkeletonBone mBones[1];         /* 0x38 */
} Skeleton;

typedef struct PosedFigure {
    u8 x00_[0x4C];
    Skeleton* mSkeleton;            /* 0x4C */
    u8 x50_[0x80];
    s32 mBuffer;                    /* 0xD0  which mMatrices */
    Matrix* mMatrices[2];           /* 0xD4 */
} PosedFigure;
CHECK_OFFSETOF(PosedFigure, mMatrices, 0xD4);

BonePose* StreamedPoseFind(s32 name);                       /* 7F01ADF4  NULL: none */
void StreamedPoseApply(s32 name, PosedFigure* figure);      /* 7F01AE5C */
s32 MotionStreamInit(void);                                 /* 7F01ADC4 */

#endif
