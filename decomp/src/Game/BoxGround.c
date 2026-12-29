#include "Engine/Math.h"
#include "Engine/Matrix.h"
#include "Engine/ObjectDraw.h"
#include "Game/BoxGround.h"
#include "Game/PutTools.h"
#include "Sdk/MTX.h"

/* Small things and the boxes they lie on. */

CollideBox* fn_7F33AF4C(CollideBox* boxes, Vec4* at, Vec4* way, f32 depth, f32 length) {
    CollideBox* last;
    CollideBox* box;
    Vec4 place;
    Vec4 down;

    place = *at;
    down.z = down.x = 0.0f;
    down.y = -depth;
    last = lbl_805814F0;
    if (boxes != NULL) {
        fn_7F32A51C(boxes, &place, &down, &lbl_7F48A658, &lbl_7F493220);
    } else {
        fn_7F32A8B4(&place, &down, &lbl_7F48A658, &lbl_7F493220);
    }
    box = lbl_805814F0;
    lbl_805814F0 = last;
    return box;
}

s32 fn_7F33B008(CollideBox* boxes, Vec4* at, Vec4* way, f32 depth, f32 length) {
    CollideBox* box;

    if (lbl_805814F0 != NULL && (box = fn_7F33AF4C(boxes, at, way, depth, length)) != NULL) {
        if (box == lbl_805814F0) {
            return 0;
        }
        if (way != NULL) {
            PSVEC4Subtract(at, &lbl_805814F0->mLocal.mRow[3], way);
            way->y = 0.0f;
            VecNormalize(way, way);
            PSVEC4Scale(way, way, length);
        }
        return 1;
    }
    return 0;
}

s32 fn_7F33B0D0(Matrix* to, Vec4* at, s32 pitches, s32 yaws, f32 spread, CollideBox* boxes, Vec4* size) {
    Vec4 place = *at;
    Vec4 down;
    s16 pitch, yaw;

    place.x += spread * RandomBothWays();
    place.z += spread * RandomBothWays();
    down.z = down.x = 0.0f;
    down.y = -2000.0f;
    if ((fn_7F32A51C(boxes, &place, &down, &lbl_7F48A658, size) & 1) && !fn_7F33B008(boxes, &place, NULL, 3000.0f, 0.0f)) {
        yaw = yaws & Random();
        pitch = pitches & Random();
        MatrixTurnXY(to, &kIdentity, pitch, yaw);
        MatrixMoveBy(to, &place);
        return 1;
    }
    return 0;
}

void fn_7F33B3AC(Object* object, const Matrix* turn, Vec4* size) {
    s32 k, i;
    ObjectPart* part = object->mParts;
    Vec4 at;
    Vec4 min;
    Vec4 max;

    min.x = min.y = min.z = 60000.0f;
    max.x = max.y = max.z = -60000.0f;
    at.w = 0.0f;
    i = object->mPartCount;
    while (--i >= 0) {
        k = 8;
        while (--k >= 0) {
            at.x = k & 1 ? part->mModel->mMax.x : part->mModel->mMin.x;
            at.y = k & 2 ? part->mModel->mMax.y : part->mModel->mMin.y;
            at.z = k & 4 ? part->mModel->mMax.z : part->mModel->mMin.z;
            MatrixApply(turn, &at, &at);
            if (min.x > at.x) {
                min.x = at.x;
            }
            if (min.y > at.y) {
                min.y = at.y;
            }
            if (min.z > at.z) {
                min.z = at.z;
            }
            if (max.x < at.x) {
                max.x = at.x;
            }
            if (max.y < at.y) {
                max.y = at.y;
            }
            if (max.z < at.z) {
                max.z = at.z;
            }
        }
        part++;
    }
    PSVEC4Subtract(&max, &min, size);
    PSVEC4Scale(size, size, 0.5f);
}
