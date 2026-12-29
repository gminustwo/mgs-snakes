#include "Game/PartPush.h"

s32 PartsPushBack(Vec4* to, Vec4* from, Vec4* before, Object* object, Matrix* inverses, f32 size) {
    ModelPart* parts = object->mModel->mLevel->mParts;
    s32 count = object->mPartCount;
    s32 i;
    s32 moved = 0;

    *to = *from;
    for (i = 0; i < count; i++) {
        moved |= fn_7F0FB360(to, before, &parts[i], &object->mParts[i].mMatrix, &inverses[i], size);
    }
    return moved;
}

s32 PartsPushBackOfModel(Vec4* to, Vec4* from, Vec4* before, Model* model, Object* object, Matrix* inverses, f32 size) {
    ModelPart* parts = model->mLevel->mParts;
    s32 count = object->mPartCount;
    s32 i;
    s32 moved = 0;

    *to = *from;
    for (i = 0; i < count; i++) {
        moved |= fn_7F0FB360(to, before, &parts[i], &object->mParts[i].mMatrix, &inverses[i], size);
    }
    return moved;
}

s32 PartNumberPushBack(Vec4* to, Vec4* from, Vec4* before, Object* object, s32 part, Matrix* inverse, f32 size) {
    ModelPart* parts = object->mModel->mLevel->mParts;

    *to = *from;
    return fn_7F0FB360(to, before, &parts[part], &object->mParts[part].mMatrix, inverse, size);
}

s32 PartNumberPushBackOfModel(Vec4* to, Vec4* from, Vec4* before, Model* model, Object* object, s32 part, Matrix* inverse, f32 size) {
    ModelPart* parts = model->mLevel->mParts;

    *to = *from;
    return fn_7F0FB360(to, before, &parts[part], &object->mParts[part].mMatrix, inverse, size);
}
