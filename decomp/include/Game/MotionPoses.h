#ifndef GAME_MOTIONPOSES_H
#define GAME_MOTIONPOSES_H

#include "Game/Body.h"

/* Every pose of every motion in a file, worked out once: for things that there are many of (fish: a guess). */

enum { kPoseBones = 16 };

typedef Vec4 Pose[kPoseBones];      /* a quaternion for each bone */

typedef struct MotionPoses {
    s32 x0_;
    s32 mCount;                     /* 0x04  motions */
    u8 x8_[8];
    Body* mBodies;                  /* 0x10  one that plays each motion */
    u16* mStarts;                   /* 0x14  for each motion: which pose is its first */
    u16* mFrames;                   /* 0x18  and how many it has */
    Pose* mPoses;                   /* 0x1C */
    Vec4* mSteps;                   /* 0x20  for each pose: how far the body goes in that frame */
    Pose* mMixed;                   /* 0x24  as many again, all 0 here; PosePlay uses the first, for a pose that is mixed or bent */
    Vec4* mBodySteps;               /* 0x28  for each body */
    u16* mHeights;                  /* 0x2C  for each pose */
} MotionPoses;
CHECK_OFFSETOF(MotionPoses, mHeights, 0x2C);

s32 MotionPosesInit(MotionPoses* poses, s32 motions, s32 model);    /* 7F350AB0  names; -1: no such motions or no memory */
void MotionPosesEnd(MotionPoses* poses);                            /* 7F350E4C  frees all of it */

#endif
