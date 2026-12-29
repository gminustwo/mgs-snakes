#include "Game/FigurePush.h"
#include "Engine/Object.h"
#include "Engine/VectorWork.h"
#include "Game/Body.h"
#include "Game/Control.h"
#include "Sdk/MTX.h"

s32 FiguresPush(Vec4* to, Vec4* from, f32 distance) {
    s32 isMoved = 0;
    s32 i = gControlCount;

    *to = *from;
    while (i > 0) {
        Body* body;
        Object* object;
        Vec4 at, way;
        f32 high, low, scale;

        i--;
        body = gControls[i]->mBody;
        if (body == NULL) {
            continue;
        }
        object = body->mObject;
        if (object == NULL) {
            continue;
        }
        if (object->mPartCount < 21) {
            continue;
        }
        at = object->mMatrix.mRow[3];
        high = low = at.y;
        if (low > object->mParts[12].mMatrix.mRow[3].y) {
            low = object->mParts[12].mMatrix.mRow[3].y;
        } else if (high < object->mParts[12].mMatrix.mRow[3].y) {
            high = object->mParts[12].mMatrix.mRow[3].y;
        }
        if (low > object->mParts[16].mMatrix.mRow[3].y) {
            low = object->mParts[16].mMatrix.mRow[3].y;
        } else if (high < object->mParts[16].mMatrix.mRow[3].y) {
            high = object->mParts[16].mMatrix.mRow[3].y;
        }
        if (low > object->mParts[20].mMatrix.mRow[3].y) {
            low = object->mParts[20].mMatrix.mRow[3].y;
        } else if (high < object->mParts[20].mMatrix.mRow[3].y) {
            high = object->mParts[20].mMatrix.mRow[3].y;
        }
        if (to->y > low && to->y < high) {
            at.y = to->y;
            way.x = to->x - at.x;
            way.y = 0.0f;
            way.z = to->z - at.z;
            gVuVec = way;
            gVuVec2 = at;
            scale = DivideByRoot(PSVECSquareMag(&gVuVec), distance);
            if (scale > 1.0f) {
                PSVECScale(&gVuVec, &gVuVec, scale);
                isMoved = 1;
            }
            PSVECAdd(&gVuVec, &gVuVec2, &gVuVec);
            *to = gVuVec;
        }
    }
    return isMoved;
}

