#include "Engine/Actor.h"
#include "Engine/Matrix.h"
#include "Engine/Memory.h"
#include "Game/Motion.h"
#include "Game/MotionStream.h"
#include "Game/Stream.h"

/* Movements of single bones (fingers and faces, a guess) that come from the disk along with speech or a scene. The blocks for the time
 * that has come are unpacked into poses, one for each figure; what draws the figure asks for its pose by name. */

enum { kMotionStreams = 2, kStreamedPoses = 8 };

typedef struct StreamedPose {
    s32 mName;                      /* 0x0 */
    s16 mIsBlended;                 /* 0x4  1: mNow goes to mNext in mSteps frames */
    s16 mSteps;                     /* 0x6 */
    BonePose* mNow;                 /* 0x8 */
    BonePose* mNext;                /* 0xC  in the same piece of memory */
} StreamedPose;
CHECK_SIZEOF(StreamedPose, 0x10);

typedef struct MotionStream {
    Actor mActor;                   /* 0x00 */
    s32 mKind;                      /* 0x30  of the blocks it takes */
    Stream* mStream;                /* 0x34 */
    s32 mSlot;                      /* 0x38 */
    s32 mCount;                     /* 0x3C */
    StreamedPose mPoses[kStreamedPoses];        /* 0x40 */
} MotionStream;
CHECK_SIZEOF(MotionStream, 0xC0);

typedef struct MotionKey {
    s32 mName;                      /* 0x0 */
    u8 x4_[2];
    u8 x6_;
    u8 mBones;                      /* 0x7 */
    u16 mOffset;                    /* 0x8  of its numbers */
    u16 mSteps;                     /* 0xA */
} MotionKey;
CHECK_SIZEOF(MotionKey, 0xC);

/* A block with movements that are blended: their numbers are behind the last key. */
typedef struct MotionBlock {
    s32 mType;                      /* 0x0 */
    s32 mSize;                      /* 0x4 */
    u8 x8_[4];
    s32 mCount;                     /* 0xC */
    MotionKey mKeys[1];             /* 0x10 */
} MotionBlock;

enum { kBlockPose = 5, kBlockKeys = 0x1000 };   /* the low half of a block's first word */



static MotionStream* sStreams[kMotionStreams] = {NULL, NULL};

static void MotionStreamAdd(MotionStream* self) {
    s32 i;

    for (i = 0; i < kMotionStreams; i++) {
        if (sStreams[i] == NULL) {
            sStreams[i] = self;
            self->mSlot = i;
            return;
        }
    }
}

static void MotionStreamRemove(MotionStream* self) {
    sStreams[self->mSlot] = NULL;
}

/* The next number of a bone, unless it is left out. */
#define SMALL(bit, to, most)                                                                    \
    if (!(flags & (bit))) {                                                                     \
        to = *at++ / most;                                                                      \
    }
#define HALF(bit, to)                                                                           \
    if (!(flags & (bit))) {                                                                     \
        to = HalfToFloat(*at);                                                                 \
        at++;                                                                                   \
    }
#define UNPACK_BONE(pose, most)                                                                 \
    SMALL(0x100, pose->mRotation.x, most)                                                       \
    SMALL(0x200, pose->mRotation.y, most)                                                       \
    SMALL(0x400, pose->mRotation.z, most)                                                       \
    SMALL(0x800, pose->mRotation.w, most)                                                       \
    HALF(0x1000, pose->mPlace.x)                                                                \
    HALF(0x2000, pose->mPlace.y)                                                                \
    HALF(0x4000, pose->mPlace.z)

static void MotionStreamTakeKey(MotionStream* self, const MotionBlock* block, const MotionKey* key, const s16* data) {
    s32 isNew;
    StreamedPose* pose;
    BonePose* next;
    s32 i, size;
    PosedBone* bone;
    const s16* from;
    s32 head; const s16* at; s32 left;
    const Vec4 none = {0.0f, 0.0f, 0.0f, 1.0f};

    isNew = 0;
    pose = NULL;
    next = NULL;
    for (i = 0; i < self->mCount; i++) {
        if (self->mPoses[i].mName == key->mName) {
            next = self->mPoses[i].mNext;
            pose = &self->mPoses[i];
            break;
        }
    }
    if (pose == NULL) {
        pose = &self->mPoses[self->mCount];
        isNew = 1;
        size = sizeof(BonePoseHead) + key->mBones * sizeof(Vec4);
        size += key->mBones * sizeof(Vec4);
        pose->mNow = GV_AllocMemory(size * 2);
        if (pose->mNow == NULL) {
            return;
        }
        pose->mNext = (BonePose*)((u8*)pose->mNow + size);
        self->mCount++;
        next = pose->mNext;
        next->mHead.mName = key->mName;
        next->mHead.mSize = size;
        next->mHead.mKind = 3;
        next->mHead.x18_ = key->x6_;
        next->mHead.mBones = key->mBones;
        next->mHead.mPlace = lbl_7F493220;
        next->mHead.mAngles = gNoAngles;
        pose->mNow->mHead.mPlace = lbl_7F493220;
        pose->mNow->mHead.mAngles = gNoAngles;
        for (i = 0; i < key->mBones * 2; i++) {
            next->mVectors[i] = none;
            pose->mNow->mVectors[i] = none;
        }
        pose->mName = next->mHead.mName;
        pose->mIsBlended = 1;
        pose->mNow->mHead = pose->mNext->mHead;
    }
    pose->mSteps = key->mSteps;
    if (isNew) {
        pose->mSteps = 1;
    }
    from = data;
    head = *from;
    left = *from & 0xFF;
    bone = (PosedBone*)next->mVectors;
    for (i = 0; i < key->mBones; i++) {
        s16 flags = head;
        at = from + 1;

        UNPACK_BONE(bone, 32767.0f)
        left--;
        bone++;
        if (left <= 0) {
            from = at;
            head = *from;
    left = *from & 0xFF;
        }
    }
}

static void MotionStreamTakePose(MotionStream* self, const BonePose* from) {
    const Vec4 none = {0.0f, 0.0f, 0.0f, 1.0f};
    BonePose* pose = NULL;
    s32 i;

    for (i = 0; i < self->mCount; i++) {
        if (self->mPoses[i].mName == from->mHead.mName) {
            pose = self->mPoses[i].mNow;
            break;
        }
    }
    if (pose == NULL) {
        s32 size = sizeof(BonePoseHead) + from->mHead.mBones * sizeof(Vec4);
        StreamedPose* added;

        size += from->mHead.mBones * sizeof(Vec4);
        pose = GV_AllocMemory(size);
        if (pose == NULL) {
            return;
        }
        pose->mHead = from->mHead;
        pose->mHead.mSize = size;
        pose->mHead.mKind = 3;
        for (i = 0; i < from->mHead.mBones * 2; i++) {
            pose->mVectors[i] = none;
        }
        added = &self->mPoses[self->mCount++];
        added->mName = pose->mHead.mName;
        added->mNow = pose;
        added->mIsBlended = 0;
        added->mSteps = 0;
    }
    if (from->mHead.mKind != 4) {
        const Vec4* source = from->mVectors;
        Vec4* to = pose->mVectors;

        pose->mHead.mPlace = from->mHead.mPlace;
        pose->mHead.mAngles = from->mHead.mAngles;
        for (i = 0; i < from->mHead.mBones; i++) {
            if (from->mHead.mKind & 1) {
                *to++ = *source++;
            }
            if (from->mHead.mKind & 2) {
                *to++ = *source++;
            }
        }
    } else {
        PosedBone* bone;
        const s16* data;
        s32 head;
        const s16* at;
        s32 left;

        pose->mHead.mPlace = from->mHead.mPlace;
        pose->mHead.mAngles = from->mHead.mAngles;
        data = (const s16*)from->mVectors;
        bone = (PosedBone*)pose->mVectors;
        head = *data;
        left = *data & 0xFF;
        for (i = 0; i < from->mHead.mBones; i++) {
            s16 flags = head;

            at = data + 1;
            UNPACK_BONE(bone, 16383.0f)
            left--;
            bone++;
            if (left <= 0) {
                data = at;
                head = *data;
                left = *data & 0xFF;
            }
        }
    }
}

static void MotionStreamBlend(MotionStream* self) {
    s32 i, k;
    StreamedPose* pose;

    for (i = 0, pose = self->mPoses; i < self->mCount; i++, pose++) {
        if (pose->mIsBlended && pose->mSteps) {
            BonePose* next = pose->mNext;
            PosedBone* goal = (PosedBone*)next->mVectors;
            PosedBone* bone = (PosedBone*)pose->mNow->mVectors;
            f32 part = 1.0f / pose->mSteps;

            for (k = 0; k < next->mHead.mBones; k++) {
                Vec4 rotation;

                fn_7F11383C(&rotation, &bone->mRotation, &goal->mRotation, part);
                fn_7F1139E4(&bone->mRotation, &rotation);
                fn_7F1156C8(&bone->mPlace, &goal->mPlace, &bone->mPlace, part);
                goal++;
                bone++;
            }
            pose->mSteps--;
        }
    }
}

static void MotionStreamUpdate(MotionStream* self) {
    u8* data;
    MotionBlock* at;
    MotionBlock* block;
    s32 i;
    MotionKey* key;

    for (;;) {
        block = fn_7F0FEA64(self->mStream->mBuffer, self->mKind);
        if (block != NULL) {
            if (((s32*)block)[-2] > self->mStream->mTime) {
                fn_7F0FEB80(self->mStream->mBuffer, block);
                break;
            }
            at = block;
            while ((at->mType & 0xFFFF) == kBlockPose) {
                MotionStreamTakePose(self, (BonePose*)at);
                at = (MotionBlock*)((u8*)at + at->mSize);
            }
            if ((at->mType & 0xFFFF) == kBlockKeys) {
                key = at->mKeys;
                data = (u8*)&at->mKeys[at->mCount];
                for (i = 0; i < at->mCount; i++, key++) {
                    MotionStreamTakeKey(self, at, key, (s16*)(data + key->mOffset));
                }
            }
            fn_7F0FEBD4(self->mStream->mBuffer, block);
        } else {
            if (self->mStream->mState >= 2) {
                ActorEnd(self);
            }
            break;
        }
    }
    MotionStreamBlend(self);
}

static void MotionStreamEnd(MotionStream* self) {
    s32 i;

    for (i = 0; i < self->mCount; i++) {
        GV_FreeMemory(self->mPoses[i].mNow);
    }
    MotionStreamRemove(self);
}

static void* NewMotionStream(Stream* stream, s32 kind) {
    MotionStream* self = ActorNew(1, 0x8000, sizeof(MotionStream), 0xF2);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)MotionStreamUpdate, (ActorFunc)MotionStreamEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mKind = kind;
        self->mStream = stream;
        MotionStreamAdd(self);
    }
    return self;
}

static StreamKind sKind = {NULL, 0, NewMotionStream};

s32 MotionStreamInit(void) {
    fn_7F018020(&sKind, 5);
    return 0;
}

BonePose* StreamedPoseFind(s32 name) {
    StreamedPose* pose;
    s32 left;
    s32 i;

    for (i = 0; i < kMotionStreams; i++) {
        MotionStream* stream = sStreams[i];
        if (stream != NULL) {
            pose = stream->mPoses;
            for (left = stream->mCount; left > 0; left--) {
                if (pose->mName == name) {
                    return pose->mNow;
                }
                pose++;
            }
        }
    }
    return NULL;
}

enum { kFirstPosedBone = 21, kPosedBones = 32 };

/* Puts the pose of that name on the last 32 bones of a figure; the matrices of the others are there already. */
void StreamedPoseApply(s32 name, PosedFigure* figure) {
    BonePose* pose = StreamedPoseFind(name);
    s32 i;
    Matrix* matrices;
    Matrix* matrix;
    SkeletonBone* bone;
    Vec4 back;

    if (pose == NULL) {
        return;
    }
    matrices = figure->mMatrices[figure->mBuffer];
    bone = &figure->mSkeleton->mBones[kFirstPosedBone];
    back.w = 1.0f;
    for (i = 0; i < kPosedBones; i++, bone++) {
        Vec4* rotation;
        Vec4* place;

        matrix = &matrices[i + kFirstPosedBone];
        rotation = &pose->mVectors[i * 2];
        place = &pose->mVectors[i * 2 + 1];
        fn_7F113430(matrix, rotation);
        matrix->mRow[3].x = bone->mPlace.x + place->x;
        matrix->mRow[3].y = bone->mPlace.y + place->y;
        matrix->mRow[3].z = bone->mPlace.z + place->z;
        PSMTX44Concat(matrix, &matrices[bone->mParent], matrix);
        back.x = -bone->mPlace.x;
        back.y = -bone->mPlace.y;
        back.z = -bone->mPlace.z;
        MatrixApply(matrix, &back, &matrix->mRow[3]);
    }
}
