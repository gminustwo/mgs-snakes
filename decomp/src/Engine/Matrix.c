#include "Engine/Matrix.h"
#include "Runtime/Math.h"

/* Matrices, vectors and turns (quaternions: x, y, z, and w for the cosine of half the angle). */


#ifndef __MWERKS__
#define fmaf __builtin_fmaf
#endif

#ifdef __MWERKS__
asm void MatrixApply(register const Matrix* by, register const Vec4* from, register Vec4* to) {
    nofralloc
    psq_l f0, 0(from), 1, 0
    psq_l f1, 4(from), 1, 0
    psq_l f2, 8(from), 1, 0
    psq_l f3, 12(from), 1, 0
    ps_merge00 f0, f0, f0
    ps_merge00 f1, f1, f1
    ps_merge00 f2, f2, f2
    ps_merge00 f3, f3, f3
    psq_l f4, 0(by), 0, 0
    psq_l f5, 8(by), 0, 0
    psq_l f6, 16(by), 0, 0
    psq_l f7, 24(by), 0, 0
    psq_l f8, 32(by), 0, 0
    psq_l f9, 40(by), 0, 0
    psq_l f10, 48(by), 0, 0
    psq_l f11, 56(by), 0, 0
    ps_mul f12, f0, f4
    ps_mul f13, f0, f5
    ps_madd f12, f1, f6, f12
    ps_madd f13, f1, f7, f13
    ps_madd f12, f2, f8, f12
    ps_madd f13, f2, f9, f13
    ps_madd f12, f3, f10, f12
    ps_madd f13, f3, f11, f13
    psq_st f12, 0(to), 0, 0
    psq_st f13, 8(to), 0, 0
    blr
}
#else
void MatrixApply(const Matrix* by, const Vec4* from, Vec4* to) {
    const Vec4* m = by->mRow;
    f32 x = from->x, y = from->y, z = from->z, w = from->w;
    Vec4 v;

    v.x = fmaf(w, m[3].x, fmaf(z, m[2].x, fmaf(y, m[1].x, x * m[0].x)));
    v.y = fmaf(w, m[3].y, fmaf(z, m[2].y, fmaf(y, m[1].y, x * m[0].y)));
    v.z = fmaf(w, m[3].z, fmaf(z, m[2].z, fmaf(y, m[1].z, x * m[0].z)));
    v.w = fmaf(w, m[3].w, fmaf(z, m[2].w, fmaf(y, m[1].w, x * m[0].w)));
    *to = v;
}
#endif

void MatrixApplyDirection(const Matrix* by, const Vec4* from, Vec4* to) {
    if (from == to) {
        f32 x = from->x * by->mRow[0].x + from->y * by->mRow[1].x + from->z * by->mRow[2].x;
        f32 y = from->x * by->mRow[0].y + from->y * by->mRow[1].y + from->z * by->mRow[2].y;
        f32 z = from->x * by->mRow[0].z + from->y * by->mRow[1].z + from->z * by->mRow[2].z;
        f32 w = from->x * by->mRow[0].w + from->y * by->mRow[1].w + from->z * by->mRow[2].w;

        to->x = x;
        to->y = y;
        to->z = z;
        to->w = w;
    } else {
        to->x = from->x * by->mRow[0].x + from->y * by->mRow[1].x + from->z * by->mRow[2].x;
        to->y = from->x * by->mRow[0].y + from->y * by->mRow[1].y + from->z * by->mRow[2].y;
        to->z = from->x * by->mRow[0].z + from->y * by->mRow[1].z + from->z * by->mRow[2].z;
        to->w = from->x * by->mRow[0].w + from->y * by->mRow[1].w + from->z * by->mRow[2].w;
    }
}

u32 MatrixInvert(const Matrix* from, Matrix* to) {
    u32 has;

    MTX44Transpose(from, to);
    has = MTX44Inverse(to, to);
    MTX44Transpose(to, to);
    return has;
}

void fn_7F1146F0(Mtx from, Mtx to, f32 angle) {
    Mtx turn;

    PSMTXRotRad(turn, 'z', angle);
    PSMTXConcat(turn, from, to);
}

static void SineAndCosine(f32* to, f32 angle);

void MatrixTurnX(const register Matrix* from, register Matrix* to, f32 angle) {
    f32 pair[4];
    register f32* turn = pair;              /* sine, cosine */

    SineAndCosine(turn, angle);
#ifdef __MWERKS__
    asm volatile {
        psq_l f2, 0(turn), 0, 0
        psq_l f4, 0(from), 1, 0
        ps_merge10 f3, f2, f2
        psq_l f0, 4(from), 0, 0
        ps_neg f2, f2
        psq_st f4, 0(to), 1, 0
        psq_l f4, 12(from), 0, 0
        ps_muls0 f1, f3, f0
        ps_merge00 f2, f2, f3
        ps_madds1 f1, f2, f0, f1
        psq_l f0, 20(from), 0, 0
        psq_st f1, 4(to), 0, 0
        ps_muls0 f1, f3, f0
        psq_st f4, 12(to), 0, 0
        ps_madds1 f1, f2, f0, f1
        psq_l f0, 36(from), 0, 0
        psq_l f4, 28(from), 0, 0
        psq_st f1, 20(to), 0, 0
        ps_muls0 f1, f3, f0
        psq_st f4, 28(to), 0, 0
        psq_l f4, 44(from), 0, 0
        ps_madds1 f1, f2, f0, f1
        psq_l f0, 52(from), 0, 0
        psq_st f4, 44(to), 0, 0
        psq_l f4, 60(from), 1, 0
        psq_st f1, 36(to), 0, 0
        ps_muls0 f1, f3, f0
        psq_st f4, 60(to), 1, 0
        ps_madds1 f1, f2, f0, f1
        psq_st f1, 52(to), 0, 0
    }
#else
    {
        s32 i;

        for (i = 0; i < 4; i++) {
            const Vec4* row = &from->mRow[i];
            f32 y = row->y, z = row->z;

            to->mRow[i].x = row->x;
            to->mRow[i].w = row->w;
            to->mRow[i].y = fmaf(-turn[0], z, turn[1] * y);
            to->mRow[i].z = fmaf(turn[1], z, turn[0] * y);
        }
    }
#endif
}

void MatrixTurnY(const register Matrix* from, register Matrix* to, f32 angle) {
    f32 pair[4];
    register f32* turn = pair;

    SineAndCosine(turn, angle);
#ifdef __MWERKS__
    asm volatile {
        psq_l f3, 0(turn), 0, 0
        psq_l f1, 8(from), 0, 0
        ps_neg f4, f3
        psq_l f0, 0(from), 0, 0
        ps_muls0 f2, f3, f1
        psq_st f1, 8(to), 0, 0
        psq_l f1, 24(from), 0, 0
        ps_merge10 f4, f3, f4
        ps_madds0 f2, f4, f0, f2
        ps_merge11 f0, f0, f2
        psq_st f2, 0(to), 1, 0
        ps_muls0 f2, f3, f1
        psq_st f0, 4(to), 0, 0
        psq_l f0, 16(from), 0, 0
        psq_st f1, 24(to), 0, 0
        ps_madds0 f2, f4, f0, f2
        psq_l f1, 40(from), 0, 0
        ps_merge11 f0, f0, f2
        psq_st f2, 16(to), 1, 0
        ps_muls0 f2, f3, f1
        psq_st f0, 20(to), 0, 0
        psq_l f0, 32(from), 0, 0
        psq_st f1, 40(to), 0, 0
        ps_madds0 f2, f4, f0, f2
        psq_l f1, 56(from), 0, 0
        ps_merge11 f0, f0, f2
        psq_st f2, 32(to), 1, 0
        ps_muls0 f2, f3, f1
        psq_st f0, 36(to), 0, 0
        psq_l f0, 48(from), 0, 0
        psq_st f1, 56(to), 0, 0
        ps_madds0 f2, f4, f0, f2
        ps_merge11 f0, f0, f2
        psq_st f2, 48(to), 1, 0
        psq_st f0, 52(to), 0, 0
    }
#else
    {
        s32 i;

        for (i = 0; i < 4; i++) {
            const Vec4* row = &from->mRow[i];
            f32 x = row->x, z = row->z;

            to->mRow[i].y = row->y;
            to->mRow[i].w = row->w;
            to->mRow[i].x = fmaf(turn[1], x, turn[0] * z);
            to->mRow[i].z = fmaf(-turn[0], x, turn[1] * z);
        }
    }
#endif
}

void MatrixTurnZ(const register Matrix* from, register Matrix* to, f32 angle) {
    f32 pair[4];
    register f32* turn = pair;

    SineAndCosine(turn, angle);
#ifdef __MWERKS__
    asm volatile {
        psq_l f3, 0(turn), 0, 0
        psq_l f4, 8(from), 0, 0
        ps_merge10 f2, f3, f3
        psq_l f0, 0(from), 0, 0
        ps_neg f3, f3
        psq_st f4, 8(to), 0, 0
        psq_l f4, 24(from), 0, 0
        ps_muls0 f1, f2, f0
        ps_merge00 f3, f3, f2
        ps_madds1 f1, f3, f0, f1
        psq_l f0, 16(from), 0, 0
        psq_st f1, 0(to), 0, 0
        ps_muls0 f1, f2, f0
        psq_st f4, 24(to), 0, 0
        ps_madds1 f1, f3, f0, f1
        psq_l f0, 32(from), 0, 0
        psq_l f4, 40(from), 0, 0
        psq_st f1, 16(to), 0, 0
        ps_muls0 f1, f2, f0
        psq_st f4, 40(to), 0, 0
        ps_madds1 f1, f3, f0, f1
        psq_l f0, 48(from), 0, 0
        psq_l f4, 56(from), 0, 0
        psq_st f1, 32(to), 0, 0
        ps_muls0 f1, f2, f0
        psq_st f4, 56(to), 0, 0
        ps_madds1 f1, f3, f0, f1
        psq_st f1, 48(to), 0, 0
    }
#else
    {
        s32 i;

        for (i = 0; i < 4; i++) {
            const Vec4* row = &from->mRow[i];
            f32 x = row->x, y = row->y;

            to->mRow[i].z = row->z;
            to->mRow[i].w = row->w;
            to->mRow[i].x = fmaf(-turn[0], y, turn[1] * x);
            to->mRow[i].y = fmaf(turn[1], y, turn[0] * x);
        }
    }
#endif
}

/* A matrix that throws shadows on the plane whose normal is given (a direction: as from the sun, else from a lamp at that place). */
void fn_7F114954(Matrix* __restrict to, const Vec* normal, s32 isDirection, f32 x, f32 y, f32 z) {
#pragma STDC FP_CONTRACT OFF                /* the game's compiler doesn't fuse a product that is used twice */
    if (isDirection) {
        f32 nx = normal->x;
        f32 ny = normal->y;
        f32 nz = normal->z;
        f32 rest = 1.0f - (x * nx + y * ny + z * nz);

        to->mRow[0].x = rest + x * nx;
        to->mRow[1].x = y * nx;
        to->mRow[2].x = z * nx;
        to->mRow[3].x = -nx;
        to->mRow[0].y = x * ny;
        to->mRow[1].y = rest + y * ny;
        to->mRow[2].y = z * ny;
        to->mRow[3].y = -ny;
        to->mRow[0].z = x * nz;
        to->mRow[1].z = y * nz;
        to->mRow[2].z = rest + z * nz;
        to->mRow[3].z = -nz;
        to->mRow[0].w = x;
        to->mRow[1].w = y;
        to->mRow[2].w = z;
        to->mRow[3].w = rest - 1.0f;
    } else {
        f32 nx = normal->x;
        f32 ny = normal->y;
        f32 nz = normal->z;
        f32 sum = x * nx + y * ny + z * nz;
        f32 scale;

        if (sum == 0.0f) {
            sum = 0.0000001f;
        }
        scale = -1.0f / sum;
        to->mRow[0].x = scale * (x * nx - sum);
        to->mRow[1].x = scale * (y * nx);
        to->mRow[2].x = scale * (z * nx);
        to->mRow[3].x = scale * -nx;
        to->mRow[0].y = scale * (x * ny);
        to->mRow[1].y = scale * (y * ny - sum);
        to->mRow[2].y = scale * (z * ny);
        to->mRow[3].y = scale * -ny;
        to->mRow[0].z = scale * (x * nz);
        to->mRow[1].z = scale * (y * nz);
        to->mRow[2].z = scale * (z * nz - sum);
        to->mRow[3].z = scale * -nz;
        to->mRow[0].w = 0.0f;
        to->mRow[1].w = 0.0f;
        to->mRow[2].w = 0.0f;
        to->mRow[3].w = scale * -sum;
    }
}

void fn_7F114B40(const Matrix* from, Matrix* to, const Vec4* by) {
    PSMTX44Copy(from, to);
    to->mRow[3].x += by->x;
    to->mRow[3].y += by->y;
    to->mRow[3].z += by->z;
}

/* x and y: where the middle of the picture is. The view's depth from nearest to farthest becomes depth to depthScale. */
void MakeProjection(Matrix* to, f32 zoom, f32 scaleX, f32 scaleY, f32 x, f32 y, f32 depth, f32 depthScale, f32 nearest, f32 farthest) {
    Matrix lens, screen;

    PSMTX44Identity(&lens);
    lens.mRow[0].x = zoom;
    lens.mRow[1].y = zoom;
    lens.mRow[2].z = 0.0f;
    lens.mRow[3].w = 0.0f;
    lens.mRow[3].z = 1.0f;
    lens.mRow[2].w = 1.0f;
    PSMTX44Identity(&screen);
    screen.mRow[0].x = scaleX;
    screen.mRow[1].y = scaleY;
    screen.mRow[3].x = x;
    screen.mRow[3].y = y;
    screen.mRow[2].z = farthest * nearest * (-depth + depthScale) / (farthest - nearest);
    screen.mRow[3].z = (-depthScale * nearest + depth * farthest) / (farthest - nearest);
    PSMTX44Concat(&lens, &screen, to);
}

void fn_7F114D04(const Vec4* a, const Vec4* b, Vec4* to) {
    Vec4 both;
    Vec4* out;

    if (to == a || to == b) {
        out = &both;
    } else {
        out = to;
    }
    out->x = a->y * b->z - a->z * b->y + a->x * b->w + a->w * b->x;
    out->y = a->z * b->x - a->x * b->z + a->y * b->w + a->w * b->y;
    out->z = a->x * b->y - a->y * b->x + a->z * b->w + a->w * b->z;
    out->w = a->w * b->w - a->x * b->x - a->y * b->y - a->z * b->z;
    if (out == &both) {
        *to = *out;
    }
}

void MatrixToMtx(const Matrix* from, Mtx to) {
    Matrix turned;

    MTX44Transpose(from, &turned);
    PSMTXCopy((f32 (*)[4])&turned, to);
}

void MatrixTurned(const Matrix* from, Matrix* to) {
    MTX44Transpose(from, to);
}

void fn_7F114E84(Mtx from, Matrix* to) {
    Matrix turned;

    turned.mRow[3].x = turned.mRow[3].y = turned.mRow[3].z = 0.0f;
    turned.mRow[3].w = 1.0f;
    PSMTXCopy(from, (f32 (*)[4])&turned);
    MTX44Transpose(&turned, to);
}

void MatrixTranspose(const void* from, Matrix* to) {
    MTX44Transpose(from, to);
}

/* Of x and y only: */
f32 fn_7F114F00(const f32* a, const f32* b) {
    return a[0] * b[0] + a[1] * b[1];
}

f32 fn_7F114F1C(const f32* a) {
    f32 xx = a[0] * a[0];
    f32 yy = a[1] * a[1];

    return xx + yy;
}

f32 fn_7F114F34(const f32* a, const f32* b) {
    return a[0] * b[1] - a[1] * b[0];
}

void VecNormalize(const Vec4* from, Vec4* to) {
    f32 xx = from->x * from->x;
    f32 yy = from->y * from->y;
    f32 zz = from->z * from->z;

    if (xx + yy + zz > 0.0f) {
        PSVECNormalize((const Vec*)from, (Vec*)to);
    } else {
        to->x = 0.0f;
        to->y = 0.0f;
        to->z = 0.0f;
    }
}

/* Of an axis and w, the angle about it. */
void fn_7F114FB0(const Vec4* from, Vec4* to) {
    f32 half = from->w / 2.0f;
    f32 sine = sinf(half);

    to->w = cosf(half);
    to->x = sine * from->x;
    to->y = sine * from->y;
    to->z = sine * from->z;
}

void fn_7F115048(Vec* axis, Vec4* to, f32 angle) {
    Vec4 both;

    both.w = angle;
    both.x = axis->x;
    both.y = axis->y;
    both.z = axis->z;
    fn_7F114FB0(&both, to);
}

static Vec4 kNoTurn = {0.0f, 0.0f, 0.0f, 1.0f};

static void NoTurn(Vec4* to) {
    *to = kNoTurn;
}

static f32 TurnsCompare(const Vec4* a, const Vec4* b);

f32 fn_7F1150B4(const Vec4* from, const Vec4* to, f32 most) {
    f32 part = 1.0f;
    f32 cosine = TurnsCompare(from, to);

    if (1.0f - (cosine < 0.0f ? -cosine : cosine) > FLT_MIN) {
        f32 angle = acosf(cosine);

        if (angle > most) {
            part = most / angle;
        }
    }
    return part;
}

#define kQuarter 1.5707964f            /* of a circle, in radians */

/* Two that are opposite have no shortest way: it goes by way of a third one, across. */
void fn_7F11514C(const Vec4* from, const Vec4* to, Vec4* out, f32 part) {
    f32 cosine = from->x * to->x + from->y * to->y + from->z * to->z + from->w * to->w;
    f32 angle, sine, partFrom, partTo, way;

    if (1.0 + cosine > 0.0001f) {
        if (1.0 - cosine > 0.0001f) {
            angle = acosf(cosine);
            sine = sinf(angle);
            way = part * angle;
            partFrom = sinf(angle - way) / sine;
            partTo = sinf(way) / sine;
        } else {
            partFrom = 1.0f - part;
            partTo = part;
        }
        out->x = partFrom * from->x + partTo * to->x;
        out->y = partFrom * from->y + partTo * to->y;
        out->z = partFrom * from->z + partTo * to->z;
        out->w = partFrom * from->w + partTo * to->w;
    } else {
        out->x = -to->y;
        out->y = to->x;
        out->z = -to->w;
        out->w = to->z;
        way = kQuarter * part;
        partFrom = sinf(kQuarter - way);
        partTo = sinf(way);
        out->x = partFrom * from->x + partTo * out->x;
        out->y = partFrom * from->y + partTo * out->y;
        out->z = partFrom * from->z + partTo * out->z;
        out->w = partFrom * from->w + partTo * out->w;
    }
}

void fn_7F115334(const Vec* from, const Vec* to, Vec* axis, Vec4* turn) {
    Vec across;
    f32 sine, cosine;
    s32 turns = 1;

    PSVECCrossProduct(from, to, &across);
    sine = PSVECMag(&across);
    cosine = PSVECDotProduct(from, to);
    if (sine < 0.0001) {
        if (cosine >= 0.0f) {
            NoTurn(turn);
            turns = 0;
        } else if (axis != NULL) {
            across = *axis;
        } else {
            NoTurn(turn);
            turns = 0;
        }
    }
    if (turns) {
        PSVECNormalize(&across, &across);
        fn_7F115048(&across, turn, Atan2F(sine, cosine));
    }
}

/* The cosine of half the angle between two turns. */
static f32 TurnsCompare(const Vec4* a, const Vec4* b) {
    return a->x * b->x + a->y * b->y + a->z * b->z + a->w * b->w;
}

/* MatrixPlace (Engine/Math.h) as a function. */
void MatrixPlaceCopy(const Matrix* matrix, Vec4* to) {
    to->x = matrix->mRow[3].x;
    to->y = matrix->mRow[3].y;
    to->z = matrix->mRow[3].z;
}

/* 0, 1, 2: the direction in which a vector goes farthest */
s8 fn_7F115490(const Vec* v) {
    f32 x = v->x < 0.0f ? -v->x : v->x;
    f32 most = x;
    s8 axis = 0;
    f32 y, z;

    y = v->y < 0.0f ? -v->y : v->y;
    if (y > x) {
        most = y;
        axis = 1;
    }
    z = v->z < 0.0f ? -v->z : v->z;
    if (z > most) {
        axis = 2;
    }
    return axis;
}

typedef struct FlatPoint {
    f32 x, y;
} FlatPoint;

/* As it is seen along an axis. */
static void Flatten(FlatPoint* __restrict to, const Vec* from, char axis) {
    switch (axis) {
    case 0:
        to->x = from->y;
        to->y = from->z;
        break;
    case 1:
        to->x = from->x;
        to->y = from->z;
        break;
    case 2:
        to->x = from->x;
        to->y = from->y;
        break;
    }
}

/* 1: it is inside, as seen along that axis: a line from there crosses an odd number of sides. */
u8 fn_7F115568(const Vec* at, u16 count, const Vec* corners, s8 axis) {
    FlatPoint point, now, last;
    u16 i;
    u8 is = 0;

    Flatten(&point, at, axis);
    Flatten(&last, &corners[count - 1], axis);
    for (i = 0; i < count; i++) {
        Flatten(&now, &corners[i], axis);
        if (now.y <= point.y && point.y < last.y || last.y <= point.y && point.y < now.y) {
            if (point.x < (last.x - now.x) * (point.y - now.y) / (last.y - now.y) + now.x) {
                is = !is;
            }
        }
        last = now;
    }
    return is;
}

/* each number by its own */
void fn_7F115684(Vec4* __restrict to, const Vec4* a, const Vec4* b) {
    to->x = a->x * b->x;
    to->y = a->y * b->y;
    to->z = a->z * b->z;
    to->w = a->w * b->w;
}

/* so far from one to the other */
#ifdef __MWERKS__
asm void fn_7F1156C8(register Vec4* to, register const Vec4* from, register const Vec4* goal, register f32 part) {
    nofralloc
    fmr f4, part
    psq_l f0, 0(from), 0, 0
    psq_l f1, 8(from), 0, 0
    psq_l f2, 0(goal), 0, 0
    ps_merge00 f4, f4, f4
    psq_l f3, 8(goal), 0, 0
    ps_nmsub f0, f0, f4, f0
    ps_nmsub f1, f1, f4, f1
    ps_madd f0, f2, f4, f0
    ps_madd f1, f3, f4, f1
    psq_st f0, 0(to), 0, 0
    psq_st f1, 8(to), 0, 0
    blr
}
#else
void fn_7F1156C8(Vec4* to, const Vec4* from, const Vec4* goal, f32 part) {
    Vec4 v;

    v.x = fmaf(goal->x, part, -fmaf(from->x, part, -from->x));
    v.y = fmaf(goal->y, part, -fmaf(from->y, part, -from->y));
    v.z = fmaf(goal->z, part, -fmaf(from->z, part, -from->z));
    v.w = fmaf(goal->w, part, -fmaf(from->w, part, -from->w));
    *to = v;
}
#endif

/* The library's cross product with a fourth number, 0. */
#ifdef __MWERKS__
asm void fn_7F1156FC(register Vec4* to, register const Vec4* a, register const Vec4* b) {
    nofralloc
    psq_l f1, 0(b), 0, 0
    lfs f2, 8(a)
    psq_l f0, 0(a), 0, 0
    ps_merge10 f6, f1, f1
    lfs f3, 8(b)
    ps_mul f4, f1, f2
    ps_muls0 f7, f1, f0
    ps_msub f5, f0, f3, f4
    ps_msub f8, f0, f6, f7
    ps_merge11 f9, f5, f5
    ps_merge01 f10, f5, f8
    psq_st f9, 0(to), 1, 0
    ps_neg f10, f10
    psq_st f10, 4(to), 0, 0
    fsubs f0, f0, f0
    stfs f0, 12(to)
    blr
}
#else
void fn_7F1156FC(Vec4* to, const Vec4* a, const Vec4* b) {
    f32 yz = b->y * a->z, xz = b->x * a->z, yx = b->y * a->x;
    f32 x = a->y * b->z - yz;
    f32 y = -(a->x * b->z - xz);
    f32 z = -(a->y * b->x - yx);

    to->w = a->x - a->x;
    to->x = x;
    to->y = y;
    to->z = z;
}
#endif

static void SineAndCosine(f32* to, f32 angle) {
    to[0] = sinf(angle);
    to[1] = cosf(angle);
}
