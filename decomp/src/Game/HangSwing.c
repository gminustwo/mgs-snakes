#include "Engine/Matrix.h"
#include "Engine/VectorWork.h"
#include "Game/Hanging.h"
#include "Game/PartPush.h"
#include "Game/TurnBetween.h"

/* A thing that hangs on a part of a body and swings. Its far end is a point that keeps its speed, falls, and is held on the line. */

s32 HangSwingMeasure(Object* object, HangSwing* self) {
    ModelPart* part = object->mModel->mLevel->mParts;

    gVuVec.x = gVuVec.y = gVuVec.z = gVuVec.w = 0.0f;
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
    gVuVec2 = self->mAxis;
    self->mLastPlace = gVuVec;
    PSVECAdd(&gVuVec, &gVuVec2, &gVuVec);
    self->mEnd = gVuVec;
    self->mIsNew = 1;
    return 1;
}

void HangSwingReset(HangSwing* self) {
    gVuVec = self->mPlace;
    gVuMatrix = *self->mPartMatrix;
    MatrixApply(&gVuMatrix, &gVuVec, &gVuVec);
    gVuVec2 = self->mAxis;
    PSVECAdd(&gVuVec2, &gVuVec, &gVuVec2);
    self->mLastPlace = gVuVec;
    self->mEnd = gVuVec2;
}

typedef struct SwingWork {
    Matrix mMatrix;                 /* 0x000  as it hangs without swinging */
    Matrix mTurnMatrix;             /* 0x040 */
    Vec4 mBefore;                   /* 0x080  quaternions */
    Vec4 mBack;                     /* 0x090 */
    u8 xa0_[0x10];
    Vec4 mSpeed;                    /* 0x0B0  of the far end */
    Vec4 mAlong;                    /* 0x0C0  the part of it along the thing, */
    u8 xd0_[0x20];
    Vec4 mAcross;                   /* 0x0F0  and across */
    Vec4 mFrom;                     /* 0x100 */
    Vec4 mTo;                       /* 0x110 */
    Vec4 mTurn;                     /* 0x120  a quaternion */
} SwingWork;
CHECK_SIZEOF(SwingWork, 0x130);

void HangSwingMove(Object* object, HangSwing* self) {
    SwingWork* work;
    Vec4 pushed;
    Vec4 twist;
    Vec4 turn;
    f32 length;
    s32 isFree = 1;
    s32 i;

    ScratchReset();
    work = ScratchTake(sizeof(SwingWork));
    gVuMatrix = *self->mPartMatrix;
    gVuVec = self->mPlace;
    gVuMatrix2 = self->xc0_;
    MatrixApply(&gVuMatrix, &gVuVec, &gVuVec);
    PSVECAdd(&gVuMatrix.mRow[3], &gVuVec, &gVuMatrix.mRow[3]);
    PSMTX44Concat(&gVuMatrix2, &gVuMatrix, &gVuMatrix3);
    work->mMatrix = gVuMatrix3;
    self->mTurn = gVuMatrix3;
    fn_7F11365C(&work->mBefore, &work->mMatrix);
    fn_7F113B68(&work->mBack, &work->mBefore);
    gVuVec2.x = gVuVec2.y = gVuVec2.z = gVuVec2.w = 0.0f;
    gVuVec3 = self->mSpeed;
    gVuVec = (Vec4){0.0f, kGravity, 0.0f, 0.0f};
    PSVECScale(&gVuVec3, &gVuVec3, self->mKeeps);
    PSVECAdd(&gVuVec2, &gVuVec, &gVuVec2);
    PSVECAdd(&gVuVec2, &gVuVec3, &gVuVec2);
    work->mSpeed = gVuVec2;
    if (self->mBody != NULL && PartsPushSlow(&pushed, &self->mEnd, self->mBody->mObject, self->mPushSize)) {
        Vec4 end = pushed;

        gVuVec = end;
        gVuVec2 = self->mEnd;
        self->mEnd = end;
        PSVECSubtract(&gVuVec, &gVuVec2, &gVuVec);
        gVuVec3 = self->mSpeed;
        PSVECScale(&gVuVec, &gVuVec, DivideByRoot(PSVECSquareMag(&gVuVec), 1.0f));
        length = PSVECDotProduct(&gVuVec, &gVuVec3);
        gVuVec2 = work->mSpeed;
        PSVECScale(&gVuVec, &gVuVec, length * self->mBounce);
        PSVECAdd(&gVuVec2, &gVuVec, &gVuVec2);
        isFree = 0;
        work->mSpeed = gVuVec2;
    }
    gVuVec = self->mEnd;
    gVuVec2 = self->mLastPlace;
    work->mFrom = work->mMatrix.mRow[3];
    self->mLastPlace = work->mMatrix.mRow[3];
    PSVECSubtract(&gVuVec, &gVuVec2, &gVuVec);
    gVuVec3 = work->mSpeed;
    length = PSVECSquareMag(&gVuVec);
    PSVECScale(&gVuVec, &gVuVec, PSVECDotProduct(&gVuVec, &gVuVec3) / length);
    PSVECSubtract(&gVuVec3, &gVuVec, &gVuVec3);
    work->mAlong = gVuVec;
    work->mAcross = gVuVec3;
    gVuVec3 = work->mAcross;
    gVuVec2 = self->mSpeed;
    gVuVec = self->mEnd;
    PSVECAdd(&gVuVec2, &gVuVec3, &gVuVec2);
    PSVECAdd(&gVuVec, &gVuVec2, &gVuVec);
    work->mTo = gVuVec;
    TurnToPointOf(&turn, &work->mFrom, &work->mTo, &work->mMatrix, &self->mAxis);
    fn_7F113AB0(&turn, &turn, &work->mBefore);
    fn_7F113AB0(&work->mTurn, &work->mBack, &turn);
    switch (self->mWayCount) {
    case 0:
        break;
    case 1:
        twist = self->mWays;
        fn_7F113E2C(&work->mTurn, &turn, &twist);
        work->mTurn = twist;
        break;
    case 2:
        break;
    }
    if (isFree && work->mTurn.w < self->mCos) {
        length = DivideByRoot(1.0f - work->mTurn.w * work->mTurn.w, self->mSin);
        work->mTurn.x *= length;
        work->mTurn.y *= length;
        work->mTurn.z *= length;
        work->mTurn.w = self->mCos;
    }
    fn_7F113430(&work->mTurnMatrix, &work->mTurn);
    gVuMatrix = work->mMatrix;
    gVuMatrix2 = work->mTurnMatrix;
    PSMTX44Concat(&gVuMatrix2, &gVuMatrix, &gVuMatrix3);
    gVuVec2 = self->mLastPlace;
    gVuVec = gVuMatrix3.mRow[3];
    object->mParts[0].mMatrix = gVuMatrix3;
    object->mMatrix = gVuMatrix3;
    self->mLastPlace = gVuVec;
    PSVECSubtract(&gVuVec, &gVuVec2, &gVuVec);
    self->x178_ = gVuVec;
    gVuVec = self->mAxis;
    gVuVec.w = 1.0f;
    MatrixApply(&gVuMatrix3, &gVuVec, &gVuVec);
    gVuVec2 = self->mEnd;
    self->mEnd = gVuVec;
    PSVECSubtract(&gVuVec, &gVuVec2, &gVuVec);
    self->mSpeed = gVuVec;
    if (object->mPartCount > 1) {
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
