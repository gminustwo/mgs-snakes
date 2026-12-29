#ifndef GAME_BODY_H
#define GAME_BODY_H

#include "Engine/Object.h"
#include "Game/Motion.h"

/* What casts a body's shadow, where it isn't the object itself: posed like it. Only what is used here is known. */
typedef struct BodyShadow {
    s32 x00_;
    Matrix mMatrix;                 /* 0x04 */
    Matrix* mParent;                /* 0x44 */
    Lighting* mLight;                /* 0x48 */
    struct Skeleton* mSkeleton;     /* 0x4C  Game/MotionStream.h */
    s32 mFlags;                     /* 0x50 */
    u8 x54_[4];
    void* mTextures;                /* 0x58 */
    u8 x5c_[0x6C];
    s32 mBoneCount;                 /* 0xC8 */
    u8 xcc_[4];
    s32 mBuffer;                    /* 0xD0  which mMatrices, 0 or 1 */
    Matrix* mMatrices[2];           /* 0xD4  of each bone, as the skin wants them */
} BodyShadow;
CHECK_OFFSETOF(BodyShadow, mBuffer, 0xD0);

/* An object with its model, and the motion it plays if it has one. */
typedef struct Body {
    Object* mObject;                /* 0x00 */
    Motion* mMotion;                /* 0x04 */
    Vec4* mStep;                    /* 0x08  where the motion's steps are added up, or NULL */
    f32 mHeight;                    /* 0x0C  the motion's */
    u8 x10_[0x10];
    BodyShadow* mShadow;            /* 0x20  or NULL */
    s32 mFlags;                     /* 0x24  1: leaves mStep alone */
    s32 mTextureSet;                /* 0x28 */
} Body;
CHECK_SIZEOF(Body, 0x2C);

void fn_7F04272C(Body* body, s32 name, s32 flags);                        /* sets it up */
void fn_7F0427FC(Body* body);                                             /* its frame */
void fn_7F04291C(Body* body);                                             /* its frame in two halves: the motion goes on, */
void fn_7F0429C4(Body* body);                                             /* the object takes the pose */
void fn_7F042AAC(Body* body);                                             /* its end */
void fn_7F042B20(Body* body, Lighting* light);                            /* what it is lit by; not copied */
void fn_7F042B6C(Body* body, Vec4* step);                                 /* sets mStep */
void fn_7F042B74(Body* body, Body* parent, s32 part);                     /* hangs it on a part of another one */
void fn_7F042C1C(Body* body, void* turns);                                /* angles for its bones, on top of the motion's */
void BodyNothing(Body* body, s32 name, s32 flags);                        /* 7F042C28  does nothing, but is told a model and flags */
void fn_7F042C2C(Body* body, s32 layers, s32 name, s32 flags);            /* gives it motions */
void fn_7F042C94(Body* body, s32 layer, s32 number, s32 r6, u64 bones, s32 frames);   /* begins one, -1: stops it. Frames: to get there */

#endif
