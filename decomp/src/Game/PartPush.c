#include "Game/PartPush.h"
#include "Engine/Matrix.h"
#include "Engine/VectorWork.h"

static void SquareVec(void) {
    gVuVec.x = gVuVec.x * gVuVec.x;
    gVuVec.y = gVuVec.y * gVuVec.y;
    gVuVec.z = gVuVec.z * gVuVec.z;
}

static void SquareVec3(void) {
    gVuVec3.x = gVuVec3.x * gVuVec3.x;
    gVuVec3.y = gVuVec3.y * gVuVec3.y;
    gVuVec3.z = gVuVec3.z * gVuVec3.z;
}

/* yz, xz, xy, xyz */
static void ProductsOfVec3(void) {
    Vec4 products;

    products.x = gVuVec3.y * gVuVec3.z;
    products.y = gVuVec3.x * gVuVec3.z;
    products.z = gVuVec3.x * gVuVec3.y;
    products.w = gVuVec3.z * (gVuVec3.x * gVuVec3.y);
    gVuVec3 = products;
}

s32 PartPush(Vec4* at, ModelPart* part, const Matrix* matrix, const Matrix* inverse, f32 size) {
    s32 moved = 0;
    Vec4 middle, half, limit, place;
    f32 length;

    middle.x = part->mMin.x + part->mMax.x;
    middle.y = part->mMin.y + part->mMax.y;
    middle.z = part->mMin.z + part->mMax.z;
    half.x = part->mMax.x - part->mMin.x;
    half.y = part->mMax.y - part->mMin.y;
    half.z = part->mMax.z - part->mMin.z;
    gVuVec = *at;
    gVuMatrix = *inverse;
    gVuVec.w = 1.0f;
    gVuVec2 = middle;
    gVuVec3 = half;
    MatrixApply(&gVuMatrix, &gVuVec, &gVuVec);
    PSVECScale(&gVuVec2, &gVuVec2, 0.5f);
    PSVECScale(&gVuVec3, &gVuVec3, 0.5f * size);
    PSVECSubtract(&gVuVec, &gVuVec2, &gVuVec);
    SquareVec3();
    place = gVuVec;
    SquareVec();
    ProductsOfVec3();
    length = PSVECDotProduct(&gVuVec, &gVuVec3);
    limit = gVuVec3;
    if (length < limit.w) {
        gVuQuotient = sqrtf(limit.w / length);
        gVuVec = place;
        gVuMatrix = *matrix;
        PSVECScale(&gVuVec, &gVuVec, gVuQuotient);
        PSVECAdd(&gVuVec, &gVuVec2, &gVuVec);
        MatrixApply(&gVuMatrix, &gVuVec, &gVuVec);
        moved = 1;
        *at = gVuVec;
    }
    return moved;
}

s32 PartsPushSlow(Vec4* to, Vec4* from, Object* object, f32 size) {
    Matrix inverse;
    Matrix* matrix;
    ModelPart* parts = object->mModel->mLevel->mParts;
    s32 count = object->mPartCount;
    s32 i;
    s32 moved = 0;

    *to = *from;
    for (i = 0; i < count; i++) {
        matrix = &object->mParts[i].mMatrix;
        MatrixInvertTo(&inverse, matrix);
        moved |= PartPush(to, &parts[i], matrix, &inverse, size);
    }
    return moved;
}

s32 PartsPush(Vec4* to, Vec4* from, Object* object, f32 size, Matrix* inverses) {
    ModelPart* parts = object->mModel->mLevel->mParts;
    s32 count = object->mPartCount;
    s32 i;
    s32 moved = 0;

    *to = *from;
    for (i = 0; i < count; i++) {
        moved |= PartPush(to, &parts[i], &object->mParts[i].mMatrix, &inverses[i], size);
    }
    return moved;
}

s32 PartsPushOfModel(Vec4* to, Vec4* from, Model* model, Object* object, f32 size, Matrix* inverses) {
    ModelPart* parts = model->mLevel->mParts;
    s32 count = object->mPartCount;
    s32 i;
    s32 moved = 0;

    *to = *from;
    for (i = 0; i < count; i++) {
        moved |= PartPush(to, &parts[i], &object->mParts[i].mMatrix, &inverses[i], size);
    }
    return moved;
}

s32 PartNumberPush(Vec4* to, Vec4* from, Object* object, s32 part, Matrix* inverse, f32 size) {
    ModelPart* parts = object->mModel->mLevel->mParts;

    *to = *from;
    return PartPush(to, &parts[part], &object->mParts[part].mMatrix, inverse, size);
}

s32 PartNumberPushOfModel(Vec4* to, Vec4* from, Model* model, Object* object, s32 part, Matrix* inverse, f32 size) {
    ModelPart* parts = model->mLevel->mParts;

    *to = *from;
    return PartPush(to, &parts[part], &object->mParts[part].mMatrix, inverse, size);
}
