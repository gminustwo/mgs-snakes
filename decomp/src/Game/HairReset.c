#include "Game/Hair.h"
#include "Engine/Matrix.h"
#include "Engine/VectorWork.h"
#include "Game/SoundPlace.h"
#include "Sdk/MTX.h"

/* The point goes where its offset puts it, seen from the one it hangs on. */
#define PLACE_POINT(hair, i)                                                \
    parent = hair->mParentOf[i];                                            \
    gVuVec = hair->mOffsets[i];                                             \
    gVuMatrix = hair->mMatrices[parent];                                    \
    MatrixApply(&gVuMatrix, &gVuVec, &gVuVec);                              \
    hair->mMatrices[i] = gVuMatrix;                                         \
    hair->mPoints[i] = gVuVec;                                              \
    hair->mMatrices[i].mRow[3] = gVuVec

#define STOP_POINT(hair, i)                                                                     \
    ((Ints4*)&hair->mSpeeds[i])->x = ((Ints4*)&hair->mSpeeds[i])->y =                           \
        ((Ints4*)&hair->mSpeeds[i])->z = ((Ints4*)&hair->mSpeeds[i])->w = 0

void fn_7F305A40(HairPart* hair) {
    s32 roots = hair->mRootCount;
    s32 count;
    s32 i;
    s32 parent;

    if (hair->mParents[0] != NULL) {
        for (i = 0; i < roots; i++) {
            if (hair->mParents[i] == NULL) {
                PLACE_POINT(hair, i);
            } else {
                gVuMatrix = *hair->mParents[i];
                gVuMatrix2 = hair->mMatrix;
                PSMTX44Concat(&gVuMatrix2, &gVuMatrix, &gVuMatrix3);
                hair->mMatrices[i] = gVuMatrix3;
                hair->mPoints[i] = hair->mMatrices[i].mRow[3];
            }
            STOP_POINT(hair, i);
        }
    } else {
        hair->mMatrices[0] = hair->mMatrix;
        hair->mPoints[0] = hair->mMatrices[0].mRow[3];
        STOP_POINT(hair, 0);
    }
    count = hair->mPointCount;
    for (; roots < count; roots++) {
        PLACE_POINT(hair, roots);
        STOP_POINT(hair, roots);
    }
    if (hair->mBody != NULL) {
        hair->mBodyAt = hair->mBody->mObject->mMatrix.mRow[3];
    }
}

void fn_7F305EE4(Target* attack, Target* target, void* speed) {
    Vec4* to = speed;

    if (attack->mDamage != NULL) {
        PSVECAdd(to, attack->mDamage, to);
        SoundPlayAt(0x520, &target->mMatrix.mRow[3], 1);
    }
    target->mHit = 0;
}
