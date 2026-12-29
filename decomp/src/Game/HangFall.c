#include "Engine/Channel.h"
#include "Engine/Matrix.h"
#include "Engine/VectorWork.h"
#include "Game/Hanging.h"
#include "Game/Ground.h"
#include "Game/SoundPlace.h"
#include "Game/Walls.h"

/* A thing that has come off: it flies away and bounces on the ground for three seconds. */

void HangFallStart(Object* object, HangFall* self, Vec4* from) {
    if (object->mParent != NULL) {
        object->mMatrix = *object->mParent;
        object->mParent = NULL;
    }
    gVuVec = object->mMatrix.mRow[3];
    gVuVec2 = *from;
    PSVECSubtract(&gVuVec, &gVuVec2, &gVuVec);
    PSVECScale(&gVuVec, &gVuVec, DivideByRoot(PSVECSquareMag(&gVuVec), 30.0f));
    self->mFrames = 180;
    self->mStep = gVuVec;
    if (self->mStep.y < 0.0f) {
        self->mStep.y = 0.0f;
    }
    fn_7F106A30(gShownGrounds, &object->mMatrix.mRow[3], 3, 0);
    self->mGround = fn_7F106FDC();
    self->mStep.w = 0.0f;
}

s32 HangFallMove(Object* object, HangFall* self) {
    s32 i;

    if (self->mFrames > 0) {
        gVuVec = object->mMatrix.mRow[3];
        gVuVec2 = self->mStep;
        self->mStep.x *= 0.95f;
        self->mStep.z *= 0.95f;
        PSVECAdd(&gVuVec, &gVuVec2, &gVuVec);
        object->mMatrix.mRow[3] = gVuVec;
        object->mParts[0].mMatrix = object->mMatrix;
        if (self->mGround > object->mMatrix.mRow[3].y) {
            if (self->mStep.w == 0.0f) {
                self->mStep.w = 1.0f;
                SoundPlayAt(0x82, &object->mMatrix.mRow[3], 0);
            }
            self->mStep.y *= -0.5f;
            self->mFrames -= 30;
        }
        self->mStep.y += kGravity;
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
                /* its own once more, as in HangLaterMove */
                at.x = object->mModel->mLevel->mParts[i].x20_.x;
                at.y = object->mModel->mLevel->mParts[i].x20_.y;
                at.z = object->mModel->mLevel->mParts[i].x20_.z;
                object->mParts[i].mMatrix.mRow[3] = gVuVec2;
                gVuVec = at;
            }
        }
        self->mFrames--;
        return 1;
    }
    return 0;
}
