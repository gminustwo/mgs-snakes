#include "Game/PartPush.h"
#include "Engine/Math.h"
#include "Engine/Matrix.h"
#include "Sdk/MTX.h"


s32 fn_7F0FB360(Vec4* at, Vec4* before, ModelPart* part, Matrix* matrix, Matrix* inverse, f32 size) {
    s32 isIn = 0;
    Vec4 sum;
    Vec4 room;
    Vec4 limit;
    Vec4 far;
    Vec4 point;
    Vec4 middle;
    Vec4 half;
    Vec4 pointSquare;
    Vec4 lastSquare;
    Vec4 last;
    Vec4 a;
    Vec4 b;

    sum.x = part->mMin.x + part->mMax.x;
    sum.y = part->mMin.y + part->mMax.y;
    sum.z = part->mMin.z + part->mMax.z;
    room.x = part->mMax.x - part->mMin.x;
    room.y = part->mMax.y - part->mMin.y;
    room.z = part->mMax.z - part->mMin.z;
    PointApply(&point, inverse, at);
    MatrixApply(inverse, before, &last);
    PSVECScale(&sum, &middle, 0.5f);
    PSVECScale(&room, &half, 0.5f * size);
    PSVECSubtract(&point, &middle, &point);
    PSVECSubtract(&last, &middle, &last);
    fn_7F115684(&half, &half, &half);
    fn_7F115684(&pointSquare, &point, &point);
    fn_7F115684(&lastSquare, &last, &last);
    half.w = 1.0f;
    /* x*x / (a*a) + y*y / (b*b) + z*z / (c*c) < 1, all times a*a * b*b * c*c */
    a.x = half.z * (half.x * half.y);
    a.y = half.w * (half.y * half.z);
    a.z = half.x * (half.z * half.w);
    a.w = half.y * (half.w * half.x);
    half.x = a.y;
    half.y = a.z;
    half.z = a.w;
    half.w = a.x;
    fn_7F115684(&a, &half, &pointSquare);
    a.w = a.z + (a.x + a.y);
    fn_7F115684(&b, &half, &lastSquare);
    b.w = b.z + (b.x + b.y);
    limit = half;
    far = a;
    if (limit.w > far.w) {
        isIn = 1;
        if (b.w == 0.0f) {
            b.w = 0.00001f;
        }
        PSVECScale(&last, &last, sqrtf(half.w / b.w));
        PSVECAdd(&last, &middle, &last);
        MatrixApply(matrix, &last, at);
    }
    return isIn;
}

