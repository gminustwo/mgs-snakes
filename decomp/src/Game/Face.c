#include "Engine/Matrix.h"
#include "Engine/Resource.h"
#include "Engine/Scratchpad.h"
#include "Game/Face.h"
#include "Game/MotionStream.h"
#include "Runtime/String.h"

/* Moves the bones of a figure's face from pose to pose. */

typedef struct FaceWork {
    u8 x000_[0x410];
    Vec4 mBack;                     /* 0x410  minus the bone's place in the skeleton */
    u8 x420_[0x80];
    Matrix mBones[kFaceFirst + kFaceBones];     /* 0x4A0 */
} FaceWork;
CHECK_OFFSETOF(FaceWork, mBones, 0x4A0);

static void FaceBlend(FaceShape* to, FaceShape* from, FaceShape* goal, f32 part);

static void PlaceBetween(Vec4* to, Vec4* from, Vec4* goal, f32 part) {
    to->x = from->x + part * (goal->x - from->x);
    to->y = from->y + part * (goal->y - from->y);
    to->z = from->z + part * (goal->z - from->z);
}

static void FaceReadPose(Face* face, s32 pose) {
    FaceVec* turns = (FaceVec*)face->mTo.mTurns;
    FaceVec* places = (FaceVec*)face->mTo.mPlaces;
    FaceBone* bone = &face->mFile->mPoses[pose * face->mFile->mBoneCount];
    s32 i;

    for (i = 0; i < kFaceBones; i++) {
        *turns++ = bone->mTurn;
        *places++ = bone->mPlace;
        bone++;
    }
}

void FaceInit(Face* face, s32 name, s32 r5) {
    FacePoses* file;
    s32 i;

    face->mFile = NULL;
    face->mNumber = -1;
    face->mFlags = 0;
    file = ResourceGet(ResourceId(name, 'f'));
    if (file != NULL) {
        face->mFile = file;
        for (i = 0; i < kFaceBones; i++) {
            face->mTo.mPlaces[i] = lbl_7F493220;
            face->mTo.mTurns[i] = lbl_7F493220;
            face->mFrom.mPlaces[i] = lbl_7F493220;
            face->mFrom.mTurns[i] = lbl_7F493220;
            face->mNow.mPlaces[i] = lbl_7F493220;
            face->mNow.mTurns[i] = lbl_7F493220;
        }
    }
}

void FaceBegin(Face* face, s32 number) {
    FaceMotion* motion;
    FaceKey* key;

    if (number < 0 || number >= face->mFile->mCount) {
        face->mNumber = -1;
        motion = NULL;
    } else {
        motion = &face->mFile->mMotions[number];
        face->mNumber = number;
    }
    face->mTime = 0.0f;
    if (motion != NULL && (key = motion->mKeys)->mTime != 0xFFFF) {
        face->mLength = motion->mLength;
        face->mEnd = 0.0f;
        face->mStart = face->mEnd;
        face->mEnd = key->mTime;
        if (face->mStart != face->mEnd) {
            face->mPart = 1.0f / (face->mEnd - face->mStart);
        } else {
            face->mPart = 1.0f;
        }
        memcpy(&face->mFrom, &face->mNow, sizeof(FaceShape));
        FaceReadPose(face, key->mPose);
        face->mKey = key;
        face->mFlags = 1;
    } else {
        face->mLength = 0.0f;
        face->mEnd = 0.0f;
    }
}

void FaceNext(Face* face) {
    FaceKey* key;
    f32 part;

    if (!(face->mFlags & 1)) {
        return;
    }
    fn_7F10F758();
    face->mTime += 5.0f;
    if (face->mTime > face->mEnd && (key = face->mKey)[1].mTime != 0xFFFF) {
        face->mStart = face->mEnd;
        face->mEnd = key[1].mTime;
        memcpy(&face->mFrom, &face->mTo, sizeof(FaceShape));
        FaceReadPose(face, key[1].mPose);
        if (face->mStart != face->mEnd) {
            face->mPart = 1.0f / (face->mEnd - face->mStart);
        } else {
            face->mPart = 1.0f;
        }
        face->mKey = key + 1;
    }
    fn_7F10F75C();
    part = face->mPart * (face->mTime - face->mStart);
    FaceBlend(&face->mNow, &face->mFrom, &face->mTo, part < 1.0f ? part : 1.0f);
    if (face->mTime >= face->mLength) {
        face->mFlags &= ~1;
        face->mNumber = -1;
    }
}

void FacePlace(BodyShadow* figure, Face* face) {
    FaceWork* work = (FaceWork*)gScratchpad;
    s32 i;
    Vec4* turn = face->mNow.mTurns;
    Vec4* place = face->mNow.mPlaces;
    Matrix* bones = figure->mMatrices[figure->mBuffer];
    Matrix* matrix = &work->mBones[kFaceFirst];
    SkeletonBone* bone = &figure->mSkeleton->mBones[kFaceFirst];
    Matrix* parent;

    work->mBack.w = 1.0f;
    for (i = kFaceFirst; i < kFaceFirst + kFaceBones; i++) {
        fn_7F113430(matrix, turn);
        matrix->mRow[3].x = bone->mPlace.x + place->x;
        matrix->mRow[3].y = bone->mPlace.y + place->y;
        matrix->mRow[3].z = bone->mPlace.z + place->z;
        if (bone->mParent < kFaceFirst) {
            parent = &bones[bone->mParent];
        } else {
            parent = &work->mBones[bone->mParent];
        }
        PSMTX44Concat(matrix, parent, matrix);
        work->mBack.x = -bone->mPlace.x;
        work->mBack.y = -bone->mPlace.y;
        work->mBack.z = -bone->mPlace.z;
        MatrixApply(matrix, &work->mBack, &matrix->mRow[3]);
        bones[i] = *matrix;
        turn++;
        place++;
        bone++;
        matrix++;
    }
}

static void FaceBlend(FaceShape* to, FaceShape* from, FaceShape* goal, f32 part) {
    s32 i;
    Vec4* toTurn = to->mTurns;
    Vec4* fromTurn = from->mTurns;
    Vec4* goalTurn = goal->mTurns;
    Vec4* toPlace = to->mPlaces;
    Vec4* fromPlace = from->mPlaces;
    Vec4* goalPlace = goal->mPlaces;

    for (i = 0; i < kFaceBones; i++) {
        fn_7F11383C(toTurn, fromTurn, goalTurn, part);
        PlaceBetween(toPlace, fromPlace, goalPlace, part);
        fn_7F1139E4(toTurn, toTurn);
        toTurn++;
        fromTurn++;
        goalTurn++;
        toPlace++;
        fromPlace++;
        goalPlace++;
    }
}
