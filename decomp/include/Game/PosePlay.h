#ifndef GAME_POSEPLAY_H
#define GAME_POSEPLAY_H

#include "Game/Body.h"
#include "Game/MotionPoses.h"

/* What plays one of the motions of a MotionPoses. */

enum { kPosePlays = 0, kPoseLast = 1, kPoseWraps = 2 };     /* PosePlay.mState: in the middle, before its last frame, it began again */

typedef struct PosePlay {
    s32 mMotion;                    /* 0x00 */
    Vec4* mPose;                    /* 0x04 */
    s32 mState;                     /* 0x08 */
    s32 mTurns;                     /* 0x0C  how often it was played to its end */
    f32 mFrame;                     /* 0x10 */
    f32 mSpeed;                     /* 0x14  frames of the motion for one of the game */
    s32 mMixLeft;                   /* 0x18  frames until only the new motion is seen, */
    s32 mMixFrames;                 /* 0x1C  of so many */
    f32 mMixPart;                   /* 0x20 */
    s32 x24_;                       /* 0x24  0 */
    s32 mBackward;                  /* 0x28 */
    s32 mBendX, mBendY;             /* 0x2C  the fourth bone is turned by these, */
    s32 mGoalX, mGoalY;             /* 0x34  which go there */
    s16 mHeight;                    /* 0x3C */
    Body* mBody;                    /* 0x40 */
    MotionPoses* mMotions;          /* 0x44 */
} PosePlay;
CHECK_SIZEOF(PosePlay, 0x48);

void PosePlayStart(PosePlay* play, s32 motion, s32 frames);                             /* 7F35033C  frames: to go over into it */
void PoseApply(void* unused, Object* object, Vec4* pose);                               /* 7F3505C8  the object's parts take it */
void PosePlaySetSpeed(PosePlay* play, f32 speed);                                       /* 7F35070C */
s32 PosePlayIsLast(PosePlay* play);                                                     /* 7F350714 */
void PosePlayUpdate(PosePlay* play);                                                    /* 7F350728 */
void PosePlaySkip(PosePlay* play);                                                      /* 7F3508E0  a frame without a new pose */
void PosePlayInit(PosePlay* play, MotionPoses* motions, Body* body, s32 motion);        /* 7F3509AC */

#endif
