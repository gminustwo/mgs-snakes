#ifndef GAME_MOTION_H
#define GAME_MOTION_H

#include "Engine/Object.h"

/* The motions of an object with bones. Several can play at once, each in a layer that moves some of the bones. */

/* One motion as its file has it: how the bones turn, how the whole figure moves, and more, each packed bit by bit from an s16 of its own on. */
typedef struct MotionData {
    s32 mName;                      /* 0x00  a guess */
    s32 mFlags;                     /* 0x04  kMotionHas.. */
    s32 mUnit;                      /* 0x08  the time that a step of 1 takes: 5 for a frame */
    s32 mSteps;                     /* 0x0C  its length in units */
    u16* mShorts;                   /* 0x10  the packed numbers, counted from here in the file. All the places below are in it */
    u8 x14_[4];
    s32 mBoneCount;                 /* 0x18 */
    s32 mSecondAt;                  /* 0x1C */
    s32 mPathAt;                    /* 0x20 */
    u8 x24_[4];
    s32 mFootAt;                    /* 0x28 */
    s32 mBonesAt[1];                /* 0x2C  mBoneCount for the turns, as many again for the moves */
} MotionData;
CHECK_OFFSETOF(MotionData, mBonesAt, 0x2C);

enum {
    kMotionHasPath = 1,             /* MotionPath */
    kMotionHasTurns = 2,
    kMotionHasFoot = 4,
    kMotionHasSecond = 0x10,
    kMotionHasCurve = 0x20,         /* MotionCurve */
    kMotionHasMoves = 0x40,
    kMotionKind = 0xFF0000,         /* 0x10000: the second bone's turn isn't seen from the first (a guess) */
    kMotionFile = 0x6152414D        /* MotionFile.mMagic */
};

/* Several of them. */
typedef struct MotionFile {
    s32 mMagic;                     /* 0x00 */
    s32 mBoneCount;                 /* 0x04 */
    s32 mCount;                     /* 0x08 */
    s32 mDataAt;                    /* 0x0C */
    struct {
        MotionData* mData;          /* 0x0  counted from mDataAt in the file */
        s32 mName;                  /* 0x4  copied from there */
    } mMotions[1];                  /* 0x10 */
} MotionFile;

/* The players of the packed tracks. mTime is how far it is past the last key, mTotal the time at the next one. */

/* How the figure moves, in small whole steps. */
typedef struct MotionPath {
    Vec4 mMove;                     /* 0x00  in this frame; w is the height above the ground (a guess) */
    u16* mAt;                       /* 0x10 */
    s32 mBit;                       /* 0x14 */
    f32 mHeight;                    /* 0x18 */
    s8 mBits[3];                    /* 0x1C  how many a number has, for x, y and z */
    f32 mStep;                      /* 0x20 */
    f32 mTime;                      /* 0x24 */
    f32 mTotal;                     /* 0x28 */
    f32 mUnit;                      /* 0x2C */
} MotionPath;
CHECK_SIZEOF(MotionPath, 0x30);

/* The same along cubic curves. */
typedef struct MotionCurve {
    Vec4 mMove;                     /* 0x00 */
    Vec4 mFrom;                     /* 0x10 */
    Vec4 mLeaving;                  /* 0x20 */
    Vec4 mTo;                       /* 0x30 */
    Vec4 mArriving;                 /* 0x40 */
    Vec4 mLast;                     /* 0x50  where it was a frame ago */
    f32 mStep;                      /* 0x60 */
    f32 mTime;                      /* 0x64 */
    f32 mPart;                      /* 0x68  1 / mStep */
    f32 mUnit;                      /* 0x6C */
    f32 mTotal;                     /* 0x70 */
    f32 x74_;                       /* 0x74  1 / mUnit */
    u16* mAt;                       /* 0x78 */
    s32 mBit;                       /* 0x7C */
} MotionCurve;
CHECK_SIZEOF(MotionCurve, 0x80);

/* How far a bone moves, along cubic curves. */
typedef struct MotionBoneMove {
    Vec4 mMove;                     /* 0x00 */
    Vec4 mFrom;                     /* 0x10 */
    Vec4 mLeaving;                  /* 0x20 */
    Vec4 mTo;                       /* 0x30 */
    Vec4 mArriving;                 /* 0x40 */
    f32 mStep;                      /* 0x50 */
    f32 mTime;                      /* 0x54 */
    f32 mPart;                      /* 0x58 */
    f32 mUnit;                      /* 0x5C */
    f32 mTotal;                     /* 0x60 */
    f32 x64_;                       /* 0x64 */
    u16* mAt;                       /* 0x68  NULL: the motion has none */
    s32 mBit;                       /* 0x6C */
} MotionBoneMove;
CHECK_SIZEOF(MotionBoneMove, 0x70);

/* A second place that moves with the figure, in straight lines. */
typedef struct MotionSecond {
    Vec4 mMove;                     /* 0x00 */
    Vec4 mFrom;                     /* 0x10 */
    Vec4 mTo;                       /* 0x20 */
    Vec4 mLast;                     /* 0x30 */
    u16* mAt;                       /* 0x40 */
    s32 mBit;                       /* 0x44 */
    f32 mStep;                      /* 0x48 */
    f32 mTime;                      /* 0x4C */
    f32 mPart;                      /* 0x50 */
    f32 mUnit;                      /* 0x54 */
    f32 mTotal;                     /* 0x58 */
    u8 x5c_[4];
} MotionSecond;
CHECK_SIZEOF(MotionSecond, 0x60);

/* How a bone turns: quaternions, with one more for each that bends the way between them. */
typedef struct MotionTurn {
    Vec4 mFrom;                     /* 0x00 */
    Vec4 mFromBend;                 /* 0x10 */
    Vec4 mTo;                       /* 0x20 */
    Vec4 mToBend;                   /* 0x30 */
    u16* mAt;                       /* 0x40 */
    s32 mBit;                       /* 0x44 */
    f32 mStep;                      /* 0x48 */
    f32 mTime;                      /* 0x4C */
    f32 mPart;                      /* 0x50 */
    f32 mUnit;                      /* 0x54 */
    f32 mTotal;                     /* 0x58 */
    u8 x5c_[4];
} MotionTurn;
CHECK_SIZEOF(MotionTurn, 0x60);

/* Which part of the object stands still on the ground: the figure moves so that it does. */
typedef struct MotionFoot {
    Vec4 mPlace;                    /* 0x00  seen from the figure */
    u16* mAt;                       /* 0x10 */
    s32 mBit;                       /* 0x14 */
    s32 mPart;                      /* 0x18  -1: none */
    s32 mIsNew;                     /* 0x1C  mPlace isn't set yet */
    f32 mStep;                      /* 0x20 */
    f32 mTime;                      /* 0x24 */
    f32 mUnit;                      /* 0x28 */
    f32 mTotal;                     /* 0x2C */
} MotionFoot;
CHECK_SIZEOF(MotionFoot, 0x30);

typedef struct MotionLayer {
    s32 mNumber;                    /* 0x00  which motion plays, -1: none */
    MotionFile* mFile;              /* 0x04  the Motion's */
    MotionData* mData;              /* 0x08 */
    u16* mShorts;                   /* 0x0C  its */
    u32 mBones;                     /* 0x10  which bones it moves, the first 32 (a guess) */
    s32 x14_;                       /* 0x14  1 << bone: its turn isn't seen from the bone it hangs on (a guess) */
    u32 mFlags;                     /* 0x18  1; 2: it stands still (a guess); 4: it has come to its end */
    s32 mFrame;                     /* 0x1C */
    s32 x20_;                       /* 0x20  how many times it has come to its end */
    s32 mPassed;                    /* 0x24  the last frame that something waited for (a sound), see MotionPassed */
    f32 mLength;                    /* 0x28  mTime at its end (a guess) */
    f32 mUnit;                      /* 0x2C  the motion's */
    f32 mTime;                      /* 0x30 */
    f32 mSpeed;                     /* 0x34  how much of it goes by in a frame */
    f32 x38_;                       /* 0x38  1 / mLength */
    union {
        f32* x3c_;                  /* 0x3C  four numbers, the last a height */
        MotionPath* mPath;          /*       the same. mPath to mFoot: NULL in all but the first layer, unless kMotionManyPaths */
    };
    MotionCurve* mCurve;            /* 0x40 */
    union {
        f32* x44_;                  /* 0x44  the same */
        MotionSecond* mSecond;
    };
    MotionFoot* mFoot;              /* 0x48 */
    MotionTurn* mTurns;             /* 0x4C  for each bone */
    void* x50_;                     /* 0x50  0x60 bytes */
    MotionBoneMove* mMoves;         /* 0x54  for each bone, or NULL */
    Vec4* x58_;                     /* 0x58  the Motion's x2c_ */
    u8 x5c_[0xC];
} MotionLayer;
CHECK_SIZEOF(MotionLayer, 0x68);

typedef struct Motion {
    MotionFile* mFile;              /* 0x00  or NULL: each motion is a file */
    MotionLayer* mLayers;           /* 0x04 */
    s32 mLayerCount;                /* 0x08 */
    s32 mBoneCount;                 /* 0x0C */
    s32 mFlags;                     /* 0x10  kMotionMany.. */
    s32 mBlendTime;                 /* 0x14  until the pose is all the motion's */
    f32 mBlend;                     /* 0x18  how much of it is */
    f32 mBlendStep;                 /* 0x1C */
    s32 x20_;                       /* 0x20  2 while Snake's arms have a motion of their own, or 0 */
    s32 x24_;                       /* 0x24  1 << bone: it blends */
    s32 mTurnedBones;               /* 0x28  1 << bone: mTurns has one for it */
    Vec4* x2c_;                     /* 0x2C  a quaternion for each bone, nobody uses them */
    Vec4* mTurns;                   /* 0x30  a quaternion for each bone, on top of the motion */
    Vec4* mPose;                    /* 0x34  a quaternion for each bone: the pose of this frame */
    Vec4* x38_;                     /* 0x38  the same, where it blends from (a guess) */
    Vec4* mMoves;                   /* 0x3C  or NULL: how far each bone is moved */
    Vec4* x40_;                     /* 0x40  where they blend from */
    f32 x44_;                       /* 0x44  the same as mHeight when a motion begins */
    f32 mHeight;                    /* 0x48  of the first bone (a guess) */
    f32 x4c_, x50_;                 /* 0x4C  such a pair from MotionLayer.x44_ */
    struct MotionSounds* mSounds;   /* 0x54  or NULL */
    s8 x58_;                        /* 0x58  -1: its sounds are played as they are */
    s8 mStepSounds[2];              /* 0x59  a guess: which sound a step makes, see Game/LiquidEffects.c */
    u8 x5b_[1];
    s32 x5c_;                       /* 0x5C  a motion that has just begun turns the figure by this (a guess) */
    s32 mMap;                       /* 0x60  where its sounds are heard */
    s32 mStepLayer;                 /* 0x64  a guess: the layer whose steps count */
    u8 x68_[0xC];
    Vec4 mStep;                     /* 0x74  how far it went in this frame, y is something else */
    Vec4 mSecondStep;               /* 0x84  the same of the first layer's mSecond */
} Motion;
CHECK_SIZEOF(Motion, 0x94);

enum {                              /* Motion.mFlags */
    kMotionManyPaths = 1,           /* every layer moves the figure in its way, not the first one alone */
    kMotionMoves = 2,               /* bones are moved too */
    kMotionMirrorLow = 0x100,       /* left and right swapped: the legs (a guess), */
    kMotionMirrorHigh = 0x200,      /* the rest and the way */
    kMotionSkeleton = 0xF0000       /* which bones are left and right */
};
CHECK_OFFSETOF(Motion, mHeight, 0x48);
CHECK_OFFSETOF(Motion, mStep, 0x74);

struct BodyShadow;                  /* Game/Body.h */

MotionFile* MotionFileGet(s32 name);                                            /* 7F10F3FC  NULL: isn't there, or only one motion */
void fn_7F10F5E0(void);                                                         /* what loads the files 'm', 's', 'f' */
void fn_7F10F630(Vec4* to, const Vec4* from);                                   /* the sines */
void fn_7F10F68C(Vec4* to, const Vec4* from);                                   /* the cosines */
void fn_7F10F6E8(Vec4* to, const Vec4* sines, const Vec4* cosines);             /* and the angles again */
void fn_7F10F758(void);                                                         /* empty: around the work, for measuring it (a guess) */
void fn_7F10F75C(void);
Motion* fn_7F10F760(Object* object, s32 layers, s32 name, s32 flags);           /* makes one: the file 'o' of that name (a guess) */
void fn_7F10F9E8(Motion* motion, Object* object, struct BodyShadow* shadow);    /* the next frame */
void ObjectPose(Motion* motion, Object* object);                                /* 7F110178  the object takes the pose */
void fn_7F1103C8(Motion* motion, struct BodyShadow* shadow);                    /* and its shadow */
void fn_7F11073C(Motion* motion);                                               /* frees it */
void fn_7F110778(Motion* motion, s32 layer, s32 number, s32 r6, u64 bones);     /* another motion begins */
void fn_7F110AA0(Motion* motion, s32 layer);                                    /* a layer stops */
void fn_7F110BF4(Motion* motion, f32 speed);                                    /* of all its layers and more (a guess) */
void fn_7F110B00(Motion* motion, s32 frames, u64 bones);                        /* the last pose goes over into the new one */
void MotionSetSounds(Motion* motion, s32 map, s32 x58, s32 step1, s32 step2);  /* 7F110BD8  the ground, for its steps (a guess) */
f32 MotionStartHeight(Motion* motion, s32 number);                              /* 7F110CBC  where MotionCurve begins */
void MotionLayerSetFlag8(MotionLayer* layer, s32 on);                           /* 7F110C94 */

s32 fn_7F1738EC(MotionLayer* layer);                                            /* frames until the motion ends */
void fn_7F11383C(Vec4* to, const Vec4* from, const Vec4* goal, f32 part);      /* between two quaternions */

/* 1: once, when a motion has come to that frame. */
INLINE s32 MotionPassed(MotionLayer* layer, s32 frame) {
    if (layer->mPassed >= frame) {
        return 0;
    }
    if ((s32)layer->mTime >= frame) {
        layer->mPassed = frame;
        return 1;
    }
    return 0;
}

#endif
