#include "Sdk/MTX.h"

/* Three floats each, two numbers at a time. */

#ifdef __MWERKS__
asm void PSVECAdd(register const void* a, register const void* b, register void* to) {
    nofralloc
    psq_l f2, 0(a), 0, 0
    psq_l f4, 0(b), 0, 0
    ps_add f6, f2, f4
    psq_st f6, 0(to), 0, 0
    psq_l f3, 8(a), 1, 0
    psq_l f5, 8(b), 1, 0
    ps_add f7, f3, f5
    psq_st f7, 8(to), 1, 0
    blr
}
#else
void PSVECAdd(const void* a, const void* b, void* to) {
    const f32* p = a;
    const f32* q = b;
    f32* sums = to;
    s32 i;

    for (i = 0; i < 3; i++) sums[i] = p[i] + q[i];
}
#endif

#ifdef __MWERKS__
asm void PSVECSubtract(register const void* a, register const void* b, register void* to) {
    nofralloc
    psq_l f2, 0(a), 0, 0
    psq_l f4, 0(b), 0, 0
    ps_sub f6, f2, f4
    psq_st f6, 0(to), 0, 0
    psq_l f3, 8(a), 1, 0
    psq_l f5, 8(b), 1, 0
    ps_sub f7, f3, f5
    psq_st f7, 8(to), 1, 0
    blr
}
#else
void PSVECSubtract(const void* a, const void* b, void* to) {
    const f32* p = a;
    const f32* q = b;
    f32* sums = to;
    s32 i;

    for (i = 0; i < 3; i++) sums[i] = p[i] - q[i];
}
#endif

#ifdef __MWERKS__
asm void PSVECScale(register const void* from, register void* to, register f32 scale) {
    nofralloc
    psq_l f0, 0(from), 0, 0
    psq_l f2, 8(from), 1, 0
    ps_muls0 f0, f0, scale
    psq_st f0, 0(to), 0, 0
    ps_muls0 f0, f2, scale
    psq_st f0, 8(to), 1, 0
    blr
}
#else
void PSVECScale(const void* from, void* to, f32 scale) {
    const f32* p = from;
    f32* scaled = to;
    s32 i;

    for (i = 0; i < 3; i++) scaled[i] = p[i] * scale;
}
#endif

/* One of Newton's steps from the processor's estimate of 1 / root. */
#ifdef __MWERKS__
void PSVECNormalize(register const Vec* from, register Vec* to) {
    register f32 half = 0.5f;
    register f32 three = 3.0f;
    register f32 xy, z, square, guess, step;

    asm {
        psq_l xy, 0(from), 0, 0
        ps_mul guess, xy, xy
        psq_l z, 8(from), 1, 0
        ps_madd square, z, z, guess
        ps_sum0 square, square, z, guess
        frsqrte guess, square
        fmuls step, guess, guess
        fmuls half, guess, half
        fnmsubs step, step, square, three
        fmuls guess, step, half
        ps_muls0 xy, xy, guess
        psq_st xy, 0(to), 0, 0
        ps_muls0 z, z, guess
        psq_st z, 8(to), 1, 0
    }
}
#else
static f32 RootPart(f32 square) {
    f32 guess = __builtin_ppc_frsqrte(square);

    return -__builtin_fmaf(guess * guess, square, -3.0f) * (guess * 0.5f);
}

void PSVECNormalize(const Vec* from, Vec* to) {
    f32 scale = RootPart(__builtin_fmaf(from->z, from->z, from->x * from->x) + from->y * from->y);

    to->x = from->x * scale;
    to->y = from->y * scale;
    to->z = from->z * scale;
}
#endif

/* The square of its length. */
#ifdef __MWERKS__
asm f32 PSVECSquareMag(register const void* v) {
    nofralloc
    psq_l f0, 0(v), 0, 0
    ps_mul f0, f0, f0
    lfs f1, 8(v)
    ps_madd f1, f1, f1, f0
    ps_sum0 f1, f1, f0, f0
    blr
}
#else
f32 PSVECSquareMag(const void* v) {
    const f32* p = v;

    return __builtin_fmaf(p[2], p[2], p[0] * p[0]) + p[1] * p[1];
}
#endif

#ifdef __MWERKS__
f32 PSVECMag(register const void* v) {
    register f32 xy, square, zero, three;
    register f32 half = 0.5f;

    asm {
        psq_l xy, 0(v), 0, 0
        ps_mul xy, xy, xy
        lfs square, 8(v)
        fsubs zero, half, half
        ps_madd square, square, square, xy
        ps_sum0 square, square, xy, xy
        fcmpu square, zero
        beq done
        frsqrte xy, square
    }
    three = 3.0f;
    asm {
        fmuls zero, xy, xy
        fmuls xy, xy, half
        fnmsubs zero, zero, square, three
        fmuls xy, zero, xy
        fmuls square, square, xy
    done:
    }
    return square;
}
#else
f32 PSVECMag(const void* v) {
    f32 square = PSVECSquareMag(v);

    return square == 0.0f ? square : square * RootPart(square);
}
#endif

#ifdef __MWERKS__
asm f32 PSVECDotProduct(register const void* a, register const void* b) {
    nofralloc
    psq_l f2, 4(a), 0, 0
    psq_l f3, 4(b), 0, 0
    ps_mul f2, f2, f3
    psq_l f5, 0(a), 0, 0
    psq_l f4, 0(b), 0, 0
    ps_madd f3, f5, f4, f2
    ps_sum0 f1, f3, f2, f2
    blr
}
#else
f32 PSVECDotProduct(const void* a, const void* b) {
    const f32* p = a;
    const f32* q = b;

    return __builtin_fmaf(p[0], q[0], p[1] * q[1]) + p[2] * q[2];
}
#endif

/* `to` may be `a` or `b`. */
#ifdef __MWERKS__
asm void PSVECCrossProduct(register const Vec* a, register const Vec* b, register Vec* to) {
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
    blr
}
#else
void PSVECCrossProduct(const Vec* a, const Vec* b, Vec* to) {
    f32 x = __builtin_fmaf(a->y, b->z, -(b->y * a->z));
    f32 y = -__builtin_fmaf(a->x, b->z, -(b->x * a->z));
    f32 z = -__builtin_fmaf(a->y, b->x, -(b->y * a->x));

    to->x = x;
    to->y = y;
    to->z = z;
}
#endif

/* The square of the distance, then the distance. */
#ifdef __MWERKS__
asm f32 PSVECSquareDistance(register const void* a, register const void* b) {
    nofralloc
    psq_l f0, 4(a), 0, 0
    psq_l f1, 4(b), 0, 0
    ps_sub f2, f0, f1
    psq_l f0, 0(a), 0, 0
    psq_l f1, 0(b), 0, 0
    ps_mul f2, f2, f2
    ps_sub f0, f0, f1
    ps_madd f1, f0, f0, f2
    ps_sum0 f1, f1, f2, f2
    blr
}
#else
f32 PSVECSquareDistance(const void* a, const void* b) {
    const f32* p = a;
    const f32* q = b;
    f32 x = p[0] - q[0], y = p[1] - q[1], z = p[2] - q[2];

    return __builtin_fmaf(x, x, y * y) + z * z;
}
#endif

#ifdef __MWERKS__
f32 PSVECDistance(register const void* a, register const void* b) {
    register f32 xy, square, yz, half, three;

    asm {
        psq_l xy, 4(a), 0, 0
        psq_l square, 4(b), 0, 0
        ps_sub yz, xy, square
        psq_l xy, 0(a), 0, 0
        psq_l square, 0(b), 0, 0
        ps_mul yz, yz, yz
        ps_sub xy, xy, square
    }
    half = 0.5f;
    asm {
        ps_madd square, xy, xy, yz
        fsubs xy, half, half
        ps_sum0 square, square, yz, yz
        fcmpu xy, square
        beq done
    }
    three = 3.0f;
    asm {
        frsqrte xy, square
        fmuls yz, xy, xy
        fmuls xy, xy, half
        fnmsubs yz, yz, square, three
        fmuls xy, yz, xy
        fmuls square, square, xy
    done:
    }
    return square;
}
#else
f32 PSVECDistance(const void* a, const void* b) {
    f32 square = PSVECSquareDistance(a, b);

    return square == 0.0f ? square : square * RootPart(square);
}
#endif
