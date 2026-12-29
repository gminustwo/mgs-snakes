#include "Engine/Matrix.h"
#include "Engine/Transform.h"


#define kPi 3.1415927f

/* 4096 a turn, any number of turns, to radians: at most half a turn either way */
#define RADIANS(angle) (kPi * ((s16)((u16)(angle) << 4) >> 4) / 2048.0f)
#define HALF_TURN(angle) ((angle) & 0x800 ? (s32)((u32)(angle) | ~0xFFFLL) : (angle) & 0xFFF)

void TransformGet(Matrix* to) {
    *to = gTransform;
}

void TransformGet2(Matrix* to) {
    *to = gTransform;
}

void TransformGetTurned(Matrix* to) {
    MatrixTurned(&gTransform, to);
}

void TransformSet(Matrix* from) {
    gTransform = *from;
}

void TransformVectors(Vec4* from, Vec4* to, s32 count) {
    while (--count >= 0) {
        MatrixApply(&gTransform, from, to);
        from++;
        to++;
    }
}

void TransformMake(Vec4* position, const Angles* angles) {
    f32 x, y, z;

    z = RADIANS(angles->z);
    x = RADIANS(angles->x);
    y = RADIANS(angles->y);
    PSMTX44Identity(&gTransform);
    MatrixTurnZ(&gTransform, &gTransform, z);
    MatrixTurnX(&gTransform, &gTransform, x);
    MatrixTurnY(&gTransform, &gTransform, y);
    gTransform.mRow[3].x = position->x;
    gTransform.mRow[3].y = position->y;
    gTransform.mRow[3].z = position->z;
}

void TransformMove(Vec4* by) {
    Vec4 to;

    TransformPoint(&to, by);
    gTransform.mRow[3].x = to.x;
    gTransform.mRow[3].y = to.y;
    gTransform.mRow[3].z = to.z;
}

void TransformPoint(Vec4* to, Vec4* from) {
    Vec4 point;

    point = *from;
    point.w = 1.0f;
    MatrixApply(&gTransform, &point, to);
}

void TransformTurn(const Angles* angles) {
    Matrix turn;
    f32 x, z;
    s32 y;

    z = kPi * HALF_TURN(angles->z) / 2048.0f;
    x = kPi * HALF_TURN(angles->x) / 2048.0f;
    y = HALF_TURN(angles->y);
    PSMTX44Identity(&turn);
    MatrixTurnZ(&turn, &turn, z);
    MatrixTurnX(&turn, &turn, x);
    MatrixTurnY(&turn, &turn, kPi * y / 2048.0f);
    PSMTX44Concat(&turn, &gTransform, &gTransform);
}

void TransformTurnYXZ(const Angles* angles) {
    Matrix turn;
    f32 x, z;
    s32 y;

    z = kPi * HALF_TURN(angles->z) / 2048.0f;
    x = kPi * HALF_TURN(angles->x) / 2048.0f;
    y = HALF_TURN(angles->y);
    PSMTX44Identity(&turn);
    MatrixTurnX(&turn, &turn, x);
    MatrixTurnY(&turn, &turn, kPi * y / 2048.0f);
    MatrixTurnZ(&turn, &turn, z);
    PSMTX44Concat(&turn, &gTransform, &gTransform);
}

void TransformScale(Vec4* by) {
    TransformScaleNow(by);
}

void TransformScaleNow(Vec4* by) {
    gTransform.mRow[0].x *= by->x;
    gTransform.mRow[0].y *= by->x;
    gTransform.mRow[0].z *= by->x;
    gTransform.mRow[1].x *= by->y;
    gTransform.mRow[1].y *= by->y;
    gTransform.mRow[1].z *= by->y;
    gTransform.mRow[2].x *= by->z;
    gTransform.mRow[2].y *= by->z;
    gTransform.mRow[2].z *= by->z;
    gTransform.mRow[3].x *= by->w;
    gTransform.mRow[3].y *= by->w;
    gTransform.mRow[3].z *= by->w;
}

void TransformToObject(Object* object) {
    object->mMatrix = gTransform;
}

void TransformPoints(Vec4* from, Vec4* to, s32 count) {
    while (--count >= 0) {
        TransformPoint(to, from);
        from++;
        to++;
    }
}

void TransformDirections(Vec4* from, Vec4* to, s32 count) {
    while (--count >= 0) {
        TransformDirection(to, from);
        from++;
        to++;
    }
}

void TransformDirection(Vec4* to, Vec4* from) {
    MatrixApplyDirection(&gTransform, from, to);
}

void MirrorMatrix(Vec4* normal, Matrix* from, Matrix* to) {
    Matrix turned;
    Vec4 along;
    f32 d;

    MTX44Transpose(from, &turned);
    gTransform = turned;
    TransformDirection(&along, normal);
    d = along.x;
    to->mRow[0].x = from->mRow[0].x - 2.0f * (normal->x * d);
    to->mRow[0].y = from->mRow[0].y - 2.0f * (normal->y * d);
    to->mRow[0].z = from->mRow[0].z - 2.0f * (normal->z * d);
    d = along.y;
    to->mRow[1].x = from->mRow[1].x - 2.0f * (normal->x * d);
    to->mRow[1].y = from->mRow[1].y - 2.0f * (normal->y * d);
    to->mRow[1].z = from->mRow[1].z - 2.0f * (normal->z * d);
    d = along.z;
    to->mRow[2].x = from->mRow[2].x - 2.0f * (normal->x * d);
    to->mRow[2].y = from->mRow[2].y - 2.0f * (normal->y * d);
    to->mRow[2].z = from->mRow[2].z - 2.0f * (normal->z * d);
}

/* The mirrored direction comes out right only for one straight at the normal: the scaled one is the direction, not the normal. */
void MirrorDirection(Vec4* direction, Vec4* normal, Vec4* to) {
    Vec4 way;
    f32 along;

    way = *direction;
    VecNormalize(&way, &way);
    along = PSVECDotProduct(normal, &way);
    PSVECScale(&way, &way, 2.0f * -along);
    PSVEC4Add(&way, normal, to);
}

s32 ChannelsMissPoint(Vec4* point, s32 channels) {
    Vec4 at;
    s32 missed = 0;
    s32 bit = 1;
    s32 i;
    f32 w;

    if (channels == 0) {
        channels = 1;
    }
    for (i = 0; i < 4; i++) {
        if (gChannels[i].mFlags && bit & channels) {
            TransformSetAgain(&gChannels[i].mWorldToScreen);
            TransformPoint(&at, point);
            w = at.w >= 0.0f ? at.w : -at.w;
            if (at.x > w || at.x < -w || at.y > w || at.y < -w || at.z > w || at.z < -w) {
                missed |= bit;
            }
        } else {
            missed |= bit;
        }
        bit <<= 1;
    }
    return missed;
}

void TransformSetAgain(Matrix* from) {
    gTransform = *from;
}

s32 ChannelsMissBox(Matrix* matrix, Vec4* max, Vec4* min, s32 channels) {
    Vec4 corners[8];
    Matrix toScreen;
    Vec4 at;
    s32 missed = 0;
    s32 bit = 1;
    s32 k, all, i, out;
    f32 w;

    for (k = 7; k >= 0; k--) {
        corners[k].x = k & 1 ? max->x : min->x;
        corners[k].y = k & 2 ? max->y : min->y;
        corners[k].z = k & 4 ? max->z : min->z;
        corners[k].w = 1.0f;
    }
    for (i = 0; i < 4; i++) {
        if (gChannels[i].mFlags && bit & channels) {
            PSMTX44Concat(matrix, &gChannels[i].mWorldToScreen, &toScreen);
            TransformSetAgain(&toScreen);
            all = 0x3F;
            for (k = 0; k < 8; k++) {
                TransformPoint(&at, &corners[k]);
                w = AbsF(at.w);
                out = 0;
                if (at.x > w) {
                    out |= 1;
                }
                if (at.x < -w) {
                    out |= 2;
                }
                if (at.y > w) {
                    out |= 4;
                }
                if (at.y < -w) {
                    out |= 8;
                }
                if (at.z < at.w) {
                    out |= 0x10;
                }
                all &= out;
            }
            if (all) {
                missed |= bit;
            }
        } else {
            missed |= bit;
        }
        bit <<= 1;
    }
    if (missed == 0xF) {
        missed = -1;
    }
    return missed;
}

s32 ChannelsMissBoxAll(Matrix* matrix, Vec4* max, Vec4* min) {
    return ChannelsMissBox(matrix, max, min, 0xF);
}

s32 ChannelMissesObject(Object* object, s32 channel) {
    Vec4 max, min;
    Model* model = object->mModel;

    max.x = model->mMax.x;
    max.y = model->mMax.y;
    max.z = model->mMax.z;
    min.x = model->mMin.x;
    min.y = model->mMin.y;
    min.z = model->mMin.z;
    return 1 << channel & ChannelsMissBox(&object->mMatrix, &max, &min, 0xF);
}

s32 ChannelMissesPart(Object* object, s32 part, s32 channel) {
    Vec4 max, min;
    Model* model = object->mModel;

    max.x = model->mLevel->mParts[part].mMax.x;
    max.y = model->mLevel->mParts[part].mMax.y;
    max.z = model->mLevel->mParts[part].mMax.z;
    min.x = model->mLevel->mParts[part].mMin.x;
    min.y = model->mLevel->mParts[part].mMin.y;
    min.z = model->mLevel->mParts[part].mMin.z;
    return 1 << channel & ChannelsMissBox(&object->mParts[part].mMatrix, &max, &min, 0xF);
}

void PointToChannel(Vec4* to, Vec4* point, s32 channel) {
    point->w = 1.0f;
    MatrixApply(&gChannels[channel].mWorldToScreen, point, to);
}

void PointToScreen(Vec4* to, Vec4* point) {
    f32 w;

    PointToChannel(to, point, 0);
    w = AbsF(to->w);
    to->x /= w;
    to->y /= w;
    to->z /= w;
    to->x = 256.0f * to->x + 256.0f;
    to->y = 224.0f * -to->y + 224.0f;
}
