#include "Engine/Matrix.h"
#include "Engine/VectorWork.h"
#include "Game/Hanging.h"
#include "Game/TurnBetween.h"

/* A thing that hangs on one part of a body and points to a place on another. */

s32 HangBetweenMeasure(Object* object, HangBetween* self) {
    ModelPart* part = object->mModel->mLevel->mParts;

    if (AbsF(part->mMin.x) < AbsF(part->mMax.x)) {
        self->mAxis.x = part->mMax.x;
    } else {
        self->mAxis.x = part->mMin.x;
    }
    if (AbsF(part->mMin.y) < AbsF(part->mMax.y)) {
        self->mAxis.y = part->mMax.y;
    } else {
        self->mAxis.y = part->mMin.y;
    }
    if (AbsF(part->mMin.z) < AbsF(part->mMax.z)) {
        self->mAxis.z = part->mMax.z;
    } else {
        self->mAxis.z = part->mMin.z;
    }
    if (AbsF(self->mAxis.x) > AbsF(self->mAxis.y)) {
        if (AbsF(self->mAxis.x) > AbsF(self->mAxis.z)) {
            self->mAxis.y = self->mAxis.z = 0.0f;
        } else {
            self->mAxis.x = self->mAxis.y = 0.0f;
        }
    } else {
        if (AbsF(self->mAxis.y) > AbsF(self->mAxis.z)) {
            self->mAxis.x = self->mAxis.z = 0.0f;
        } else {
            self->mAxis.x = self->mAxis.y = 0.0f;
        }
    }
    self->mAxis.w = 0.0f;
    self->mIsNew = 1;
    return 1;
}

typedef struct BetweenWork {
    Matrix mMatrix;                 /* 0x00 */
    Vec4 mBefore;                   /* 0x40  quaternions */
    Vec4 mTurn;                     /* 0x50 */
    Vec4 mFrom;                     /* 0x60 */
    Vec4 mTo;                       /* 0x70 */
} BetweenWork;
CHECK_SIZEOF(BetweenWork, 0x80);

void HangBetweenMove(Object* object, HangBetween* self) {
    BetweenWork* work;
    s32 i;

    ScratchReset();
    work = ScratchTake(sizeof(BetweenWork));
    gVuMatrix = *self->mPartMatrix;
    gVuVec = self->mPlace;
    gVuMatrix2 = self->mTurn;
    MatrixApply(&gVuMatrix, &gVuVec, &gVuVec);
    *(Vec4*)&gVuMatrix.mRow[3].x = gVuVec;
    work->mFrom = gVuVec;
    PSMTX44Concat(&gVuMatrix2, &gVuMatrix, &gVuMatrix3);
    gVuMatrix = *self->mEndMatrix;
    gVuVec = self->mEnd;
    work->mMatrix = gVuMatrix3;
    MatrixApply(&gVuMatrix, &gVuVec, &gVuVec);
    object->mMatrix = gVuMatrix3;
    work->mTo = gVuVec;
    fn_7F11365C(&work->mBefore, &work->mMatrix);
    TurnToPointOf(&work->mTurn, &work->mFrom, &work->mTo, &work->mMatrix, &self->mAxis);
    self->mLastTurn = work->mTurn;
    fn_7F113AB0(&work->mTurn, &work->mTurn, &work->mBefore);
    fn_7F113430(&object->mParts[0].mMatrix, &work->mTurn);
    object->mParts[0].mMatrix.mRow[3] = work->mFrom;
    if (object->mPartCount > 1) {
        gVuMatrix3 = object->mParts[0].mMatrix;
        work->mFrom.x = object->mModel->mLevel->mParts[1].x20_.x;
        work->mFrom.y = object->mModel->mLevel->mParts[1].x20_.y;
        work->mFrom.z = object->mModel->mLevel->mParts[1].x20_.z;
        work->mFrom.w = 1.0f;
        gVuVec = work->mFrom;
        for (i = 1; i < object->mPartCount; i++) {
            MatrixApply(&gVuMatrix3, &gVuVec, &gVuVec2);
            object->mParts[i].mMatrix = gVuMatrix3;
            /* the next one's; behind the last one this reads what follows */
            work->mFrom.x = object->mModel->mLevel->mParts[i + 1].x20_.x;
            work->mFrom.y = object->mModel->mLevel->mParts[i + 1].x20_.y;
            work->mFrom.z = object->mModel->mLevel->mParts[i + 1].x20_.z;
            object->mParts[i].mMatrix.mRow[3] = gVuVec2;
            gVuVec = work->mFrom;
        }
    }
    ScratchGiveBack();
}
