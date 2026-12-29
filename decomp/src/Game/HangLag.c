#include "Engine/Matrix.h"
#include "Engine/Memory.h"
#include "Engine/VectorWork.h"
#include "Game/Hanging.h"
#include "Game/TurnBetween.h"

/* A thing that hangs on a part with one end; the other one is drawn to where it was some frames ago. */

void HangLagMeasure(Object* object, HangLag* self) {
    ModelPart* part = object->mModel->mLevel->mParts;
    f32 x, y, z;

    gVuVec.x = gVuVec.y = gVuVec.z = gVuVec.w = 0.0f;
    if (fabsf(part->mMin.x) < fabsf(part->mMax.x)) {
        self->mAxis.x = part->mMax.x;
    } else {
        self->mAxis.x = part->mMin.x;
    }
    x = fabsf(self->mAxis.x);
    if (fabsf(part->mMin.y) < fabsf(part->mMax.y) + 0.2f) {
        self->mAxis.y = part->mMax.y;
    } else {
        self->mAxis.y = part->mMin.y;
    }
    y = fabsf(self->mAxis.y);
    if (fabsf(part->mMin.z) < fabsf(part->mMax.z)) {
        self->mAxis.z = part->mMax.z;
    } else {
        self->mAxis.z = part->mMin.z;
    }
    z = fabsf(self->mAxis.z);
    if (x > y) {
        if (x > z) {
            self->mAxis.y = self->mAxis.z = 0.0f;
        } else {
            self->mAxis.x = self->mAxis.y = 0.0f;
        }
    } else {
        if (y > z) {
            self->mAxis.x = self->mAxis.z = 0.0f;
        } else {
            self->mAxis.x = self->mAxis.y = 0.0f;
        }
    }
    self->mAxis.w = 1.0f;
    self->mIsNew = 1;
}

s32 HangLagAlloc(HangLag* self) {
    if ((self->mEnds = GV_AllocMemory(self->mDelay * sizeof(Vec4))) == NULL) {
        return 0;
    }
    return 1;
}

Vec4 lbl_80581360;                  /* HangLagReset sets it, nobody reads it */

void HangLagReset(HangLag* self) {
    s32 i;

    gVuMatrix3 = self->mTurn;
    gVuMatrix2 = *self->mPartMatrix;
    lbl_80581360 = self->mPlace;
    gVuVec = self->mAxis;
    PSMTX44Concat(&gVuMatrix3, &gVuMatrix2, &gVuMatrix);
    MatrixApply(&gVuMatrix, &gVuVec, &gVuVec);
    for (i = 0; i < self->mDelay; i++) {
        self->mEnds[i] = gVuVec;
    }
}

void HangLagFree(HangLag* self) {
    if (self->mEnds != NULL) {
        GV_FreeMemory(self->mEnds);
    }
}

typedef struct LagWork {
    Matrix mTurn;                   /* 0x00 */
    Matrix mMatrix;                 /* 0x40 */
    Vec4 mRotation;                 /* 0x80  a quaternion */
    Vec4 mPlace;                    /* 0x90 */
    Vec4 mOldEnd;                   /* 0xA0 */
    Vec4 mWay;                      /* 0xB0 */
} LagWork;
CHECK_SIZEOF(LagWork, 0xC0);

void HangLagMove(Object* object, HangLag* self) {
    LagWork* work;
    s32 i;

    ScratchReset();
    work = ScratchTake(sizeof(LagWork));
    gVuVec2 = self->mPlace;
    gVuVec = self->mAxis;
    gVuMatrix3 = self->mTurn;
    gVuMatrix2 = *self->mPartMatrix;
    gVuMatrix3.mRow[3] = gVuVec2;
    MatrixApply(&gVuMatrix2, &gVuVec2, &gVuVec2);
    PSMTX44Concat(&gVuMatrix3, &gVuMatrix2, &gVuMatrix);
    work->mOldEnd = self->mEnds[self->mNow];
    MatrixApply(&gVuMatrix, &gVuVec, &gVuVec);
    work->mPlace = gVuVec2;
    self->mEnds[self->mNow] = gVuVec;
    PSVECSubtract(&gVuVec, &gVuVec2, &gVuVec);
    work->mMatrix = gVuMatrix;
    work->mWay = gVuVec;
    TurnToPoint(&work->mRotation, &work->mPlace, &work->mOldEnd, &work->mWay);
    if (work->mRotation.w < self->mCos) {
        f32 scale = DivideByRoot(1.0f - work->mRotation.w * work->mRotation.w, self->mSin);

        work->mRotation.x *= scale;
        work->mRotation.y *= scale;
        work->mRotation.z *= scale;
        work->mRotation.w = self->mCos;
    }
    fn_7F113430(&work->mTurn, &work->mRotation);
    gVuMatrix2 = work->mTurn;
    gVuMatrix3 = work->mMatrix;
    PSMTX44Concat(&gVuMatrix3, &gVuMatrix2, &gVuMatrix);
    object->mMatrix = gVuMatrix;
    object->mParts[0].mMatrix = gVuMatrix;
    object->mMatrix.mRow[3] = work->mPlace;
    object->mParts[0].mMatrix.mRow[3] = work->mPlace;
    self->mNow++;
    if (self->mNow >= self->mDelay) {
        self->mNow = 0;
    }
    if (object->mPartCount > 1) {
        gVuMatrix3 = object->mParts[0].mMatrix;
        work->mPlace.x = object->mModel->mLevel->mParts[1].x20_.x;
        work->mPlace.y = object->mModel->mLevel->mParts[1].x20_.y;
        work->mPlace.z = object->mModel->mLevel->mParts[1].x20_.z;
        work->mPlace.w = 1.0f;
        gVuVec = work->mPlace;
        for (i = 1; i < object->mPartCount; i++) {
            MatrixApply(&gVuMatrix3, &gVuVec, &gVuVec2);
            object->mParts[i].mMatrix = gVuMatrix3;
            work->mPlace.x = object->mModel->mLevel->mParts[i + 1].x20_.x;
            work->mPlace.y = object->mModel->mLevel->mParts[i + 1].x20_.y;
            work->mPlace.z = object->mModel->mLevel->mParts[i + 1].x20_.z;
            object->mParts[i].mMatrix.mRow[3] = gVuVec2;
            gVuVec = work->mPlace;
        }
    }
    ScratchGiveBack();
}
