#include "Engine/ObjectDraw.h"

/* A part that the model doesn't have: 0. */
s32 fn_7F22DE1C(Model* model, u32 part) {
    ModelPart* at;
    ModelMesh* mesh;
    s32 i;
    s32 count = 0;

    if (model->mSkeleton <= part) {
        return 0;
    }
    at = &model->mLevel->mParts[part];
    mesh = at->mMeshes;
    for (i = 0; i < at->mMeshCount; i++) {
        count += mesh->mPointCount;
        mesh++;
    }
    return count;
}
