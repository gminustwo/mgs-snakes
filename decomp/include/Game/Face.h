#ifndef GAME_FACE_H
#define GAME_FACE_H

#include "Game/Body.h"

/* The poses of a face: 32 bones of a figure, from the 21st on, moved from one pose to the next. That it is the face is a guess: the owner
 * (Game/Blink.h) starts one again and again after pauses of random length, as eyes blink. */

enum { kFaceBones = 32, kFaceFirst = 21 };

typedef struct FaceKey {
    u16 mTime;                      /* 0x0  0xFFFF: the end */
    u8 mPose;                       /* 0x2 */
    u8 x3_;
} FaceKey;

typedef struct FaceMotion {
    s32 x0_;
    s32 mLength;                    /* 0x4 */
    FaceKey* mKeys;                 /* 0x8 */
    s32 xc_;
} FaceMotion;
CHECK_SIZEOF(FaceMotion, 0x10);

/* A Vec4 as it is copied fastest. */
typedef struct FaceVec {
    f64 a, b;
} FaceVec;

typedef struct FaceBone {
    FaceVec mPlace;                 /* 0x00 */
    FaceVec mTurn;                  /* 0x10  a quaternion */
} FaceBone;

/* The file 'f' (Game/Motion.c makes its addresses). */
typedef struct FacePoses {
    s32 mMagic;                     /* 0x00  0xB1E4D3 */
    s32 x04_;
    s32 mBoneCount;                 /* 0x08 */
    u8 x0c_[0xC];
    s32 mCount;                     /* 0x18 */
    u8 x1c_[4];
    FaceBone* mPoses;               /* 0x20  mBoneCount for each */
    u8 x24_[4];
    FaceMotion* mMotions;           /* 0x28 */
} FacePoses;

typedef struct FaceShape {
    Vec4 mPlaces[kFaceBones];       /* 0x000  added to the skeleton's */
    Vec4 mTurns[kFaceBones];        /* 0x200 */
} FaceShape;

typedef struct Face {
    FacePoses* mFile;               /* 0x000 */
    s32 mNumber;                    /* 0x004  the motion that plays, -1: none */
    s32 mFlags;                     /* 0x008  1: it plays */
    FaceKey* mKey;                  /* 0x00C  where it goes to */
    f32 mTime;                      /* 0x010 */
    f32 mLength;                    /* 0x014 */
    f32 mStart, mEnd;               /* 0x018  of the way to this key */
    f32 mPart;                      /* 0x020  1 / (mEnd - mStart) */
    u8 x024_[0xC];
    FaceShape mFrom;                /* 0x030 */
    FaceShape mTo;                  /* 0x430 */
    FaceShape mNow;                 /* 0x830 */
} Face;
CHECK_SIZEOF(Face, 0xC30);

void FaceInit(Face* face, s32 name, s32 r5);        /* 7F10EA4C  the file 'f' of that name. r5 is not used */
void FaceBegin(Face* face, s32 number);             /* 7F10EB84  a motion; -1: none */
void FaceNext(Face* face);                          /* 7F10ECCC  the next frame */
void FacePlace(BodyShadow* figure, Face* face);     /* 7F10EE28  the figure's bones take the pose */

#endif
