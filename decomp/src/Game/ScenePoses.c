#include "Engine/Memory.h"
#include "Game/Scene.h"

/* The figures' poses in a cutscene: unpacked and kept for the figures to ask for. What a block leaves out stays from the frame before.
   Game/MotionStream.c does nearly the same. */

typedef struct PackedPose {
    s32 mName;                      /* 0x0 */
    u16 mHas;                       /* 0x4  1: the figure's place, 2: its angles */
    u8 mFirst;                      /* 0x6 */
    u8 mCount;                      /* 0x7 */
    u16 mOffset;                    /* 0x8  of its numbers in the block */
} PackedPose;
CHECK_SIZEOF(PackedPose, 0xC);

typedef struct PackedPoses {
    s32 mKind, mSize, mName, mIsRead;
    s32 mCount;                     /* 0x10 */
    s32 x14_[3];
    PackedPose mPoses[1];           /* 0x20 */
} PackedPoses;

/* where the search for a figure's poses has got */
static ScenePoseEntry* sNext;       /* 805734F8 */
static s32 sLeft;                   /* 805734FC */
static s32 sName;                   /* 80573500 */

static void TakePose(Scene* scene, const BonePose* from);
static void TakePacked(Scene* scene, const PackedPose* from, const s16* at);
static const s16* TakeAngles(Angles* to, const s16* from);
static const s16* TakePlace(Vec4* to, const s16* from);

/* The next number of a bone, unless it is left out. */
#define SMALL(bit, to)                                                                          \
    if (!(flags & (bit))) {                                                                     \
        to = *at++ / 16383.0f;                                                                  \
    }
#define HALF(bit, to)                                                                           \
    if (!(flags & (bit))) {                                                                     \
        to = HalfToFloat(*at);                                                                  \
        at++;                                                                                   \
    }
#define UNPACK_BONES(bone, count)                                                               \
    head = *from;                                                                               \
    left = *from & 0xFF;                                                                        \
    for (i = 0; i < (count); i++) {                                                             \
        s16 flags = head;                                                                       \
        at = from + 1;                                                                          \
                                                                                                \
        SMALL(0x100, bone->mRotation.x)                                                             \
        SMALL(0x200, bone->mRotation.y)                                                             \
        SMALL(0x400, bone->mRotation.z)                                                             \
        SMALL(0x800, bone->mRotation.w)                                                             \
        HALF(0x1000, bone->mPlace.x)                                                            \
        HALF(0x2000, bone->mPlace.y)                                                            \
        HALF(0x4000, bone->mPlace.z)                                                            \
        left--;                                                                                 \
        bone++;                                                                                 \
        if (left <= 0) {                                                                        \
            from = at;                                                                          \
            head = *from;                                                                       \
            left = *from & 0xFF;                                                                \
        }                                                                                       \
    }

void SceneReadPose(Scene* scene, SceneBlock* block) {
    TakePose(scene, (BonePose*)block);
}

void SceneReadPackedPoses(Scene* scene, SceneBlock* block) {
    PackedPoses* poses = (PackedPoses*)block;
    s32 i;
    PackedPose* pose = poses->mPoses;

    for (i = 0; i < poses->mCount; pose++, i++) {
        TakePacked(scene, pose, (s16*)((u8*)poses + pose->mOffset));
    }
}

BonePose* fn_7F198874(s32 name) {
    Scene* scene = fn_7F197F08();
    ScenePoseEntry* entry;
    s32 i;

    if (scene == NULL) {
        return NULL;
    }
    entry = scene->mPoses;
    for (i = scene->mPoseCount; i > 0; entry++, i--) {
        if (entry->mName == name) {
            sName = name;
            sLeft = i - 1;
            sNext = entry + 1;
            return entry->mPose;
        }
    }
    return NULL;
}

BonePose* fn_7F198908(void) {
    ScenePoseEntry* entry;
    s32 i;
    s32 name;

    name = sName;
    entry = sNext;
    i = sLeft;

    for (; i > 0; entry++, i--) {
        if (entry->mName == name) {
            sName = name;
            sLeft = i - 1;
            sNext = entry + 1;
            return entry->mPose;
        }
    }
    return NULL;
}

static void TakePose(Scene* scene, const BonePose* block) {
    const Vec4 none = {0.0f, 0.0f, 0.0f, 1.0f};
    BonePose* pose = NULL;
    s32 i;

    for (i = 0; i < scene->mPoseCount; i++) {
        if (scene->mPoses[i].mName == block->mHead.mName) {
            pose = scene->mPoses[i].mPose;
            break;
        }
    }
    if (pose == NULL) {
        s32 size = sizeof(BonePoseHead) + block->mHead.mBones * sizeof(Vec4);
        ScenePoseEntry* entry;

        size += block->mHead.mBones * sizeof(Vec4);
        pose = GV_AllocMemory(size);
        pose->mHead = block->mHead;
        pose->mHead.mSize = size;
        pose->mHead.mKind = kPoseTurns | kPosePlaces;
        for (i = 0; i < block->mHead.mBones * 2; i++) {
            pose->mVectors[i] = none;
        }
        entry = &scene->mPoses[scene->mPoseCount++];
        entry->mName = pose->mHead.mName;
        entry->mPose = pose;
    }
    if (block->mHead.mKind != kPosePacked) {
        const Vec4* source = block->mVectors;
        Vec4* to = pose->mVectors;

        pose->mHead.mPlace = block->mHead.mPlace;
        pose->mHead.mAngles = block->mHead.mAngles;
        for (i = 0; i < block->mHead.mBones; i++) {
            if (block->mHead.mKind & kPoseTurns) {
                *to++ = *source++;
            }
            if (block->mHead.mKind & kPosePlaces) {
                *to++ = *source++;
            }
        }
    } else {
        PosedBone* bone = (PosedBone*)pose->mVectors;
        const s16* from = (const s16*)block->mVectors;
        s32 head; const s16* at; s32 left;

        pose->mHead.mPlace = block->mHead.mPlace;
        pose->mHead.mAngles = block->mHead.mAngles;
        UNPACK_BONES(bone, block->mHead.mBones)
    }
}

static void TakePacked(Scene* scene, const PackedPose* packed, const s16* data) {
    const Vec4 none = {0.0f, 0.0f, 0.0f, 1.0f};
    BonePose* pose = NULL;
    ScenePoseEntry* entry;
    s32 i;
    PosedBone* bone;
    const s16* from;
    s32 head; const s16* at; s32 left;
    const s16* numbers = data;

    for (i = 0; i < scene->mPoseCount; i++) {
        if (scene->mPoses[i].mName == packed->mName) {
            pose = scene->mPoses[i].mPose;
            break;
        }
    }
    if (pose == NULL) {
        s32 size;

        entry = &scene->mPoses[scene->mPoseCount++];
        size = sizeof(BonePoseHead) + packed->mCount * sizeof(Vec4);

        size += packed->mCount * sizeof(Vec4);
        pose = GV_AllocMemory(size);
        pose->mHead.mName = packed->mName;
        pose->mHead.x18_ = packed->mFirst;
        pose->mHead.mBones = packed->mCount;
        pose->mHead.mSize = size;
        pose->mHead.mKind = kPoseTurns | kPosePlaces;
        for (i = 0; i < packed->mCount * 2; i++) {
            pose->mVectors[i] = none;
        }
        entry->mName = pose->mHead.mName;
        entry->mPose = pose;
    }
    if (packed->mHas & 1) {
        numbers = TakePlace(&pose->mHead.mPlace, numbers);
    }
    if (packed->mHas & 2) {
        numbers = TakeAngles(&pose->mHead.mAngles, numbers);
    }
    from = numbers;
    bone = (PosedBone*)pose->mVectors;
    UNPACK_BONES(bone, packed->mCount)
}

/* These floats need not be aligned. */
#define COPY_HALF(n) ((u16*)to)[n] = ((const u16*)from)[n]

static const s16* TakeAngles(Angles* to, const s16* from) {
    COPY_HALF(0);
    COPY_HALF(1);
    COPY_HALF(2);
    COPY_HALF(3);
    return from + 4;
}

static const s16* TakePlace(Vec4* to, const s16* from) {
    COPY_HALF(0);
    COPY_HALF(1);
    COPY_HALF(2);
    COPY_HALF(3);
    COPY_HALF(4);
    COPY_HALF(5);
    COPY_HALF(6);
    COPY_HALF(7);
    return from + 8;
}
