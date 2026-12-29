#include "Engine/Matrix.h"
#include "Engine/Memory.h"
#include "Engine/VectorWork.h"
#include "Game/Hanging.h"

/* A thing that follows the part it hangs on some frames late. */

s32 HangLaterAlloc(HangLater* self) {
    self->mNow = 0;
    self->mIsNew = 1;
    if (self->mDelay == 0) {
        return 1;
    }
    if ((self->mMatrices = GV_AllocMemory(self->mDelay * (sizeof(Matrix) + sizeof(f32)))) == NULL) {
        return 0;
    }
    self->mHeights = (f32*)&self->mMatrices[self->mDelay];
    return 1;
}

void HangLaterReset(HangLater* self) {
    Vec4 place;
    s32 i;

    gVuMatrix = *self->mPartMatrix;
    gVuVec = self->mPlace;
    gVuMatrix2 = self->mTurn;
    MatrixApply(&gVuMatrix, &gVuVec, &gVuVec);
    PSMTX44Concat(&gVuMatrix2, &gVuMatrix, &gVuMatrix3);
    place = gVuVec;
    for (i = 0; i < self->mDelay; i++) {
        self->mMatrices[i] = gVuMatrix3;
        self->mHeights[i] = place.y;
    }
}

void HangLaterFree(HangLater* self) {
    if (self->mMatrices != NULL) {
        GV_FreeMemory(self->mMatrices);
    }
}

/* The turn is the late one, the place is the part's; but it goes up and down by no more than 20 in a frame. */
void HangLaterMove(Object* object, HangLater* self) {
    f32 height = self->mHeights[self->mNow];
    s32 i;

    gVuMatrix = *self->mPartMatrix;
    if (self->mDelay == 0) {
        gVuMatrix2 = self->mTurn;
        gVuVec2 = self->mPlace;
        PSMTX44Concat(&gVuMatrix2, &gVuMatrix, &gVuMatrix3);
        MatrixApply(&gVuMatrix, &gVuVec2, &gVuVec2);
        object->mParts[0].mMatrix = gVuMatrix3;
        object->mMatrix = gVuMatrix3;
    } else {
        object->mParts[0].mMatrix = self->mMatrices[self->mNow];
        object->mMatrix = self->mMatrices[self->mNow];
        gVuMatrix2 = self->mTurn;
        gVuVec2 = self->mPlace;
        PSMTX44Concat(&gVuMatrix2, &gVuMatrix, &gVuMatrix3);
        MatrixApply(&gVuMatrix, &gVuVec2, &gVuVec2);
        self->mMatrices[self->mNow] = gVuMatrix3;
    }
    object->mParts[0].mMatrix.mRow[3] = gVuVec2;
    object->mMatrix.mRow[3] = gVuVec2;
    self->mHeights[self->mNow] = object->mMatrix.mRow[3].y;
    if (height < self->mHeights[self->mNow] - 20.0f) {
        height = self->mHeights[self->mNow] - 20.0f;
    } else if (height > self->mHeights[self->mNow] + 20.0f) {
        height = self->mHeights[self->mNow] + 20.0f;
    }
    object->mMatrix.mRow[3].y = object->mParts[0].mMatrix.mRow[3].y = height;
    self->mNow++;
    if (self->mNow >= self->mDelay) {
        self->mNow = 0;
    }
    if (object->mPartCount > 1) {
        Vec4 at;

        gVuMatrix3 = object->mParts[0].mMatrix;
        at.x = object->mModel->mLevel->mParts[1].x20_.x;
        at.y = object->mModel->mLevel->mParts[1].x20_.y;
        at.z = object->mModel->mLevel->mParts[1].x20_.z;
        at.w = 1.0f;
        gVuVec = at;
        for (i = 1; i < object->mPartCount; i++) {
            MatrixApply(&gVuMatrix3, &gVuVec, &gVuVec2);
            object->mParts[i].mMatrix = gVuMatrix3;
            /* its own once more, not the next one's: the third part comes too low */
            at.x = object->mModel->mLevel->mParts[i].x20_.x;
            at.y = object->mModel->mLevel->mParts[i].x20_.y;
            at.z = object->mModel->mLevel->mParts[i].x20_.z;
            object->mParts[i].mMatrix.mRow[3] = gVuVec2;
            gVuVec = at;
        }
    }
}

/* The same without that limit. */
void HangLaterMoveFree(Object* object, HangLater* self) {
    s32 i;

    gVuMatrix = *self->mPartMatrix;
    if (self->mDelay == 0) {
        gVuMatrix2 = self->mTurn;
        gVuVec2 = self->mPlace;
        PSMTX44Concat(&gVuMatrix2, &gVuMatrix, &gVuMatrix3);
        MatrixApply(&gVuMatrix, &gVuVec2, &gVuVec2);
        object->mParts[0].mMatrix = gVuMatrix3;
        object->mMatrix = gVuMatrix3;
    } else {
        object->mParts[0].mMatrix = self->mMatrices[self->mNow];
        object->mMatrix = self->mMatrices[self->mNow];
        gVuMatrix2 = self->mTurn;
        gVuVec2 = self->mPlace;
        PSMTX44Concat(&gVuMatrix2, &gVuMatrix, &gVuMatrix3);
        MatrixApply(&gVuMatrix, &gVuVec2, &gVuVec2);
        self->mMatrices[self->mNow] = gVuMatrix3;
    }
    object->mParts[0].mMatrix.mRow[3] = gVuVec2;
    object->mMatrix.mRow[3] = gVuVec2;
    self->mNow++;
    if (self->mNow >= self->mDelay) {
        self->mNow = 0;
    }
    if (object->mPartCount > 1) {
        Vec4 at;

        gVuMatrix3 = object->mParts[0].mMatrix;
        at.x = object->mModel->mLevel->mParts[1].x20_.x;
        at.y = object->mModel->mLevel->mParts[1].x20_.y;
        at.z = object->mModel->mLevel->mParts[1].x20_.z;
        at.w = 1.0f;
        gVuVec = at;
        for (i = 1; i < object->mPartCount; i++) {
            MatrixApply(&gVuMatrix3, &gVuVec, &gVuVec2);
            object->mParts[i].mMatrix = gVuMatrix3;
            at.x = object->mModel->mLevel->mParts[i + 1].x20_.x;
            at.y = object->mModel->mLevel->mParts[i + 1].x20_.y;
            at.z = object->mModel->mLevel->mParts[i + 1].x20_.z;
            object->mParts[i].mMatrix.mRow[3] = gVuVec2;
            gVuVec = at;
        }
    }
}
