#include "Game/TurnBetween.h"
#include "Engine/Matrix.h"
#include "Engine/VectorWork.h"
#include "Sdk/MTX.h"


s32 TurnToPoint(Vec4* turn, Vec4* from, Vec4* to, Vec4* direction) {
    f32 length, cosine, sine, part;

    gVuVec3 = *direction;
    gVuVec2 = *from;
    gVuVec = *to;
    gVuVec3.w = 0.0f;
    PSVECSubtract(&gVuVec, &gVuVec2, &gVuVec2);
    length = PSVECSquareMag(&gVuVec3);
    part = PSVECDotProduct(&gVuVec2, &gVuVec3);
    cosine = DivideByRoot(length * PSVECSquareMag(&gVuVec2), part);
    if (cosine < -0.9999f) {
        s32* bits = (s32*)turn;

        bits[0] = bits[1] = bits[2] = bits[3] = 0;
        turn->x = 1.0f;
        return 0;
    }
    part = 0.5f * (1.0f - cosine);
    length = SqrtAbs(0.5f * (1.0f + cosine));
    PSVECCrossProduct((Vec*)&gVuVec3, (Vec*)&gVuVec2, (Vec*)&gVuVec3);
    sine = PSVECSquareMag(&gVuVec3);
    PSVECScale(&gVuVec3, &gVuVec3, SqrtAbs(sine != 0.0f ? part / sine : kHuge));
    *turn = gVuVec3;
    turn->w = length;
    return 1;
}

s32 TurnToPointOf(Vec4* turn, Vec4* from, Vec4* to, const Matrix* matrix, Vec4* direction) {
    f32 length, cosine, sine, part;

    gVuVec3 = *direction;
    gVuMatrix = *matrix;
    gVuVec2 = *from;
    gVuVec3.w = 0.0f;
    gVuVec = *to;
    MatrixApply(&gVuMatrix, &gVuVec3, &gVuVec3);
    PSVECSubtract(&gVuVec, &gVuVec2, &gVuVec2);
    length = PSVECSquareMag(&gVuVec3);
    part = PSVECDotProduct(&gVuVec2, &gVuVec3);
    cosine = DivideByRoot(length * PSVECSquareMag(&gVuVec2), part);
    if (cosine < -0.9999f) {
        s32* bits = (s32*)turn;

        bits[0] = bits[1] = bits[2] = bits[3] = 0;
        turn->x = 1.0f;
        return 0;
    }
    part = 0.5f * (1.0f - cosine);
    length = SqrtAbs(0.5f * (1.0f + cosine));
    PSVECCrossProduct((Vec*)&gVuVec3, (Vec*)&gVuVec2, (Vec*)&gVuVec3);
    sine = PSVECSquareMag(&gVuVec3);
    PSVECScale(&gVuVec3, &gVuVec3, SqrtAbs(sine != 0.0f ? part / sine : kHuge));
    *turn = gVuVec3;
    turn->w = length;
    fn_7F114FB0(turn, turn);
    return 1;
}
