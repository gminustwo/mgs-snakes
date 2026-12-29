#include "Engine/Math.h"
#include "Engine/Matrix.h"
#include "Engine/Memory.h"
#include "Engine/Resource.h"
#include "Engine/Scratchpad.h"
#include "Game/Body.h"
#include "Game/Limb.h"
#include "Game/MaterialSounds.h"
#include "Game/Motion.h"
#include "Game/MotionSounds.h"
#include "Game/MotionStream.h"
#include "Runtime/String.h"

/* Plays the motions of objects with bones. A motion is a set of tracks of packed numbers: a quaternion for each bone, how the whole
 * figure moves, which foot stands. Each layer unpacks its tracks key by key; a frame's pose is put together in the scratchpad. */

enum { kMotionBones = 128 };

typedef struct MotionWork {
    Vec4 mNone;                     /* 0x0000  no turn: the parent of the first bone, which is -1 */
    Vec4 mTurns[kMotionBones];      /* 0x0010 */
    Vec4 mMoves[kMotionBones];      /* 0x0810 */
    Vec4 mBetween[4];               /* 0x1010  two are used */
    Vec4 mPoint;                    /* 0x1050 */
    Matrix x1060_;                  /* 0x1060  not used here */
    Matrix mRoot;                   /* 0x10A0  the parent's of the first bone */
    Matrix mMatrices[1];            /* 0x10E0 */
} MotionWork;
CHECK_OFFSETOF(MotionWork, mMatrices, 0x10E0);

/* A Vec4 as it is copied fastest. */
typedef struct TwoDoubles { f64 a, b; } TwoDoubles;

/* Goes on by so many bits in a stream of shorts. */
#define SKIP(at, bit, count) \
    bit += count;            \
    at += bit / 16;          \
    bit &= 0xF

static u32 ReadBits(u16* at, s8 bit, s32 count);
static s32 ReadSigned(u16* at, s8 bit, s32 count);
static void MotionLayerBegin(MotionLayer* layer, MotionData* data, s32 time);
static void MotionLayerNext(MotionLayer* layer);
static void PathBegin(MotionLayer* layer, MotionData* data);
static void CurveBegin(MotionLayer* layer, MotionData* data);
static void SecondBegin(MotionLayer* layer, MotionData* data);
static void FootBegin(MotionLayer* layer, MotionData* data);
static void TurnsBegin(MotionLayer* layer, MotionData* data);
static void MovesBegin(MotionLayer* layer, MotionData* data);
static void PathNext(MotionLayer* layer, s32 isNew);
static void CurveNext(MotionLayer* layer, s32 isNew);
static void SecondNext(MotionLayer* layer, s32 isNew);
static void FootNext(MotionLayer* layer, s32 isNew);
static void MovesNext(MotionLayer* layer, s32 isNew);
static void MovesGet(MotionLayer* layer, s32 bones);
static void TurnsGet(MotionLayer* layer, s32 bones);
static void TurnsNext(MotionLayer* layer, s32 isNew);
static void TurnRead(MotionTurn* turn);
static u32 ReadMasked(u16* at, s8 bit, u32 mask);
static void ReadTurn(u16* at, s32 bit, Vec4* to);
static s32 ReadSignedMasked(u16* at, s8 bit, s32 count, u32 mask);
static void TurnTimes(Vec4* to, const Vec4* a, const Vec4* b);
static void MotionMirror(Vec4* turns, s32 flags);

MotionFile* MotionFileGet(s32 name) {
    MotionFile* file = ResourceGet(ResourceId(name, 'm'));

    if (file == NULL) {
        return NULL;
    }
    if (file->mMagic != kMotionFile) {
        return NULL;
    }
    return file;
}

static s32 MotionLoad(void* data, s32 id) {
    MotionFile* file = data;
    s32 i;

    if (id & 0x80000000) {
        return 1;
    }
    if (file->mMagic != kMotionFile) {
        ((MotionData*)file)->mShorts = (u16*)((u8*)file + (s32)((MotionData*)file)->mShorts);
        return 1;
    }
    for (i = 0; i < file->mCount; i++) {
        MotionData* motion = (MotionData*)((s32)file->mMotions[i].mData + (s32)file + file->mDataAt);

        file->mMotions[i].mData = motion;
        file->mMotions[i].mName = motion->mName;
        motion->mShorts = (u16*)((s32)motion->mShorts + (s32)motion);
    }
    return 1;
}

/* The sounds of a file of motions. */
typedef struct MotionSoundFile {
    s32 mMagic;                     /* 0x00  0x154F6 */
    s32 mCount;                     /* 0x04 */
    u8 x08_[0x18];
    struct MotionSoundEntry {
        s32 x0_;
        u8* mData;                  /* 0x4  in the file: counted from the end of this list */
        s32 x8_, xc_;
    } mSounds[1];                   /* 0x20 */
} MotionSoundFile;

static s32 MotionSoundsLoad(void* data, s32 id) {
    MotionSoundFile* file = data;
    struct MotionSoundEntry* entry;
    u8* base;
    s32 i;

    if (id & 0x80000000) {
        return 1;
    }
    if (file->mMagic == 0x154F6) {
        entry = file->mSounds;
        base = (u8*)&entry[file->mCount];
        for (i = 0; i < file->mCount; i++, entry++) {
            entry->mData = base + (s32)entry->mData;
        }
    }
    return 1;
}

/* Two kinds of files with the letter 'f' (poses of faces, a guess: see 7F10E9B0). */
typedef struct FaceFileEntry {
    s32 x0_, x4_;
    s32 x8_;                        /* 0x8  an address, counted from the file's start */
    s32 xc_;
} FaceFileEntry;

typedef struct FaceFile {
    s32 mMagic;                     /* 0x00  0xB1E4D3 */
    u8 x04_[0x14];
    s32 mCount;                     /* 0x18 */
    u8 x1c_[4];
    s32 x20_;                       /* 0x20  addresses, counted from the file's start */
    u8 x24_[4];
    FaceFileEntry* mEntries;            /* 0x28 */
} FaceFile;

typedef struct FaceFile2 {
    s32 mMagic;                     /* 0x00  0x8CD9D7 */
    s32 mCount;                     /* 0x04 */
    u8 x08_[4];
    s32 mDataAt;                    /* 0x0C */
    struct FaceEntry2 {
        s32 x0_;
        s32 x4_;                    /* 0x4  counted from mDataAt */
        s32 x8_, xc_;
    } mEntries[1];                  /* 0x10 */
} FaceFile2;

static s32 FaceLoad(void* data, s32 id) {
    s32 i;

    if (id & 0x80000000) {
        return 1;
    }
    if (*(s32*)data == 0xB1E4D3) {
        FaceFile* file = data;
        FaceFileEntry* entry;

        file->x20_ += (s32)file;
        file->mEntries = (FaceFileEntry*)((s32)file->mEntries + (s32)file);
        entry = file->mEntries;
        for (i = 0; i < file->mCount; i++, entry++) {
            entry->x8_ += (s32)file;
        }
    } else if (*(s32*)data == 0x8CD9D7) {
        FaceFile2* file = data;
        struct FaceEntry2* entry = file->mEntries;

        for (i = 0; i < file->mCount; i++, entry++) {
            entry->x4_ = entry->x4_ + (s32)file + file->mDataAt;
        }
    }
    return 1;
}

void fn_7F10F5E0(void) {
    ResourceSetLoader('m', MotionLoad);
    ResourceSetLoader('s', MotionSoundsLoad);
    ResourceSetLoader('f', FaceLoad);
    MaterialSoundsClear();
}

void fn_7F10F630(Vec4* to, const Vec4* from) {
    to->x = sinf(from->x);
    to->y = sinf(from->y);
    to->z = sinf(from->z);
    to->w = sinf(from->w);
}

void fn_7F10F68C(Vec4* to, const Vec4* from) {
    to->x = cosf(from->x);
    to->y = cosf(from->y);
    to->z = cosf(from->z);
    to->w = cosf(from->w);
}

void fn_7F10F6E8(Vec4* to, const Vec4* sines, const Vec4* cosines) {
    to->x = Atan2F(sines->x, cosines->x);
    to->y = Atan2F(sines->y, cosines->y);
    to->z = Atan2F(sines->z, cosines->z);
    to->w = Atan2F(sines->w, cosines->w);
}

void fn_7F10F758(void) {
}

void fn_7F10F75C(void) {
}

/* All in one piece of memory: the tracks behind the layers, and the arrays for the bones between them. */
Motion* fn_7F10F760(Object* object, s32 layers, s32 name, s32 flags) {
    MotionFile* file;
    s32 used;
    Motion* motion;
    s32 bones, size, i;

    file = MotionFileGet(name);
    if (file == NULL) {
        return NULL;
    }
    bones = file->mBoneCount;
    size = sizeof(Motion) + sizeof(MotionLayer) * layers + sizeof(MotionPath) * layers + sizeof(MotionCurve) * layers
        + sizeof(MotionSecond) * layers + sizeof(MotionFoot) * layers + sizeof(MotionTurn) * layers + sizeof(MotionTurn) * bones * layers
        + sizeof(Vec4) * 4 * bones;
    if (flags & kMotionMoves) {
        size += layers * (bones * sizeof(MotionBoneMove));
        size += bones * (2 * sizeof(Vec4));
    }
    motion = GV_AllocMemory(size);
    if (motion == NULL) {
        return NULL;
    }
    MemClear(motion, size);
    used = sizeof(Motion);
    motion->mLayers = (MotionLayer*)((u8*)motion + used);
    used += layers * sizeof(MotionLayer);
    motion->x2c_ = (Vec4*)((u8*)motion + used);
    used += bones * sizeof(Vec4);
    motion->mTurns = (Vec4*)((u8*)motion + used);
    used += bones * sizeof(Vec4);
    motion->mPose = (Vec4*)((u8*)motion + used);
    used += bones * sizeof(Vec4);
    motion->x38_ = (Vec4*)((u8*)motion + used);
    used += bones * sizeof(Vec4);
    if (flags & kMotionMoves) {
        motion->mMoves = (Vec4*)((u8*)motion + used);
        used += bones * sizeof(Vec4);
        motion->x40_ = (Vec4*)((u8*)motion + used);
        used += bones * sizeof(Vec4);
    }
    motion->mFile = file;
    motion->mLayerCount = layers;
    motion->mBoneCount = bones;
    motion->mFlags = flags;
    for (i = 0; i < layers; i++) {
        if (i == 0 || flags & kMotionManyPaths) {
            motion->mLayers[i].mPath = (MotionPath*)((u8*)motion + used);
            used += sizeof(MotionPath);
            motion->mLayers[i].mCurve = (MotionCurve*)((u8*)motion + used);
            used += sizeof(MotionCurve);
            motion->mLayers[i].mSecond = (MotionSecond*)((u8*)motion + used);
            used += sizeof(MotionSecond);
            motion->mLayers[i].mFoot = (MotionFoot*)((u8*)motion + used);
            used += sizeof(MotionFoot);
            motion->mLayers[i].x50_ = (u8*)motion + used;
            used += 0x60;
        }
        motion->mLayers[i].mFile = motion->mFile;
        motion->mLayers[i].mTurns = (MotionTurn*)((u8*)motion + used);
        used += bones * sizeof(MotionTurn);
        motion->mLayers[i].x58_ = motion->x2c_;
        motion->mLayers[i].mNumber = -1;
        motion->mLayers[i].mSpeed = 5.0f;
        MotionLayerSetFlag8(&motion->mLayers[i], 1);
        if (flags & kMotionMoves) {
            motion->mLayers[i].mMoves = (MotionBoneMove*)((u8*)motion + used);
            used += bones * sizeof(MotionBoneMove);
        }
    }
    if (object != NULL) {
        motion->mSounds = fn_7F10E19C(layers, name, 0);
        motion->x58_ = -1;
        if (motion->mSounds != NULL) {
            motion->mSounds->mObject = object;
        }
    }
    return motion;
}

void fn_7F10F9E8(Motion* motion, Object* object, struct BodyShadow* shadow) {
    MotionWork* work = (MotionWork*)gScratchpad;
    s32 part;
    MotionLayer* layer;
    Model* model;
    s32 n;
    s32 stepLayer;
    s32 isLoose;
    s32 blends;
    ModelPart* joint;
    Skeleton* skeleton;
    s32 loose;
    Matrix matrix;
    static const Vec4 kNone = {0.0f, 0.0f, 0.0f, 1.0f};
    s32 i;
    ModelPart* bone;
    s32 m;
    s32 count;
    Vec4 way;
    s32 turned;
    s32 left;
    s32 rest;
    MotionFoot* foot;

    if (motion == NULL) {
        return;
    }
    stepLayer = 0;
    if (motion->mFlags & kMotionManyPaths) {
        stepLayer = motion->mStepLayer;
    }
    fn_7F10F758();
    {
        MotionLayer* layer;

        left = -1;
        loose = 0;
        layer = &motion->mLayers[motion->mLayerCount - 1];
        fn_7F10F75C();
        for (rest = motion->mLayerCount; rest > 0; rest--) {
            if (layer->mFlags & 0x80000000) {
                TurnsGet(layer, left & layer->mBones);
                loose |= layer->x14_ & (left & layer->mBones);
                left &= ~layer->mBones;
            }
            layer--;
        }
    }
    motion->mLayers[stepLayer].mPath->mMove.x = 0.0f;
    motion->mLayers[stepLayer].mPath->mMove.y = 0.0f;
    motion->mLayers[stepLayer].mPath->mMove.z = 0.0f;
    {
        layer = motion->mLayers;
        for (count = motion->mLayerCount; count > 0; count--) {
            MotionLayerNext(layer);
            layer++;
        }
    }
    if (motion->mFlags & kMotionMoves) {
        count = motion->mLayerCount;
        left = -1;
        loose = 0;
        layer = &motion->mLayers[count - 1];
        for (; count > 0; count--) {
            if (layer->mFlags & 0x80000000) {
                MovesGet(layer, left & layer->mBones);
                loose |= layer->x14_ & (left & layer->mBones);
                left &= ~layer->mBones;
            }
            layer--;
        }
    }
    if (shadow != NULL) {
        Vec4* turn;
        SkeletonBone* bone;
        Vec4* more;
        s32 rest;

        skeleton = shadow->mSkeleton;
        rest = loose;
        turn = work->mTurns;
        bone = skeleton->mBones;
        work->mNone = kNone;
        more = motion->mTurns;
        turned = motion->mTurnedBones;
        for (m = shadow->mBoneCount; m > 0; m--) {
            isLoose = rest & 1;
            if (!isLoose) {
                TurnTimes(turn, &work->mTurns[bone->mParent], turn);
            }
            if (turned & 1) {
                if (!isLoose) {
                    fn_7F1139E4(turn, turn);
                }
                TurnTimes(turn, more, turn);
            }
            rest >>= 1;
            bone++;
            turn++;
            more++;
            turned >>= 1;
        }
    } else if (object != NULL) {
        Vec4* turn;
        ObjectPart* part;
        Vec4* more;
        s32 turned;
        s32 i;

        model = object->mModel;
        rest = loose;
        turn = work->mTurns;
        part = object->mParts;
        work->mNone = kNone;
        more = motion->mTurns;
        turned = motion->mTurnedBones;
        for (i = model->mTurnCount; i > 0; i--) {
            isLoose = rest & 1;
            bone = part->mModel;
            if (!isLoose) {
                TurnTimes(turn, &work->mTurns[bone->mParent], turn);
            }
            if (turned & 1) {
                if (!isLoose) {
                    fn_7F1139E4(turn, turn);
                }
                TurnTimes(turn, more, turn);
            }
            rest >>= 1;
            part++;
            turn++;
            more++;
            turned >>= 1;
        }
    }
    MotionMirror(work->mTurns, motion->mFlags);
    if (motion->mFlags & kMotionMirrorHigh) {
        motion->mLayers[stepLayer].mPath->mMove.x = -motion->mLayers[stepLayer].mPath->mMove.x;
    }
    {
        Vec4* from;
        Vec4* turn;

        blends = motion->x24_;
        turn = work->mTurns;
        from = motion->x38_;
        for (i = motion->mBoneCount; i > 0; i--) {
            if (blends & 1) {
                fn_7F1139E4(turn, turn);
                fn_7F11383C(turn, from, turn, motion->mBlend);
            }
            blends >>= 1;
            turn++;
            from++;
        }
    }
    if (motion->mFlags & kMotionMoves) {
        Vec4* from;
        Vec4* move;

        blends = motion->x24_;
        move = work->mMoves;
        from = motion->x40_;
        for (n = motion->mBoneCount; n > 0; n--) {
            if (blends & 1) {
                fn_7F1156C8(move, move, from, motion->mBlend);
            }
            blends >>= 1;
            move++;
            from++;
        }
    }
    if (object != NULL) {
        if (object->mParent != NULL) {
            work->mRoot = *object->mParent;
        } else {
            work->mRoot = object->mMatrix;
        }
    } else {
        work->mRoot = shadow->mMatrix;
    }
    work->mPoint.x = motion->mLayers[stepLayer].mPath->mMove.x;
    work->mPoint.y = 0.0f;
    work->mPoint.z = motion->mLayers[stepLayer].mPath->mMove.z;
    work->mPoint.w = 0.0f;
    MatrixApply(&work->mRoot, &work->mPoint, &motion->mStep);
    motion->mStep.w = motion->mLayers[stepLayer].mPath->mMove.y;
    work->mPoint.x = motion->mLayers[stepLayer].mSecond->mMove.x;
    work->mPoint.y = 0.0f;
    work->mPoint.z = motion->mLayers[stepLayer].mSecond->mMove.z;
    work->mPoint.w = 0.0f;
    MatrixApply(&work->mRoot, &work->mPoint, &motion->mSecondStep);
    motion->mSecondStep.w = motion->mLayers[stepLayer].mSecond->mMove.y;
    if (!(motion->x24_ & 1)) {
        motion->mHeight = motion->mLayers[stepLayer].mPath->mMove.w;
        motion->x50_ = motion->mLayers[stepLayer].mSecond->mMove.w;
    } else {
        motion->mHeight = motion->x44_ + motion->mBlend * (motion->mLayers[stepLayer].mPath->mMove.w - motion->x44_);
        motion->x50_ = motion->x4c_ + motion->mBlend * (motion->mLayers[stepLayer].mSecond->mMove.w - motion->x4c_);
    }
    if (motion->mBlendTime != 0) {
        motion->mBlend += motion->mBlendStep;
        if ((motion->mBlendTime -= 5) <= 0) {
            motion->mBlendTime = 0;
            motion->x24_ = 0;
        }
    }
    {
        Vec4* turn;

        turn = work->mTurns;
        for (m = motion->mBoneCount; m > 0; m--) {
            fn_7F1139E4(turn, turn);
            turn++;
        }
    }
    memcpy(motion->mPose, work->mTurns, motion->mBoneCount * sizeof(Vec4));
    if (motion->mFlags & kMotionMoves) {
        /* The turns again, though mMoves is meant: a mistake of the game's. */
        memcpy(motion->mMoves, work->mTurns, motion->mBoneCount * sizeof(Vec4));
    }
    {
        foot = motion->mLayers->mFoot;
        if (foot != NULL && (part = foot->mPart) != -1) {
            s32 parent;
            Vec4 place = lbl_7F493220;
            ModelPart* parts;

            place = lbl_7F493220;
            parts = object->mModel->mLevel->mParts;
            while (part != 0) {
                joint = &parts[part];
                parent = joint->mParent;
                fn_7F113430(&matrix, &work->mTurns[parent]);
                way.x = joint->x20_.x;
                way.y = joint->x20_.y;
                way.z = joint->x20_.z;
                MatrixApply(&matrix, &way, &way);
                PSVEC4Add(&place, &way, &place);
                part = parent;
            }
            MatrixApply(&work->mRoot, &place, &place);
            place.x += motion->mStep.x;
            place.z += motion->mStep.z;
            if (foot->mIsNew) {
                foot->mPlace = place;
                foot->mIsNew = 0;
            }
            PSVEC4Subtract(&foot->mPlace, &place, &way);
            motion->mStep.x = way.x;
            motion->mStep.z = way.z;
        }
    }
}

/* Bones the motion doesn't know are turned like one that they stand in for (ModelPart.x42_) or hang on. */
void ObjectPose(Motion* motion, Object* object) {
    MotionWork* work = (MotionWork*)gScratchpad;
    Matrix* matrix;
    Model* model;
    ModelPart* bone;
    ObjectPart* part;
    s32 i, bones;

    if (motion == NULL) {
        return;
    }
    if (object->mParent != NULL) {
        work->mRoot = *object->mParent;
    } else {
        work->mRoot = object->mMatrix;
    }
    model = object->mModel;
    matrix = work->mMatrices;
    part = object->mParts;
    bones = motion->mLayers->mData->mBoneCount;
    work->mPoint.w = 1.0f;
    for (i = 0; i < model->mTurnCount; i++) {
        Vec4* turn = &motion->mPose[i];

        bone = part->mModel;
        if (i < motion->mBoneCount && i < bones) {
            fn_7F113430(matrix, turn);
        } else {
            s32 k;

            if (bone->mParent == -1) {
                turn = &motion->mPose[object->mParts[bone->x42_].mModel->mParent];
            } else {
                k = bone->mParent;
                while (bone->x42_ != -1) {
                    k = bone->x42_;
                    bone = object->mParts[k].mModel;
                }
                turn = &motion->mPose[k];
                while (k >= motion->mBoneCount || k >= bones) {
                    k = object->mParts[k].mModel->mParent;
                    turn = &motion->mPose[k];
                }
                bone = part->mModel;
            }
            fn_7F113430(matrix, turn);
        }
        PSMTX44Concat(matrix, &work->mRoot, matrix);
        work->mPoint.x = bone->x20_.x;
        work->mPoint.y = bone->x20_.y;
        work->mPoint.z = bone->x20_.z;
        if (motion->mFlags & kMotionMoves && work->mMoves != NULL) {
            work->mPoint.x += work->mMoves[i].x;
            work->mPoint.y += work->mMoves[i].y;
            work->mPoint.z += work->mMoves[i].z;
        }
        MatrixApply(&work->mMatrices[bone->mParent], &work->mPoint, &matrix->mRow[3]);
        part->mMatrix = *matrix;
        part++;
        matrix++;
    }
    fn_7F10E66C(motion->mSounds, motion, object, NULL);
}

void fn_7F1103C8(Motion* motion, struct BodyShadow* shadow) {
    Matrix* out;
    Vec4* turn;
    SkeletonBone* bone;
    Matrix* matrix;
    MotionWork* work = (MotionWork*)gScratchpad;

    if (motion == NULL) {
        return;
    }
    if (shadow->mParent != NULL) {
        work->mRoot = *shadow->mParent;
    } else {
        work->mRoot = shadow->mMatrix;
    }
    out = shadow->mMatrices[shadow->mBuffer];
    if (!(motion->mFlags & kMotionMoves)) {
        SkeletonBone* joint;
        s32 i;

        matrix = work->mMatrices;
        turn = motion->mPose;
        joint = shadow->mSkeleton->mBones;
        work->mPoint.w = 1.0f;
        for (i = 0; i < shadow->mBoneCount; i++) {
            if (i < motion->mBoneCount) {
                fn_7F113430(matrix, turn);
                PSMTX44Concat(matrix, &work->mRoot, matrix);
                work->mPoint.x = joint->mPlace.x;
                work->mPoint.y = joint->mPlace.y;
                work->mPoint.z = joint->mPlace.z;
                MatrixApply(&work->mMatrices[joint->mParent], &work->mPoint, &matrix->mRow[3]);
                work->mPoint.x = -joint->mPlace.x;
                work->mPoint.y = -joint->mPlace.y;
                work->mPoint.z = -joint->mPlace.z;
                MatrixApply(matrix, &work->mPoint, &matrix->mRow[3]);
                *out = *matrix;
            } else {
                *out = work->mMatrices[joint->mParent];
                *matrix = *out;
            }
            joint++;
            matrix++;
            out++;
            turn++;
        }
    } else {
        Vec4* turn;
        Vec4* move;
        Matrix* matrix;
        s32 i;

        matrix = work->mMatrices;
        turn = motion->mPose;
        move = motion->mMoves;
        bone = shadow->mSkeleton->mBones;
        work->mPoint.w = 1.0f;
        for (i = 0; i < shadow->mBoneCount; i++) {
            if (i < motion->mBoneCount) {
                fn_7F113430(matrix, turn);
                PSMTX44Concat(matrix, &work->mRoot, matrix);
                work->mPoint.x = bone->mPlace.x + move->x;
                work->mPoint.y = bone->mPlace.y + move->y;
                work->mPoint.z = bone->mPlace.z + move->z;
                MatrixApply(&work->mMatrices[bone->mParent], &work->mPoint, &matrix->mRow[3]);
                work->mPoint.x = -bone->mPlace.x;
                work->mPoint.y = -bone->mPlace.y;
                work->mPoint.z = -bone->mPlace.z;
                MatrixApply(matrix, &work->mPoint, &matrix->mRow[3]);
                *out = *matrix;
            } else {
                *out = work->mMatrices[bone->mParent];
                *matrix = *out;
            }
            bone++;
            matrix++;
            out++;
            turn++;
            move++;
        }
    }
}

void fn_7F11073C(Motion* motion) {
    if (motion != NULL) {
        fn_7F10E25C(motion->mSounds);
        GV_FreeMemory(motion);
    }
}

#define PI 3.1415927f

void fn_7F110778(Motion* motion, s32 layer, s32 number, s32 time, u64 bones) {
    MotionData* data;
    MotionLayer* to;
    MotionData* before;

    if (motion == NULL) {
        return;
    }
    to = &motion->mLayers[layer];
    if (motion->mFile == NULL) {
        data = ResourceGet(ResourceId(number, 'm'));
    } else {
        if (number >= motion->mFile->mCount) {
            number = 0;
        }
        data = motion->mFile->mMotions[number].mData;
    }
    before = to->mData;
    MotionLayerBegin(to, data, time);
    if (layer == 0 && before != NULL) {
        motion->x5c_ = 0;
        /* The motion before ended turned away from where the next one looks: the pose is turned back, the figure instead. */
        if (before->mFlags & 8) {
            Matrix matrix;
            Vec4 cosines, sines, angles, turn;
            f32 angle, cosine;
            s32 i;

            fn_7F113430(&matrix, motion->mPose);
            if (AbsF(matrix.mRow[0].y) > AbsF(matrix.mRow[2].y)) {
                sines.x = matrix.mRow[2].x;
                cosines.x = matrix.mRow[2].z;
            } else {
                cosines.x = matrix.mRow[0].x;
                sines.x = -matrix.mRow[0].z;
            }
            fn_7F113430(&matrix, &to->mTurns->mTo);
            if (AbsF(matrix.mRow[0].y) > AbsF(matrix.mRow[2].y)) {
                sines.y = matrix.mRow[2].x;
                cosines.y = matrix.mRow[2].z;
            } else {
                cosines.y = matrix.mRow[0].x;
                sines.y = -matrix.mRow[0].z;
            }
            fn_7F10F6E8(&angles, &sines, &cosines);
            angle = angles.x - angles.y;
            turn.w = cosf(angle / 2.0f);
            turn.x = 0.0f;
            turn.z = 0.0f;
            if (angle > 0.0f) {
                turn.y = -sqrtf(1.0f - turn.w * turn.w);
            } else {
                turn.y = sqrtf(1.0f - turn.w * turn.w);
            }
            for (i = 0; i < motion->mBoneCount; i++) {
                fn_7F113AB0(&motion->mPose[i], &turn, &motion->mPose[i]);
            }
            motion->x5c_ = 2048.0f * angle / PI;
        }
    }
    if (layer == 0) {
        bones = -1;
    }
    to->mNumber = number;
    to->mBones = bones;
    to->mFlags |= 0x80000000;
    if (bones & 1) {
        motion->x44_ = motion->mHeight;
        motion->x4c_ = motion->x50_;
    }
    switch (data->mFlags & kMotionKind) {
    case 0:
        to->x14_ = 0;
        break;
    case 0x10000:
        to->x14_ = 2;
        break;
    }
    fn_7F10E454(motion->mSounds, layer, number, 5, data->mUnit * data->mSteps);
}

void fn_7F110AA0(Motion* motion, s32 layer) {
    if (motion != NULL) {
        motion->mLayers[layer].mNumber = -1;
        motion->mLayers[layer].mBones = 0;
        motion->mLayers[layer].mFlags &= ~0x80000000;
        fn_7F10E4FC(motion->mSounds, layer);
    }
}

void fn_7F110B00(Motion* motion, s32 frames, u64 bones) {
    TwoDoubles* to;
    TwoDoubles* from;
    s32 i;

    if (motion != NULL) {
        from = (TwoDoubles*)motion->mPose;
        to = (TwoDoubles*)motion->x38_;
        for (i = motion->mBoneCount; i > 0; i--) {
            *to++ = *from++;
        }
        if (motion->mFlags & kMotionMoves) {
            from = (TwoDoubles*)motion->mMoves;
            to = (TwoDoubles*)motion->x40_;
            for (i = motion->mBoneCount; i > 0; i--) {
                *to++ = *from++;
            }
        }
        motion->mBlendTime = frames;
        motion->mBlend = 0.0f;
        motion->mBlendStep = 5.0f / frames;
        motion->x24_ |= bones;
    }
}

void MotionSetSounds(Motion* motion, s32 map, s32 x58, s32 step1, s32 step2) {
    if (motion != NULL) {
        motion->mMap = map;
        motion->x58_ = x58;
        motion->mStepSounds[0] = step1;
        motion->mStepSounds[1] = step2;
    }
}

void fn_7F110BF4(Motion* motion, f32 speed) {
    s32 i;

    if (motion != NULL) {
        if (speed < 0.0f) {
            speed = 5.0f;
        }
        for (i = 0; i < motion->mLayerCount; i++) {
            motion->mLayers[i].mSpeed = speed;
            MotionLayerSetFlag8(&motion->mLayers[i], 1);
        }
        fn_7F10E420(motion->mSounds, speed);
    }
}

void MotionLayerSetFlag8(MotionLayer* layer, s32 on) {
    if (on) {
        layer->mFlags |= 8;
    } else {
        layer->mFlags &= ~8;
    }
}

f32 MotionStartHeight(Motion* motion, s32 number) {
    MotionFile* file;
    MotionData* data;
    u16* at;

    if (motion == NULL) {
        return 0.0f;
    }
    file = motion->mFile;
    if (number >= file->mCount) {
        number = 0;
    }
    data = file->mMotions[number].mData;
    at = &data->mShorts[data->mPathAt];
    return HalfToFloat(at[1]);
}

static void MotionLayerBegin(MotionLayer* layer, MotionData* data, s32 time) {
    layer->mData = data;
    layer->mShorts = data->mShorts;
    layer->mUnit = data->mUnit;
    layer->mLength = data->mSteps * layer->mUnit;
    layer->mFlags &= 8;
    layer->mFrame = time / layer->mUnit;
    layer->x20_ = 0;
    layer->mPassed = time;
    layer->x38_ = 1.0f / layer->mLength;
    layer->mTime = layer->mUnit + time;
    if (layer->mPath != NULL && data->mFlags & kMotionHasPath) {
        PathBegin(layer, data);
    }
    if (layer->mCurve != NULL && data->mFlags & kMotionHasCurve) {
        CurveBegin(layer, data);
    }
    if (layer->mSecond != NULL && data->mFlags & kMotionHasSecond) {
        SecondBegin(layer, data);
    }
    if (layer->mFoot != NULL) {
        if (data->mFlags & kMotionHasFoot) {
            FootBegin(layer, data);
        } else {
            layer->mFoot->mPart = -1;
        }
    }
    if (layer->mTurns != NULL && data->mFlags & kMotionHasTurns) {
        TurnsBegin(layer, data);
    }
    if (layer->mMoves != NULL) {
        if (data->mFlags & kMotionHasMoves) {
            MovesBegin(layer, data);
        } else {
            MovesBegin(layer, NULL);
        }
    }
    if (time != 0) {
        s32 flags = layer->mData->mFlags;
        f32 speed = layer->mSpeed;

        layer->mSpeed = time;
        if (layer->mPath != NULL && flags & kMotionHasPath) {
            PathNext(layer, 0);
        }
        if (layer->mCurve != NULL && flags & kMotionHasCurve) {
            if (layer->mSpeed > speed) {
                layer->mSpeed -= speed;
                CurveNext(layer, 0);
                layer->mSpeed = speed;
                CurveNext(layer, 0);
                layer->mSpeed = time;
            } else {
                CurveNext(layer, 0);
            }
        }
        if (layer->mSecond != NULL && flags & kMotionHasSecond) {
            if (layer->mSpeed > speed) {
                layer->mSpeed -= speed;
                SecondNext(layer, 0);
                layer->mSpeed = speed;
                SecondNext(layer, 0);
                layer->mSpeed = time;
            } else {
                SecondNext(layer, 0);
            }
        }
        if (layer->mFoot != NULL && flags & kMotionHasFoot) {
            FootNext(layer, 0);
        }
        if (layer->mTurns != NULL && flags & kMotionHasTurns) {
            TurnsNext(layer, 0);
        }
        if (layer->mMoves != NULL) {
            MovesNext(layer, 0);
        }
        layer->mSpeed = speed;
    }
}

static void MotionLayerNext(MotionLayer* layer) {
    s32 isNew = 0;
    s32 flags;
    f32 length;

    if (!(layer->mFlags & 0x80000000)) {
        return;
    }
    if (layer->mFlags & 2) {
        return;
    }
    layer->mFrame++;
    layer->mFlags &= ~5;
    layer->mTime += layer->mSpeed;
    length = (f32)layer->mData->mSteps * (f32)layer->mData->mUnit;
    if (layer->mTime > length) {
        layer->mFlags |= 1;
        layer->mFrame = 0;
        layer->mPassed = 0;
        isNew = 1;
        layer->mTime -= length;
        layer->x20_++;
        if (layer->mData->mSteps == 1) {
            layer->mFlags |= 2;
        }
    } else if (layer->mTime > length - layer->mSpeed) {
        layer->mFlags |= 4;
    }
    flags = layer->mData->mFlags;
    if (layer->mPath != NULL && flags & kMotionHasPath) {
        PathNext(layer, isNew);
    }
    if (layer->mCurve != NULL && flags & kMotionHasCurve) {
        CurveNext(layer, isNew);
    }
    if (layer->mSecond != NULL && flags & kMotionHasSecond) {
        SecondNext(layer, isNew);
    } else if (layer->mSecond != NULL) {
        layer->mSecond->mMove = layer->mPath->mMove;
    }
    if (layer->mFoot != NULL && flags & kMotionHasFoot) {
        FootNext(layer, isNew);
    } else if (layer->mFoot != NULL) {
        layer->mFoot->mPart = -1;
    }
    if (layer->mTurns != NULL && flags & kMotionHasTurns) {
        TurnsNext(layer, isNew);
    }
    if (layer->mMoves != NULL && flags & kMotionHasMoves) {
        MovesNext(layer, 0);
    }
}

static void PathBegin(MotionLayer* layer, MotionData* data) {
    MotionPath* path = layer->mPath;
    u16* at = &layer->mShorts[data->mPathAt];
    u32 bits;

    path->mAt = at;
    path->mBit = 0;
    path->mHeight = ReadSigned(at, 0, 16);
    bits = ReadBits(at + 1, 0, 16);
    path->mBits[0] = bits & 0xF;
    path->mBits[1] = bits >> 4 & 0xF;
    path->mBits[2] = bits >> 8 & 0xF;
    path->mAt = at + 2;
    path->mBit = 0;
    path->mUnit = data->mUnit;
    path->mStep = path->mUnit;
    path->mTime = path->mStep;
    path->mTotal = 0.0f;
}

static u32 ReadBits(u16* at, s8 bit, s32 count) {
    u32 value = at[0] + (at[1] << 16);

    value >>= bit;
    return value & ((1 << count) - 1);
}

static s32 ReadSigned(u16* at, s8 bit, s32 count) {
    u32 mask = (1 << count) - 1;
    u32 value = at[0] + (at[1] << 16);

    value >>= bit;
    value &= mask;

    if (value & 1 << (count - 1)) {
        value |= ~mask;
    }
    return value;
}

static void CurveBegin(MotionLayer* layer, MotionData* data) {
    MotionCurve* curve = layer->mCurve;
    u16* at = &layer->mShorts[data->mPathAt];
    s32 steps;

    curve->mAt = at;
    curve->mBit = 0;
    curve->mLast.x = HalfToFloat(at[0]);
    curve->mLast.y = HalfToFloat(at[1]);
    curve->mLast.z = HalfToFloat(at[2]);
    curve->mFrom = curve->mLast;
    curve->mUnit = data->mUnit;
    curve->mTotal = 0.0f;
    curve->mTime = curve->mUnit;
    curve->x74_ = 1.0f / curve->mUnit;
    steps = ReadBits(at + 3, 0, 8);
    curve->mStep = steps * curve->mUnit;
    curve->mTo.x = HalfToFloat(ReadBits(at + 3, 8, 16));
    curve->mTo.y = HalfToFloat(ReadBits(at + 4, 8, 16));
    curve->mTo.z = HalfToFloat(ReadBits(at + 5, 8, 16));
    curve->mArriving.x = HalfToFloat(ReadBits(at + 6, 8, 16));
    curve->mArriving.y = HalfToFloat(ReadBits(at + 7, 8, 16));
    curve->mArriving.z = HalfToFloat(ReadBits(at + 8, 8, 16));
    curve->mPart = 1.0f / curve->mStep;
    curve->mAt = at + 9;
    curve->mBit = 8;
}

static void SecondBegin(MotionLayer* layer, MotionData* data) {
    MotionSecond* second = layer->mSecond;
    u16* at = &layer->mShorts[data->mSecondAt];

    second->mAt = at;
    second->mBit = 0;
    second->mUnit = data->mUnit;
    second->mTotal = 0.0f;
    second->mTime = second->mUnit;
    second->mStep = at[0] * second->mUnit;
    second->mTo.x = *(s16*)&at[1];
    second->mTo.y = *(s16*)&at[2];
    second->mTo.z = *(s16*)&at[3];
    second->mLast.x = 0.0f;
    second->mLast.y = 0.0f;
    second->mLast.z = 0.0f;
    second->mPart = 1.0f / second->mStep;
    second->mAt = at + 4;
}

static void FootBegin(MotionLayer* layer, MotionData* data) {
    MotionFoot* foot = layer->mFoot;
    u16* at = &layer->mShorts[data->mFootAt];

    foot->mAt = at;
    foot->mBit = 0;
    foot->mUnit = data->mUnit;
    foot->mStep = at[0] * foot->mUnit;
    foot->mTime = foot->mUnit;
    foot->mTotal = 0.0f;
    foot->mPart = *(s16*)&at[1];
    foot->mIsNew = 1;
    foot->mAt = at + 2;
}

static void TurnsBegin(MotionLayer* layer, MotionData* data) {
    MotionTurn* turn = layer->mTurns;
    s32 i;

    for (i = 0; i < data->mBoneCount; i++) {
        turn->mAt = &layer->mShorts[data->mBonesAt[i]];
        turn->mBit = 0;
        turn->mUnit = data->mUnit;
        TurnRead(turn);
        turn->mTotal = 0.0f;
        turn->mTime = turn->mUnit;
        turn++;
    }
}

/* Without data it asks NULL for the number of bones: a mistake of the game's. */
static void MovesBegin(MotionLayer* layer, MotionData* data) {
    MotionBoneMove* move = layer->mMoves;
    u16* at;
    s32 i, steps;

    if (data == NULL) {
        for (i = 0; i < data->mBoneCount; i++) {
            move->mAt = NULL;
            move++;
        }
        return;
    }
    for (i = 0; i < data->mBoneCount; i++) {
        at = &layer->mShorts[data->mBonesAt[i + data->mBoneCount]];
        move->mAt = at;
        move->mBit = 0;
        move->mUnit = data->mUnit;
        move->mTotal = 0.0f;
        move->mTime = move->mUnit;
        move->x64_ = 1.0f / move->mUnit;
        steps = ReadBits(at, 0, 8);
        move->mStep = steps * move->mUnit;
        move->mTo.x = HalfToFloat(ReadBits(at, 8, 16));
        move->mTo.y = HalfToFloat(ReadBits(at + 1, 8, 16));
        move->mTo.z = HalfToFloat(ReadBits(at + 2, 8, 16));
        move->mArriving.x = HalfToFloat(ReadBits(at + 3, 8, 16));
        move->mArriving.y = HalfToFloat(ReadBits(at + 4, 8, 16));
        move->mArriving.z = HalfToFloat(ReadBits(at + 5, 8, 16));
        move->mPart = 1.0f / move->mStep;
        move->mAt = at + 6;
        move->mBit = 8;
        move++;
    }
}

static void PathNext(MotionLayer* layer, s32 isNew) {
    MotionPath* path = layer->mPath;
    f32 speed = layer->mSpeed;
    u16* at = path->mAt;
    s32 bit = path->mBit;
    f32 length = layer->mData->mSteps * layer->mData->mUnit;
    s32 count;

    path->mMove.x = path->mMove.z = 0.0f;
    path->mTime += speed;
    while (path->mTime > path->mStep) {
        count = path->mBits[0];
        path->mMove.x += ReadSigned(at, bit, count);
        SKIP(at, bit, count);
        count = path->mBits[1];
        path->mMove.y = ReadSigned(at, bit, count);
        SKIP(at, bit, count);
        path->mMove.w = path->mMove.y + path->mHeight;
        count = path->mBits[2];
        path->mMove.z += ReadSigned(at, bit, count);
        SKIP(at, bit, count);
        path->mTotal += path->mStep;
        path->mTime -= path->mStep;
        if (path->mTotal <= length) {
            continue;
        }
        path->mTotal -= length;
        bit = 0;
        at = &layer->mShorts[layer->mData->mPathAt];
        at += 2;
    }
    path->mAt = at;
    path->mBit = bit;
}

/* The next key of a MotionCurve or MotionBoneMove. */
#define READ_CURVE(curve, at, bit, unit)                               \
    steps = ReadBits(at, bit, 8);                                      \
    curve->mStep = steps * curve->unit;                                \
    SKIP(at, bit, 8);                                                  \
    curve->mTo.x = HalfToFloat(ReadBits(at, bit, 16));           \
    SKIP(at, bit, 16);                                                 \
    curve->mTo.y = HalfToFloat(ReadBits(at, bit, 16));           \
    SKIP(at, bit, 16);                                                 \
    curve->mTo.z = HalfToFloat(ReadBits(at, bit, 16));           \
    SKIP(at, bit, 16);                                                 \
    curve->mArriving.x = HalfToFloat(ReadBits(at, bit, 16));     \
    SKIP(at, bit, 16);                                                 \
    curve->mArriving.y = HalfToFloat(ReadBits(at, bit, 16));     \
    SKIP(at, bit, 16);                                                 \
    curve->mArriving.z = HalfToFloat(ReadBits(at, bit, 16));     \
    SKIP(at, bit, 16);                                                 \
    curve->mPart = 1.0f / curve->mStep

static void CurveNext(MotionLayer* layer, s32 isNew) {
    Vec4 now;
    f32 length = layer->mData->mSteps * layer->mData->mUnit;
    MotionCurve* curve = layer->mCurve;
    u16* at = curve->mAt;
    s32 bit = curve->mBit;
    f32 speed = layer->mSpeed;
    s32 steps;

    fn_7F10F10C(&now, &curve->mFrom, &curve->mTo, &curve->mLeaving, &curve->mArriving, curve->mTime * curve->mPart,
        curve->mStep * curve->x74_);
    curve->mMove.x = now.x - curve->mLast.x;
    curve->mMove.y = now.y - curve->mLast.y;
    curve->mMove.z = now.z - curve->mLast.z;
    curve->mMove.w = now.y;
    curve->mLast = now;
    layer->mPath->mMove = curve->mMove;
    curve->mTime += speed;
    while (curve->mTime > curve->mStep) {
        curve->mTotal += curve->mStep;
        curve->mTime -= curve->mStep;
        if (curve->mTotal < length) {
            curve->mLeaving = curve->mArriving;
            curve->mFrom = curve->mTo;
        } else {
            curve->mTotal -= length;
            at = &layer->mShorts[layer->mData->mPathAt];
            bit = 0;
            curve->mLeaving = curve->mArriving;
            curve->mFrom.x = HalfToFloat(at[0]);
            curve->mFrom.y = HalfToFloat(at[1]);
            curve->mFrom.z = HalfToFloat(at[2]);
            at += 3;
            curve->mLast.x -= curve->mTo.x - curve->mFrom.x;
            curve->mLast.y -= curve->mTo.y - curve->mFrom.y;
            curve->mLast.z -= curve->mTo.z - curve->mFrom.z;
        }
        READ_CURVE(curve, at, bit, mUnit);
    }
    curve->mAt = at;
    curve->mBit = bit;
}

static void SecondNext(MotionLayer* layer, s32 isNew) {
    MotionSecond* second = layer->mSecond;
    u16* at = second->mAt;
    f32 length = layer->mData->mSteps * layer->mData->mUnit;
    f32 speed = layer->mSpeed;
    f32 part = second->mTime * second->mPart;
    Vec4 now;

    now.x = second->mFrom.x + part * (second->mTo.x - second->mFrom.x);
    now.y = second->mFrom.y + part * (second->mTo.y - second->mFrom.y);
    now.z = second->mFrom.z + part * (second->mTo.z - second->mFrom.z);
    second->mMove.x = now.x - second->mLast.x;
    second->mMove.y = now.y - second->mLast.y;
    second->mMove.z = now.z - second->mLast.z;
    second->mMove.w = now.y;
    second->mLast = now;
    second->mTime += speed;
    while (second->mTime > second->mStep) {
        second->mTotal += second->mStep;
        second->mTime -= second->mStep;
        if (second->mTotal < length) {
            second->mFrom = second->mTo;
            second->mStep = at[0] * second->mUnit;
            second->mTo.x += *(s16*)&at[1];
            second->mTo.y = *(s16*)&at[2];
            second->mTo.z += *(s16*)&at[3];
            at += 4;
        } else {
            second->mTotal -= length;
            at = &layer->mShorts[layer->mData->mSecondAt];
            second->mLast.x -= second->mTo.x;
            second->mLast.z -= second->mTo.z;
            second->mFrom.x = 0.0f;
            second->mFrom.y = second->mTo.y;
            second->mFrom.z = 0.0f;
            second->mStep = at[0] * second->mUnit;
            second->mTo.x = *(s16*)&at[1];
            second->mTo.y = *(s16*)&at[2];
            second->mTo.z = *(s16*)&at[3];
            at += 4;
        }
        second->mPart = 1.0f / second->mStep;
    }
    second->mAt = at;
}

static void FootNext(MotionLayer* layer, s32 isNew) {
    MotionFoot* foot = layer->mFoot;
    f32 length = layer->mData->mSteps * layer->mData->mUnit;
    u16* at = foot->mAt;

    foot->mTime += layer->mSpeed;
    while (foot->mTime > foot->mStep) {
        foot->mTotal += foot->mStep;
        foot->mTime -= foot->mStep;
        if (foot->mTotal < length) {
            foot->mStep = at[0] * foot->mUnit;
            foot->mPart = *(s16*)&at[1];
            foot->mIsNew = 1;
            at += 2;
        } else {
            foot->mTotal -= length;
            at = &layer->mShorts[layer->mData->mFootAt];
            foot->mStep = at[0] * foot->mUnit;
            foot->mPart = *(s16*)&at[1];
            foot->mIsNew = 1;
            at += 2;
        }
    }
    foot->mAt = at;
}

static void MovesNext(MotionLayer* layer, s32 isNew) {
    s32 i;
    MotionBoneMove* move = layer->mMoves;
    u16* at;
    s32 bit;
    s32 count = layer->mData->mBoneCount;
    f32 length, speed;

    if (move->mAt == NULL) {
        for (i = 0; i < count; i++) {
            move->mMove.x = 0.0f;
            move->mMove.y = 0.0f;
            move->mMove.z = 0.0f;
            move++;
        }
        return;
    }
    length = layer->mData->mSteps * layer->mData->mUnit;
    speed = layer->mSpeed;
    for (i = 0; i < count; i++) {
        Vec4 now;
        s32 steps;

        at = move->mAt;
        bit = move->mBit;
        fn_7F10F10C(&now, &move->mFrom, &move->mTo, &move->mLeaving, &move->mArriving, move->mTime * move->mPart,
            move->mStep * move->x64_);
        move->mMove = now;
        move->mTime += speed;
        while (move->mTime > move->mStep) {
            move->mTotal += move->mStep;
            move->mTime -= move->mStep;
            if (move->mTotal < length) {
                move->mLeaving = move->mArriving;
                move->mFrom = move->mTo;
            } else {
                move->mTotal -= length;
                at = &layer->mShorts[layer->mData->mBonesAt[i + layer->mData->mBoneCount]];
                bit = 0;
                move->mLeaving = move->mArriving;
                move->mFrom = move->mTo;
            }
            READ_CURVE(move, at, bit, mUnit);
        }
        move->mAt = at;
        move->mBit = bit;
        move++;
    }
}

static void MovesGet(MotionLayer* layer, s32 bones) {
    if (bones != 0) {
        MotionWork* work = (MotionWork*)gScratchpad;
        MotionBoneMove* move = layer->mMoves;
        s32 count = layer->mData->mBoneCount;
        Vec4* to = work->mMoves;
        s32 i;

        for (i = 0; i < count; i++) {
            if (bones & 1) {
                *to = move->mMove;
            }
            bones >>= 1;
            move++;
            to++;
        }
    }
}

static void TurnsGet(MotionLayer* layer, s32 bones) {
    if (bones != 0) {
        MotionTurn* turn = layer->mTurns;
        s32 i;
        s32 count = layer->mData->mBoneCount;
        MotionWork* work = (MotionWork*)gScratchpad;
        Vec4* between;
        Vec4* to = work->mTurns;

        between = work->mBetween;

        for (i = 0; i < count; i++) {
            if (bones & 1) {
                f32 part = turn->mTime * turn->mPart;

                fn_7F11383C(&between[0], &turn->mFrom, &turn->mTo, part);
                fn_7F11383C(&between[1], &turn->mFromBend, &turn->mToBend, part);
                fn_7F1139E4(&between[0], &between[0]);
                fn_7F1139E4(&between[1], &between[1]);
                fn_7F11383C(to, &between[0], &between[1], 2.0f * part * (1.0f - part));
                fn_7F1139E4(to, to);
            }
            bones >>= 1;
            turn++;
            to++;
        }
    }
}

static void TurnsNext(MotionLayer* layer, s32 isNew) {
    f32 length = layer->mData->mSteps * layer->mData->mUnit;
    MotionTurn* turn;
    f32 speed = layer->mSpeed;
    s32 i;
    s32 count;

    count = layer->mData->mBoneCount;
    turn = layer->mTurns;
    for (i = 0; i < count; i++) {
        turn->mTime += speed;
        while (turn->mTime > turn->mStep) {
            turn->mTotal += turn->mStep;
            turn->mTime -= turn->mStep;
            if (turn->mTotal < length) {
                TurnRead(turn);
            } else {
                turn->mTotal -= length;
                turn->mAt = &layer->mShorts[layer->mData->mBonesAt[i]];
                turn->mBit = 0;
                TurnRead(turn);
            }
        }
        turn++;
    }
}

/* The next key. */
static void TurnRead(MotionTurn* turn) {
    u16* at;
    s32 bit;
    s32 steps;

    turn->mFrom = turn->mTo;
    turn->mFromBend = turn->mToBend;
    at = turn->mAt;
    bit = turn->mBit;
    steps = ReadMasked(at, bit, 0xFF);
    SKIP(at, bit, 8);
    ReadTurn(at, bit, &turn->mTo);
    SKIP(at, bit, 48);
    if (steps & 0x80) {
        steps &= 0x7F;
        turn->mToBend = turn->mTo;
    } else {
        ReadTurn(at, bit, &turn->mToBend);
        SKIP(at, bit, 48);
    }
    turn->mStep = steps * turn->mUnit;
    turn->mPart = 1.0f / turn->mStep;
    turn->mAt = at;
    turn->mBit = bit;
}

static u32 ReadMasked(u16* at, s8 bit, u32 mask) {
    u32 value = at[0] + (at[1] << 16);

    value >>= bit;
    return value & mask;
}

static void ReadTurn(u16* at, s32 bit, Vec4* to) {
    to->x = ReadSignedMasked(at, bit, 12, 0xFFF) / 2047.0f;
    SKIP(at, bit, 12);
    to->y = ReadSignedMasked(at, bit, 12, 0xFFF) / 2047.0f;
    SKIP(at, bit, 12);
    to->z = ReadSignedMasked(at, bit, 12, 0xFFF) / 2047.0f;
    SKIP(at, bit, 12);
    to->w = ReadSignedMasked(at, bit, 12, 0xFFF) / 2047.0f;
}

static s32 ReadSignedMasked(u16* at, s8 bit, s32 count, u32 mask) {
    u32 value = at[0] + (at[1] << 16);

    value >>= bit;
    value &= mask;

    if (value & 1 << (count - 1)) {
        value |= ~mask;
    }
    return value;
}

static void TurnTimes(Vec4* to, const Vec4* a, const Vec4* b) {
    fn_7F114D04(a, b, to);
}

/* Pairs of bones, left << 8 | right, for each kind of skeleton: the legs (a guess), then the rest. */
static s32 sLow0[3] = {0x207, 0x308, 0x409};
static s32 sHigh0[3] = {0xA0D, 0xB0E, 0xC0F};
static s32 sLow1[4] = {0x307, 0x408, 0x509, 0x60A};
static s32 sHigh1[4] = {0xD11, 0xE12, 0xF13, 0x1014};
static s32 sLow2[7] = {0x308, 0x409, 0x50A, 0x60B, 0x70C, 0x1113, 0x1214};
static s32 sHigh2[6] = {0x151B, 0x161C, 0x171D, 0x181E, 0x191F, 0x1A20};
static s32 sHigh3[16] = {
    0xF1F, 0x1020, 0x1121, 0x1222, 0x1323, 0x1424, 0x1525, 0x1626, 0x1727, 0x1828, 0x1929, 0x1A2A, 0x1B2B, 0x1C2C, 0x1D2D, 0x1E2E
};

#define SWAP_PAIRS(pairs, count)                        \
    for (i = 0; i < count; i++) {                       \
        s32 pair = pairs[i];                            \
        s32 left = pair >> 8;                           \
        s32 right = pair & 0xFF;                        \
                                                        \
        kept = ((TwoDoubles*)turns)[right];             \
        ((TwoDoubles*)turns)[right] = ((TwoDoubles*)turns)[left]; \
        ((TwoDoubles*)turns)[left] = kept;              \
    }

/* The pose as seen in a mirror. */
static void MotionMirror(Vec4* turns, s32 flags) {
    s32 count, i, kind;
    Vec4* turn;
    u64 mask = 0;
    TwoDoubles kept;

    if (!(flags & (kMotionMirrorLow | kMotionMirrorHigh))) {
        return;
    }
    switch (flags & kMotionSkeleton) {
    case 0x10000:
        kind = 0;
        count = 16;
        if (flags & kMotionMirrorLow) {
            mask = 0x3FE;
        }
        if (flags & kMotionMirrorHigh) {
            mask |= 0xFC01;
        }
        break;
    case 0x20000:
        kind = 1;
        count = 21;
        if (flags & kMotionMirrorLow) {
            mask = 0x1FFE;
        }
        if (flags & kMotionMirrorHigh) {
            mask |= 0x1FE001;
        }
        break;
    case 0xF0000:
        kind = 2;
        count = 33;
        if (flags & kMotionMirrorLow) {
            mask = 0x1FFFFE;
        }
        if (flags & kMotionMirrorHigh) {
            mask |= 0x1FFE00001LL;
        }
        break;
    case 0x80000:
        kind = 3;
        count = 47;
        if (flags & kMotionMirrorLow) {
            mask = 0x303F;
        }
        if (flags & kMotionMirrorHigh) {
            mask |= 0x7FFFFFFF8000LL;
        }
        break;
    default:
        return;
    }
    turn = turns;
    for (i = 0; i < count; i++) {
        if (mask & 1) {
            turn->x = -turn->x;
            turn->w = -turn->w;
        }
        turn++;
        mask >>= 1;
    }
    switch (kind) {
    case 0:
        if (flags & kMotionMirrorLow) {
            SWAP_PAIRS(sLow0, 3)
        }
        if (flags & kMotionMirrorHigh) {
            SWAP_PAIRS(sHigh0, 3)
        }
        break;
    case 1:
        if (flags & kMotionMirrorLow) {
            SWAP_PAIRS(sLow1, 4)
        }
        if (flags & kMotionMirrorHigh) {
            SWAP_PAIRS(sHigh1, 4)
        }
        break;
    case 2:
        if (flags & kMotionMirrorLow) {
            SWAP_PAIRS(sLow2, 7)
        }
        if (flags & kMotionMirrorHigh) {
            SWAP_PAIRS(sHigh2, 6)
        }
        break;
    case 3:
        if (flags & kMotionMirrorHigh) {
            SWAP_PAIRS(sHigh3, 16)
        }
        break;
    }
}
