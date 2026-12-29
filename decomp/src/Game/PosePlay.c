#include "Engine/Ease.h"
#include "Engine/Matrix.h"
#include "Engine/Scratchpad.h"
#include "Game/AimTarget.h"
#include "Game/PosePlay.h"

enum { kStepFrames = 5 };           /* mMixLeft goes down by so many at once */

/* the scratchpad */
typedef struct PosePlayWork {
    u8 x000_[0x450];
    Vec4 mPoint;                    /* 0x450 */
    u8 x460_[0x40];
    Matrix mRoot;                   /* 0x4A0  mMatrices[-1]: the parent of the first part */
    Matrix mMatrices[1];            /* 0x4E0 */
} PosePlayWork;
CHECK_OFFSETOF(PosePlayWork, mMatrices, 0x4E0);

static Vec4* PosePlayFind(PosePlay* play) {
    s32 frame;
    MotionPoses* motions;

    motions = play->mMotions;
    if (motions->mFrames[play->mMotion] != 0) {
        frame = (s32)play->mFrame % motions->mFrames[play->mMotion];
    } else {
        frame = 0;
    }
    if (play->mBackward) {
        frame = motions->mFrames[play->mMotion] - frame;
    }
    return motions->mPoses[frame + motions->mStarts[play->mMotion]];
}

void PosePlayStart(PosePlay* play, s32 motion, s32 frames) {
    MotionPoses* motions = play->mMotions;

    play->mTurns = 0;
    play->mMotion = motion;
    play->mFrame = 0.0f;
    play->x24_ = 0;
    play->mMixLeft = frames;
    play->mMixFrames = frames;
    play->mMixPart = 0.0f;
    play->mBackward = 0;
    play->mState = 0;
    play->mHeight = motions->mHeights[motions->mStarts[play->mMotion]];
}

/* A quaternion between two, the short way round. */
static void TurnMix(Vec4* to, const Vec4* a, const Vec4* b, f32 part) {
    f32 bx, by, bz, bw, ax, ay, az, aw, rest;

    ax = a->x;
    ay = a->y;
    az = a->z;
    aw = a->w;
    bx = b->x;
    by = b->y;
    bz = b->z;
    bw = b->w;
    if (ax * bx + ay * by + az * bz + aw * bw < 0.0f) {
        bx = -bx;
        by = -by;
        bz = -bz;
        bw = -bw;
    }
    rest = 1.0f - part;
    bx = rest * ax + part * bx;
    by = rest * ay + part * by;
    bz = rest * az + part * bz;
    bw = rest * aw + part * bw;
    to->x = bx;
    to->y = by;
    to->z = bz;
    to->w = bw;
}

static Vec4* PosePlayMix(PosePlay* play) {
    MotionPoses* motions = play->mMotions;
    s32 i;
    Vec4* mixed;
    Vec4* pose = play->mPose;

    if (play->mMixLeft <= 0) {
        return pose;
    }
    mixed = *motions->mMixed;
    for (i = kPoseBones; i > 0; i--) {
        TurnMix(mixed, mixed, pose, play->mMixPart);
        pose++;
        mixed++;
    }
    if (play->mMixLeft != 0) {
        play->mMixPart += 5.0f / play->mMixFrames;
        if ((play->mMixLeft -= kStepFrames) <= 0) {
            play->mMixLeft = 0;
        }
    }
    return pose;
}

static Vec4* PosePlayBend(PosePlay* play) {
    Vec4* mixed;
    Vec4* pose;
    MotionPoses* motions;
    Vec4 turn;
    Angles angles;

    motions = play->mMotions;
    pose = play->mPose;
    if (play->mBendY == 0 && play->mGoalY == 0 && play->mBendX == 0 && play->mGoalX == 0) {
        return pose;
    }
    if (play->mGoalY != play->mBendY) {
        play->mBendY = EaseAngleBy8(play->mBendY, play->mGoalY);
    }
    if (play->mGoalX != play->mBendX) {
        play->mBendX = EaseAngleBy8(play->mBendX, play->mGoalX);
    }
    mixed = *motions->mMixed;
    angles.x = play->mBendX;
    angles.y = play->mBendY;
    angles.z = 0;
    AnglesToTurn(&angles, &turn);
    fn_7F113AB0(&mixed[3], &turn, &pose[3]);
    return *motions->mMixed;
}

void PoseApply(void* unused, Object* object, Vec4* pose) {
    PosePlayWork* work = (PosePlayWork*)gScratchpad;
    Vec4* turn;
    Matrix* matrix;
    ModelPart* bone;
    ObjectPart* part;
    Model* model;
    s32 i;

    if (object->mParent != NULL) {
        work->mRoot = *object->mParent;
    } else {
        work->mRoot = object->mMatrix;
    }
    model = object->mModel;
    turn = pose;
    matrix = work->mMatrices;
    part = object->mParts;
    work->mPoint.w = 1.0f;
    for (i = model->mSkeleton; i > 0; i--) {
        bone = part->mModel;
        fn_7F1139E4(turn, turn);
        fn_7F113430(matrix, turn);
        PSMTX44Concat(matrix, &work->mRoot, matrix);
        work->mPoint.x = bone->x20_.x;
        work->mPoint.y = bone->x20_.y;
        work->mPoint.z = bone->x20_.z;
        MatrixApply(&work->mMatrices[bone->mParent], &work->mPoint, &matrix->mRow[3]);
        part->mMatrix = *matrix;
        part++;
        matrix++;
        turn++;
    }
}

void PosePlaySetSpeed(PosePlay* play, f32 speed) {
    play->mSpeed = speed;
}

s32 PosePlayIsLast(PosePlay* play) {
    return play->mState == kPoseLast;
}

void PosePlayUpdate(PosePlay* play) {
    MotionPoses* motions = play->mMotions;
    u16* heights;
    s32 at;

    play->mPose = PosePlayFind(play);
    play->mPose = PosePlayMix(play);
    play->mPose = PosePlayBend(play);
    *play->mBody->mStep = motions->mSteps[(s32)play->mFrame + motions->mStarts[play->mMotion]];
    at = (s32)play->mFrame + motions->mStarts[play->mMotion];
    heights = motions->mHeights;
    play->mBody->mStep->y = heights[at];
    play->mHeight = heights[at];
    play->mFrame += play->mSpeed;
    play->mState = kPosePlays;
    if ((s32)play->mFrame >= motions->mFrames[play->mMotion]) {
        play->mState = kPoseWraps;
        play->mFrame = 0.0f;
        play->mTurns++;
    } else if ((s32)play->mFrame >= motions->mFrames[play->mMotion] - play->mSpeed) {
        play->mState = kPoseLast;
    } else {
        play->mState = kPosePlays;
    }
}

void PosePlaySkip(PosePlay* play) {
    MotionPoses* motions = play->mMotions;

    play->mFrame += play->mSpeed;
    if ((s32)play->mFrame >= motions->mFrames[play->mMotion]) {
        play->mState = kPoseWraps;
        play->mFrame = 0.0f;
        play->mTurns++;
    } else if ((s32)play->mFrame >= motions->mFrames[play->mMotion] - play->mSpeed) {
        play->mState = kPoseLast;
    } else {
        play->mState = kPosePlays;
    }
}

void PosePlayInit(PosePlay* play, MotionPoses* motions, Body* body, s32 motion) {
    play->mMotion = motion;
    play->mPose = motions->mPoses[motions->mStarts[play->mMotion]];
    play->mState = 0;
    play->mTurns = 0;
    play->mFrame = 0.0f;
    play->mSpeed = 1.0f;
    play->mMixLeft = 40;
    play->mMixFrames = 40;
    play->mMixPart = 0.0f;
    play->mBackward = 0;
    play->mBendX = 0;
    play->mBendY = 0;
    play->mGoalX = 0;
    play->mGoalY = 0;
    play->mBody = body;
    play->mMotions = motions;
}
