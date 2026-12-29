#include "Engine/Script.h"
#include "Engine/VectorWork.h"
#include "Game/BoneChain.h"
#include "Sdk/MTX.h"
#include "Engine/Matrix.h"

s32 ScriptModelName(s32* name) {
    if (ScriptFind('n') != NULL) {
        *name = ScriptNextNumber();
    } else {
        return 0;
    }
    return 1;
}

/* The forces are worked out from the last bone up: each holds its own weight and all those below it. */
void BoneChainReset(Object* object, BoneChain* chain) {
    f32 x, y;
    ModelPart* parts = object->mModel->mLevel->mParts;
    Vec4 way;
    f32 z;
    s32 count = object->mModel->mSkeleton;          /* here the number of its bones */
    s32 i;

    if (chain->mParent != NULL) {
        gVuMatrix = *chain->mParent;
        gVuMatrix2 = chain->mMatrix;
        PSMTX44Concat(&gVuMatrix2, &gVuMatrix, &gVuMatrix3);
    } else {
        gVuMatrix3 = chain->mMatrix;
    }
    gVuVec.x = gVuVec.y = gVuVec.z = gVuVec.w = 0.0f;
    gVuVec3.x = gVuVec3.y = gVuVec3.z = gVuVec3.w = 0.0f;
    gVuVec.w = 1.0f;
    for (i = 0; i < count; i++) {
        way.x = parts[i].x20_.x;
        way.y = parts[i].x20_.y;
        way.z = parts[i].x20_.z;
        gVuVec2 = way;                              /* its w is never set */
        PSVECAdd(&gVuVec, &gVuVec2, &gVuVec);
        MatrixApply(&gVuMatrix3, &gVuVec, &gVuVec3);
        chain->mPoints[i] = gVuVec3;
    }
    z = y = x = 0.0f;
    for (i = count - 1; i >= 0; i--) {
        f32 wayX = parts[i].x20_.x;
        f32 scale;
        f32 length = parts[i].x20_.y;
        f32 wayZ = parts[i].x20_.z;

        y += kGravity;
        if (0.0f == length) {
            length = 0.0001f;
        }
        scale = -y / length;
        wayX *= scale;
        length *= scale;
        wayZ *= scale;
        chain->mForces[i].x = -(x + wayX);
        chain->mForces[i].y = 0.0f;
        chain->mForces[i].z = -(z + wayZ);
        chain->mForces[i].w = 0.0f;
        x = -wayX;
        y = -length;
        z = -wayZ;
    }
    if (chain->mBody != NULL) {
        if (chain->x80_) {
            gVuVec = object->mParts[1].x120_;
            MatrixApply(&gVuMatrix, &gVuVec, &gVuVec);
            chain->mRoot = gVuVec;
        } else {
            chain->mRoot = gVuMatrix.mRow[3];
        }
    }
}
