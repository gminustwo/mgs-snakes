#include "Engine/Memory.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Transform.h"
#include "Game/MotionPoses.h"
#include "Runtime/String.h"

/* All poses of a file of motions: a body plays each of them to its end once, and what it does is copied frame by frame. */

static s32 MotionsCount(s32 name, s32* count, s32* frames) {
    MotionFile* file = MotionFileGet(name);
    s32 i;

    if (file == NULL) {
        return -1;
    }
    *count = file->mCount;
    *frames = 0;
    for (i = 0; i < *count; i++) {
        *frames += file->mMotions[i].mData->mSteps;
    }
    return 0;
}

s32 MotionPosesInit(MotionPoses* poses, s32 motions, s32 model) {
    s32 count = 0;
    s32 frames = 0;
    s32 i;
    s32 start;
    Body* player;
    Pose* pose;
    Vec4* bodyStep;
    u16* height;
    Vec4* step;
    s32 left;
    Body* body;

    if (MotionsCount(motions, &count, &frames) == -1) {
        MotionPosesEnd(poses);
        return -1;
    }
    poses->mCount = count;
    if ((poses->mBodies = GV_AllocMemory(count * sizeof(Body))) == NULL) {
        MotionPosesEnd(poses);
        return -1;
    }
    MemClear(poses->mBodies, count * sizeof(Body));
    if ((poses->mBodySteps = GV_AllocMemory(count * sizeof(Vec4))) == NULL) {
        MotionPosesEnd(poses);
        return -1;
    }
    body = poses->mBodies;
    step = poses->mBodySteps;
    for (i = 0; i < count; i++) {
        fn_7F04272C(body, model, 0x22);
        fn_7F042C2C(body, 0, motions, 0x10000);
        fn_7F042B6C(body, step);
        body->mObject->mFlags |= 0x3000;
        if (body->mMotion->mSounds != NULL) {
            GV_FreeMemory(body->mMotion->mSounds);
            body->mMotion->mSounds = NULL;
        }
        body++;
        step++;
    }
    if ((poses->mStarts = GV_AllocMemory(count * sizeof(s16))) == NULL) {
        MotionPosesEnd(poses);
        return -1;
    }
    MemClear(poses->mStarts, count * sizeof(s16));
    if ((poses->mFrames = GV_AllocMemory(count * sizeof(s16))) == NULL) {
        MotionPosesEnd(poses);
        return -1;
    }
    MemClear(poses->mFrames, count * sizeof(s16));
    if ((poses->mHeights = GV_AllocMemory(frames * sizeof(u16))) == NULL) {
        MotionPosesEnd(poses);
        return -1;
    }
    MemClear(poses->mHeights, frames * sizeof(u16));
    if ((poses->mPoses = GV_AllocMemory(frames * sizeof(Pose))) == NULL) {
        MotionPosesEnd(poses);
        return -1;
    }
    MemClear(poses->mPoses, frames * sizeof(Pose));
    if ((poses->mSteps = GV_AllocMemory(frames * sizeof(Vec4))) == NULL) {
        MotionPosesEnd(poses);
        return -1;
    }
    MemClear(poses->mSteps, frames * sizeof(Vec4));
    if ((poses->mMixed = GV_AllocMemory(frames * sizeof(Pose))) == NULL) {
        MotionPosesEnd(poses);
        return -1;
    }
    MemClear(poses->mMixed, frames * sizeof(Pose));
    pose = poses->mPoses;
    bodyStep = poses->mSteps;
    height = poses->mHeights;
    start = 0;
    player = poses->mBodies;
    TransformSet(&kIdentity);
    for (i = 0; i < count; i++) {
        poses->mStarts[i] = start;
        fn_7F042C94(player, 0, i, 0, 0xFFFF, 0);
        left = player->mMotion->mLayers->mData->mSteps;
        poses->mFrames[i] = left;
        start += left;
        while (left-- > 0) {
            TransformSet(&kIdentity);
            fn_7F0427FC(player);
            memcpy(pose, player->mMotion->mPose, sizeof(Pose));
            memcpy(bodyStep, player->mStep, sizeof(Vec4));
            pose++;
            bodyStep++;
            *height++ = player->mHeight;
        }
        player++;
    }
    return 0;
}

void MotionPosesEnd(MotionPoses* poses) {
    s32 i;

    for (i = 0; i < poses->mCount; i++) {
        fn_7F042AAC(&poses->mBodies[i]);
    }
    if (poses->mBodies != NULL) {
        GV_FreeMemory(poses->mBodies);
    }
    if (poses->mBodySteps != NULL) {
        GV_FreeMemory(poses->mBodySteps);
    }
    if (poses->mStarts != NULL) {
        GV_FreeMemory(poses->mStarts);
    }
    if (poses->mFrames != NULL) {
        GV_FreeMemory(poses->mFrames);
    }
    if (poses->mHeights != NULL) {
        GV_FreeMemory(poses->mHeights);
    }
    if (poses->mPoses != NULL) {
        GV_FreeMemory(poses->mPoses);
    }
    if (poses->mSteps != NULL) {
        GV_FreeMemory(poses->mSteps);
    }
    if (poses->mMixed != NULL) {
        GV_FreeMemory(poses->mMixed);
    }
}
