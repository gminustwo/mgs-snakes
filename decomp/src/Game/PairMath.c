#include "Game/PairMath.h"

/* What Game/PairMath.h declares, but for the functions that stand in the first effects' files. */

static u32 sRandom;                 /* apart from gRandom */

#ifdef __MWERKS__
asm void PairAdd(register Vec4* to, register const Vec4* a, register const Vec4* b) {
    nofralloc
    psq_l f1, 0(a), 0, 0
    psq_l f2, 8(a), 0, 0
    psq_l f3, 0(b), 0, 0
    psq_l f4, 8(b), 0, 0
    ps_add f1, f1, f3
    ps_add f2, f2, f4
    psq_st f1, 0(to), 0, 0
    psq_st f2, 8(to), 0, 0
    blr
}

asm void PairSubtract(register Vec4* to, register const Vec4* a, register const Vec4* b) {
    nofralloc
    psq_l f1, 0(a), 0, 0
    psq_l f2, 8(a), 0, 0
    psq_l f3, 0(b), 0, 0
    psq_l f4, 8(b), 0, 0
    ps_sub f1, f1, f3
    ps_sub f2, f2, f4
    psq_st f1, 0(to), 0, 0
    psq_st f2, 8(to), 0, 0
    blr
}

asm void PairApply(register Vec4* to, register const Matrix* by, register const Vec4* from) {
    nofralloc
    psq_l f1, 0(from), 0, 0
    psq_l f3, 0(by), 0, 0
    psq_l f4, 8(by), 0, 0
    ps_muls0 f5, f3, f1
    ps_muls0 f6, f4, f1
    psq_l f3, 16(by), 0, 0
    psq_l f4, 24(by), 0, 0
    ps_madds1 f5, f3, f1, f5
    ps_madds1 f6, f4, f1, f6
    psq_l f2, 8(from), 0, 0
    psq_l f3, 32(by), 0, 0
    psq_l f4, 40(by), 0, 0
    ps_madds0 f5, f3, f2, f5
    ps_madds0 f6, f4, f2, f6
    psq_l f3, 48(by), 0, 0
    psq_l f4, 56(by), 0, 0
    ps_madds1 f5, f3, f2, f5
    ps_madds1 f6, f4, f2, f6
    psq_st f5, 0(to), 0, 0
    psq_st f6, 8(to), 0, 0
    blr
}
#else
#define fmaf __builtin_fmaf

void PairAdd(Vec4* to, const Vec4* a, const Vec4* b) {
    Vec4 sum = {a->x + b->x, a->y + b->y, a->z + b->z, a->w + b->w};

    *to = sum;
}

void PairSubtract(Vec4* to, const Vec4* a, const Vec4* b) {
    Vec4 way = {a->x - b->x, a->y - b->y, a->z - b->z, a->w - b->w};

    *to = way;
}

void PairApply(Vec4* to, const Matrix* by, const Vec4* from) {
    const Vec4* m = by->mRow;
    f32 x = from->x, y = from->y, z = from->z, w = from->w;
    Vec4 v;

    v.x = fmaf(m[3].x, w, fmaf(m[2].x, z, fmaf(m[1].x, y, m[0].x * x)));
    v.y = fmaf(m[3].y, w, fmaf(m[2].y, z, fmaf(m[1].y, y, m[0].y * x)));
    v.z = fmaf(m[3].z, w, fmaf(m[2].z, z, fmaf(m[1].z, y, m[0].z * x)));
    v.w = fmaf(m[3].w, w, fmaf(m[2].w, z, fmaf(m[1].w, y, m[0].w * x)));
    *to = v;
}
#endif

/* The bits of a float between 2 and 4. */
f32 PairRandomBothWays(void) {
    u32 bits = (PairRandom() & 0x7FFFFF) | 0x40000000;

    return *(f32*)&bits - 3.0f;
}

u32 PairRandom(void) {
    return sRandom = sRandom * 0x5D588B65 + 1;
}

void PairShowBall(Vec4* at, f32 radius, s32 color) {
}
