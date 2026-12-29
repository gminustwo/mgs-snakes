#include "Sdk/MTX.h"

#include "Runtime/Math.h"

/* Matrices of three rows of four; the last column is the offset. The game has most of them in assembly, two numbers at a time. */

#ifdef __MWERKS__
void PSMTXIdentity(register Mtx to) {
    register f32 zero = 0.0f;
    register f32 one = 1.0f;
    register f32 zeroOne;
    register f32 oneZero;

    asm {
        psq_st zero, 0x08(to), 0, 0
        ps_merge01 zeroOne, zero, one
        psq_st zero, 0x18(to), 0, 0
        ps_merge10 oneZero, one, zero
        psq_st zero, 0x20(to), 0, 0
        psq_st zeroOne, 0x10(to), 0, 0
        psq_st oneZero, 0x00(to), 0, 0
        psq_st oneZero, 0x28(to), 0, 0
    }
}
#else
void PSMTXIdentity(Mtx to) {
    s32 row, column;

    for (row = 0; row < 3; row++) {
        for (column = 0; column < 4; column++) to[row][column] = row == column ? 1.0f : 0.0f;
    }
}
#endif

#ifdef __MWERKS__
asm void PSMTXCopy(register Mtx from, register Mtx to) {
    nofralloc
    psq_l f0, 0(from), 0, 0
    psq_st f0, 0(to), 0, 0
    psq_l f1, 8(from), 0, 0
    psq_st f1, 8(to), 0, 0
    psq_l f2, 0x10(from), 0, 0
    psq_st f2, 0x10(to), 0, 0
    psq_l f3, 0x18(from), 0, 0
    psq_st f3, 0x18(to), 0, 0
    psq_l f4, 0x20(from), 0, 0
    psq_st f4, 0x20(to), 0, 0
    psq_l f5, 0x28(from), 0, 0
    psq_st f5, 0x28(to), 0, 0
    blr
}
#else
void PSMTXCopy(Mtx from, Mtx to) {
    s32 row, column;

    for (row = 0; row < 3; row++) {
        for (column = 0; column < 4; column++) to[row][column] = from[row][column];
    }
}
#endif

static f32 sZeroOne[2] = {0.0f, 1.0f};

/* `to` may be `a` or `b`. */
#ifdef __MWERKS__
asm void PSMTXConcat(register Mtx a, register Mtx b, register Mtx to) {
    nofralloc
    stwu r1, -0x40(r1)
    psq_l f0, 0(a), 0, 0
    stfd f14, 8(r1)
    psq_l f6, 0(b), 0, 0
    lis r6, sZeroOne@ha
    psq_l f7, 8(b), 0, 0
    stfd f15, 0x10(r1)
    addi r6, r6, sZeroOne@l
    stfd f31, 0x28(r1)
    psq_l f8, 0x10(b), 0, 0
    ps_muls0 f12, f6, f0
    psq_l f2, 0x10(a), 0, 0
    ps_muls0 f13, f7, f0
    psq_l f31, 0(r6), 0, 0
    ps_muls0 f14, f6, f2
    psq_l f9, 0x18(b), 0, 0
    ps_muls0 f15, f7, f2
    psq_l f1, 8(a), 0, 0
    ps_madds1 f12, f8, f0, f12
    psq_l f3, 0x18(a), 0, 0
    ps_madds1 f14, f8, f2, f14
    psq_l f10, 0x20(b), 0, 0
    ps_madds1 f13, f9, f0, f13
    psq_l f11, 0x28(b), 0, 0
    ps_madds1 f15, f9, f2, f15
    psq_l f4, 0x20(a), 0, 0
    psq_l f5, 0x28(a), 0, 0
    ps_madds0 f12, f10, f1, f12
    ps_madds0 f13, f11, f1, f13
    ps_madds0 f14, f10, f3, f14
    ps_madds0 f15, f11, f3, f15
    psq_st f12, 0(to), 0, 0
    ps_muls0 f2, f6, f4
    ps_madds1 f13, f31, f1, f13
    ps_muls0 f0, f7, f4
    psq_st f14, 0x10(to), 0, 0
    ps_madds1 f15, f31, f3, f15
    psq_st f13, 8(to), 0, 0
    ps_madds1 f2, f8, f4, f2
    ps_madds1 f0, f9, f4, f0
    ps_madds0 f2, f10, f5, f2
    lfd f14, 8(r1)
    psq_st f15, 0x18(to), 0, 0
    ps_madds0 f0, f11, f5, f0
    psq_st f2, 0x20(to), 0, 0
    ps_madds1 f0, f31, f5, f0
    lfd f15, 0x10(r1)
    psq_st f0, 0x28(to), 0, 0
    lfd f31, 0x28(r1)
    addi r1, r1, 0x40
    blr
}
#else
void PSMTXConcat(Mtx a, Mtx b, Mtx to) {
    Mtx sum;
    s32 row, column;

    for (row = 0; row < 3; row++) {
        for (column = 0; column < 4; column++) {
            f32 part = b[0][column] * a[row][0];

            part = __builtin_fmaf(b[1][column], a[row][1], part);
            part = __builtin_fmaf(b[2][column], a[row][2], part);
            if (column >= 2) part = __builtin_fmaf(sZeroOne[column - 2], a[row][3], part);
            sum[row][column] = part;
        }
    }
    PSMTXCopy(sum, to);
}
#endif

/* Without the offset: that becomes 0. */
#ifdef __MWERKS__
void PSMTXTranspose(register Mtx from, register Mtx to) {
    register f32 zero = 0.0f;
    register f32 a, b, c, d, e;

    asm {
        psq_l a, 0(from), 0, 0
        stfs zero, 0x2c(to)
        psq_l b, 0x10(from), 0, 0
        ps_merge00 d, a, b
        psq_l c, 8(from), 1, 0
        ps_merge11 e, a, b
        psq_l b, 0x18(from), 1, 0
        psq_st d, 0(to), 0, 0
        psq_l a, 0x20(from), 0, 0
        ps_merge00 b, c, b
        psq_st e, 0x10(to), 0, 0
        ps_merge00 d, a, zero
        psq_st b, 0x20(to), 0, 0
        ps_merge10 e, a, zero
        psq_st d, 8(to), 0, 0
        lfs c, 0x28(from)
        psq_st e, 0x18(to), 0, 0
        stfs c, 0x28(to)
    }
}
#else
void PSMTXTranspose(Mtx from, Mtx to) {
    Mtx turned;
    s32 row, column;

    for (row = 0; row < 3; row++) {
        for (column = 0; column < 3; column++) turned[row][column] = from[column][row];
        turned[row][3] = 0.0f;
    }
    PSMTXCopy(turned, to);
}
#endif

#ifndef __MWERKS__
/* What both inverses begin with: the inverse of the 3 by 3 part, rows and columns swapped. 0: it has none. */
static s32 Cofactors(Mtx from, f32 to[3][3]) {
    f32 whole, guess;
    s32 row, column;

    for (row = 0; row < 3; row++) {
        const f32* next = from[(row + 1) % 3];
        const f32* last = from[(row + 2) % 3];

        for (column = 0; column < 3; column++) {
            s32 a = (column + 1) % 3, b = (column + 2) % 3;

            to[row][column] = __builtin_fmaf(next[a], last[b], -(last[a] * next[b]));
        }
    }
    whole = from[0][0] * to[0][0];
    whole = __builtin_fmaf(from[1][0], to[1][0], whole);
    whole = __builtin_fmaf(from[2][0], to[2][0], whole);
    if (whole == 0.0f) return 0;
    guess = __builtin_ppc_fres(whole);
    guess = -__builtin_fmaf(whole, guess * guess, -(guess + guess));
    for (row = 0; row < 3; row++) {
        for (column = 0; column < 3; column++) to[row][column] *= guess;
    }
    return 1;
}
#endif

#ifdef __MWERKS__
asm u32 PSMTXInverse(register Mtx from, register Mtx to) {
    nofralloc
    psq_l f0, 0(from), 1, 0
    psq_l f1, 4(from), 0, 0
    psq_l f2, 0x10(from), 1, 0
    ps_merge10 f6, f1, f0
    psq_l f3, 0x14(from), 0, 0
    psq_l f4, 0x20(from), 1, 0
    ps_merge10 f7, f3, f2
    psq_l f5, 0x24(from), 0, 0
    ps_mul f11, f3, f6
    ps_mul f13, f5, f7
    ps_merge10 f8, f5, f4
    ps_msub f11, f1, f7, f11
    ps_mul f12, f1, f8
    ps_msub f13, f3, f8, f13
    ps_mul f10, f3, f4
    ps_msub f12, f5, f6, f12
    ps_mul f9, f0, f5
    ps_mul f8, f1, f2
    ps_sub f6, f6, f6
    ps_msub f10, f2, f5, f10
    ps_mul f7, f0, f13
    ps_msub f9, f1, f4, f9
    ps_madd f7, f2, f12, f7
    ps_msub f8, f0, f3, f8
    ps_madd f7, f4, f11, f7
    ps_cmpo0 cr0, f7, f6
    bne exists
    li r3, 0
    blr
exists:
    fres f0, f7
    ps_add f6, f0, f0
    ps_mul f5, f0, f0
    ps_nmsub f0, f7, f5, f6
    lfs f1, 0xc(from)
    ps_muls0 f13, f13, f0
    lfs f2, 0x1c(from)
    ps_muls0 f12, f12, f0
    lfs f3, 0x2c(from)
    ps_muls0 f11, f11, f0
    ps_merge00 f5, f13, f12
    ps_muls0 f10, f10, f0
    ps_merge11 f4, f13, f12
    ps_muls0 f9, f9, f0
    psq_st f5, 0(to), 0, 0
    ps_mul f6, f13, f1
    psq_st f4, 0x10(to), 0, 0
    ps_muls0 f8, f8, f0
    ps_madd f6, f12, f2, f6
    psq_st f10, 0x20(to), 1, 0
    ps_nmadd f6, f11, f3, f6
    psq_st f9, 0x24(to), 1, 0
    ps_mul f7, f10, f1
    ps_merge00 f5, f11, f6
    psq_st f8, 0x28(to), 1, 0
    ps_merge11 f4, f11, f6
    psq_st f5, 8(to), 0, 0
    ps_madd f7, f9, f2, f7
    psq_st f4, 0x18(to), 0, 0
    ps_nmadd f7, f8, f3, f7
    li r3, 1
    psq_st f7, 0x2c(to), 1, 0
    blr
}
#else
u32 PSMTXInverse(Mtx from, Mtx to) {
    f32 parts[3][3];
    f32 x = from[0][3], y = from[1][3], z = from[2][3];
    s32 row, column;

    if (!Cofactors(from, parts)) return 0;
    for (row = 0; row < 3; row++) {
        f32 moved = parts[0][row] * x;

        for (column = 0; column < 3; column++) to[row][column] = parts[column][row];
        moved = __builtin_fmaf(parts[1][row], y, moved);
        to[row][3] = -__builtin_fmaf(parts[2][row], z, moved);
    }
    return 1;
}
#endif

/* The inverse with rows and columns swapped, without the offset: for normals. */
#ifdef __MWERKS__
asm u32 PSMTXInvXpose(register Mtx from, register Mtx to) {
    nofralloc
    psq_l f0, 0(from), 1, 0
    psq_l f1, 4(from), 0, 0
    psq_l f2, 0x10(from), 1, 0
    ps_merge10 f6, f1, f0
    psq_l f3, 0x14(from), 0, 0
    psq_l f4, 0x20(from), 1, 0
    ps_merge10 f7, f3, f2
    psq_l f5, 0x24(from), 0, 0
    ps_mul f11, f3, f6
    ps_merge10 f8, f5, f4
    ps_mul f13, f5, f7
    ps_msub f11, f1, f7, f11
    ps_mul f12, f1, f8
    ps_msub f13, f3, f8, f13
    ps_msub f12, f5, f6, f12
    ps_mul f10, f3, f4
    ps_mul f9, f0, f5
    ps_mul f8, f1, f2
    ps_msub f10, f2, f5, f10
    ps_msub f9, f1, f4, f9
    ps_msub f8, f0, f3, f8
    ps_mul f7, f0, f13
    ps_sub f1, f1, f1
    ps_madd f7, f2, f12, f7
    ps_madd f7, f4, f11, f7
    ps_cmpo0 cr0, f7, f1
    bne exists
    li r3, 0
    blr
exists:
    fres f0, f7
    psq_st f1, 0xc(to), 1, 0
    ps_add f6, f0, f0
    ps_mul f5, f0, f0
    psq_st f1, 0x1c(to), 1, 0
    ps_nmsub f0, f7, f5, f6
    psq_st f1, 0x2c(to), 1, 0
    ps_muls0 f13, f13, f0
    ps_muls0 f12, f12, f0
    ps_muls0 f11, f11, f0
    psq_st f13, 0(to), 0, 0
    psq_st f12, 0x10(to), 0, 0
    ps_muls0 f10, f10, f0
    ps_muls0 f9, f9, f0
    psq_st f11, 0x20(to), 0, 0
    psq_st f10, 8(to), 1, 0
    ps_muls0 f8, f8, f0
    li r3, 1
    psq_st f9, 0x18(to), 1, 0
    psq_st f8, 0x28(to), 1, 0
    blr
}
#else
u32 PSMTXInvXpose(Mtx from, Mtx to) {
    f32 parts[3][3];
    s32 row, column;

    if (!Cofactors(from, parts)) return 0;
    for (row = 0; row < 3; row++) {
        for (column = 0; column < 3; column++) to[row][column] = parts[row][column];
        to[row][3] = 0.0f;
    }
    return 1;
}
#endif

void PSMTXRotRad(Mtx to, char axis, f32 angle) {
    f32 sine = SinFloat(angle);
    f32 cosine = CosFloat(angle);

    PSMTXRotTrig(to, axis, sine, cosine);
}

/* About 'x', 'y' or 'z' (or the capital). */
#ifdef __MWERKS__
void PSMTXRotTrig(register Mtx to, register char axis, register f32 sine, register f32 cosine) {
    register f32 zero, one;
    register f32 a, b, c, d;

    asm {
        frsp d, sine
        frsp c, cosine
    }
    zero = 0.0f;
    one = 1.0f;
    asm {
        ori r0, axis, 0x20
        ps_neg a, d
        cmplwi r0, 0x78
        beq x
        cmplwi r0, 0x79
        beq y
        cmplwi r0, 0x7a
        beq z
        b done
    x:
        psq_st one, 0(to), 1, 0
        psq_st zero, 4(to), 0, 0
        ps_merge00 b, d, c
        psq_st zero, 0xc(to), 0, 0
        ps_merge00 one, c, a
        psq_st zero, 0x1c(to), 0, 0
        psq_st zero, 0x2c(to), 1, 0
        psq_st b, 0x24(to), 0, 0
        psq_st one, 0x14(to), 0, 0
        b done
    y:
        ps_merge00 b, c, zero
        ps_merge00 one, zero, one
        psq_st zero, 0x18(to), 0, 0
        psq_st b, 0(to), 0, 0
        ps_merge00 a, a, zero
        ps_merge00 zero, d, zero
        psq_st b, 0x28(to), 0, 0
        psq_st one, 0x10(to), 0, 0
        psq_st zero, 8(to), 0, 0
        psq_st a, 0x20(to), 0, 0
        b done
    z:
        psq_st zero, 8(to), 0, 0
        ps_merge00 b, d, c
        ps_merge00 a, c, a
        psq_st zero, 0x18(to), 0, 0
        psq_st zero, 0x20(to), 0, 0
        ps_merge00 one, one, zero
        psq_st b, 0x10(to), 0, 0
        psq_st a, 0(to), 0, 0
        psq_st one, 0x28(to), 0, 0
    done:
    }
}
#else
void PSMTXRotTrig(Mtx to, char axis, f32 sine, f32 cosine) {
    s32 row, column, a, b;

    axis |= 'a' - 'A';
    if (axis < 'x' || axis > 'z') return;
    a = (axis - 'x' + 1) % 3;
    b = (axis - 'x' + 2) % 3;
    for (row = 0; row < 3; row++) {
        for (column = 0; column < 4; column++) to[row][column] = row == column ? 1.0f : 0.0f;
    }
    to[a][a] = cosine;
    to[a][b] = -sine;
    to[b][a] = sine;
    to[b][b] = cosine;
}
#endif

#ifdef __MWERKS__
void PSMTXTrans(register Mtx to, register f32 x, register f32 y, register f32 z) {
    register f32 zero = 0.0f;
    register f32 one = 1.0f;

    asm {
        stfs x, 0xc(to)
        stfs y, 0x1c(to)
        psq_st zero, 4(to), 0, 0
        psq_st zero, 0x20(to), 0, 0
        stfs zero, 0x10(to)
        stfs one, 0x14(to)
        stfs zero, 0x18(to)
        stfs one, 0x28(to)
        stfs z, 0x2c(to)
        stfs one, 0(to)
    }
}
#else
void PSMTXTrans(Mtx to, f32 x, f32 y, f32 z) {
    PSMTXIdentity(to);
    to[0][3] = x;
    to[1][3] = y;
    to[2][3] = z;
}
#endif

#ifdef __MWERKS__
asm void PSMTXTransApply(register Mtx from, register Mtx to, register f32 x, register f32 y, register f32 z) {
    nofralloc
    psq_l f4, 0(from), 0, 0
    frsp x, x
    psq_l f5, 8(from), 0, 0
    frsp y, y
    psq_l f7, 0x18(from), 0, 0
    frsp z, z
    psq_l f8, 0x28(from), 0, 0
    psq_st f4, 0(to), 0, 0
    ps_sum1 f5, x, f5, f5
    psq_l f6, 0x10(from), 0, 0
    psq_st f5, 8(to), 0, 0
    ps_sum1 f7, y, f7, f7
    psq_l f9, 0x20(from), 0, 0
    psq_st f6, 0x10(to), 0, 0
    ps_sum1 f8, z, f8, f8
    psq_st f7, 0x18(to), 0, 0
    psq_st f9, 0x20(to), 0, 0
    psq_st f8, 0x28(to), 0, 0
    blr
}
#else
void PSMTXTransApply(Mtx from, Mtx to, f32 x, f32 y, f32 z) {
    PSMTXCopy(from, to);
    to[0][3] += x;
    to[1][3] += y;
    to[2][3] += z;
}
#endif

#ifdef __MWERKS__
void PSMTXScale(register Mtx to, register f32 x, register f32 y, register f32 z) {
    register f32 zero = 0.0f;

    asm {
        stfs x, 0(to)
        psq_st zero, 4(to), 0, 0
        psq_st zero, 0xc(to), 0, 0
        stfs y, 0x14(to)
        psq_st zero, 0x18(to), 0, 0
        psq_st zero, 0x20(to), 0, 0
        stfs z, 0x28(to)
        stfs zero, 0x2c(to)
    }
}
#else
void PSMTXScale(Mtx to, f32 x, f32 y, f32 z) {
    PSMTXIdentity(to);
    to[0][0] = x;
    to[1][1] = y;
    to[2][2] = z;
}
#endif

#ifdef __MWERKS__
asm void PSMTXScaleApply(register Mtx from, register Mtx to, register f32 x, register f32 y, register f32 z) {
    nofralloc
    frsp x, x
    psq_l f4, 0(from), 0, 0
    frsp f2, f2
    psq_l f5, 8(from), 0, 0
    frsp z, z
    ps_muls0 f4, f4, x
    psq_l f6, 0x10(from), 0, 0
    ps_muls0 f5, f5, x
    psq_l f7, 0x18(from), 0, 0
    ps_muls0 f6, f6, f2
    psq_l f8, 0x20(from), 0, 0
    psq_st f4, 0(to), 0, 0
    ps_muls0 f7, f7, f2
    psq_l f2, 0x28(from), 0, 0
    psq_st f5, 8(to), 0, 0
    ps_muls0 f8, f8, z
    psq_st f6, 0x10(to), 0, 0
    ps_muls0 f2, f2, z
    psq_st f7, 0x18(to), 0, 0
    psq_st f8, 0x20(to), 0, 0
    psq_st f2, 0x28(to), 0, 0
    blr
}
#else
void PSMTXScaleApply(Mtx from, Mtx to, f32 x, f32 y, f32 z) {
    s32 column;

    for (column = 0; column < 4; column++) {
        to[0][column] = from[0][column] * x;
        to[1][column] = from[1][column] * y;
        to[2][column] = from[2][column] * z;
    }
}
#endif

/* Of a quaternion, which need not be of length 1. */
#ifdef __MWERKS__
void PSMTXQuat(register Mtx to, register const Vec4* from) {
    register f32 zero;
    register f32 one = 1.0f;
    register f32 two;
    register f32 a, b, c, d, e, f, g, h, i;

    asm {
        psq_l b, 0(from), 0, 0
        psq_l c, 8(from), 0, 0
        fsubs zero, one, one
        fadds two, one, one
        ps_mul d, b, b
        ps_merge10 g, b, b
        ps_madd f, c, c, d
        ps_mul e, c, c
        ps_sum0 a, f, f, f
        ps_muls1 h, g, c
        fres i, a
        ps_sum1 f, e, f, d
        ps_nmsub a, a, i, two
        ps_muls1 e, c, c
        ps_mul a, i, a
        ps_sum0 d, d, d, d
        fmuls a, a, two
        ps_madd i, b, g, e
        ps_msub e, b, g, e
        psq_st zero, 0xc(to), 1, 0
        ps_nmsub d, d, a, one
        ps_nmsub f, f, a, one
        psq_st zero, 0x2c(to), 1, 0
        ps_mul i, i, a
        ps_mul e, e, a
        psq_st d, 0x28(to), 1, 0
        ps_madds0 g, b, c, h
        ps_merge00 c, i, f
        ps_nmsub h, h, two, g
        ps_merge10 b, f, e
        psq_st c, 0x10(to), 0, 0
        ps_mul g, g, a
        ps_mul h, h, a
        psq_st b, 0(to), 0, 0
        psq_st g, 8(to), 1, 0
        ps_merge10 e, h, zero
        ps_merge01 i, h, g
        psq_st e, 0x18(to), 0, 0
        psq_st i, 0x20(to), 0, 0
    }
}
#else
void PSMTXQuat(Mtx to, const Vec4* from) {
    f32 x = from->x, y = from->y, z = from->z, w = from->w;
    f32 xx = x * x, yy = y * y, zz = z * z;
    f32 yw = y * w, xw = x * w, zw = z * w;
    f32 square = __builtin_fmaf(z, z, xx) + __builtin_fmaf(w, w, yy);
    f32 guess = __builtin_ppc_fres(square);
    f32 scale = guess * -__builtin_fmaf(square, guess, -2.0f) * 2.0f;
    f32 xzPlus = __builtin_fmaf(x, z, yw), yzPlus = __builtin_fmaf(y, z, xw);

    to[0][0] = -__builtin_fmaf(zz + yy, scale, -1.0f);
    to[0][1] = __builtin_fmaf(x, y, -zw) * scale;
    to[0][2] = xzPlus * scale;
    to[0][3] = 0.0f;
    to[1][0] = __builtin_fmaf(x, y, zw) * scale;
    to[1][1] = -__builtin_fmaf(__builtin_fmaf(z, z, xx), scale, -1.0f);
    to[1][2] = -__builtin_fmaf(xw, 2.0f, -yzPlus) * scale;
    to[1][3] = 0.0f;
    to[2][0] = -__builtin_fmaf(yw, 2.0f, -xzPlus) * scale;
    to[2][1] = yzPlus * scale;
    to[2][2] = -__builtin_fmaf(xx + yy, scale, -1.0f);
    to[2][3] = 0.0f;
}
#endif

/* What moves the world so that the eye is at 0 and looks along -z. */
void C_MTXLookAt(Mtx to, const Vec* eye, const Vec* up, const Vec* target) {
    Vec back, right, above;

    back.x = eye->x - target->x;
    back.y = eye->y - target->y;
    back.z = eye->z - target->z;
    PSVECNormalize(&back, &back);
    PSVECCrossProduct(up, &back, &right);
    PSVECNormalize(&right, &right);
    PSVECCrossProduct(&back, &right, &above);
    to[0][0] = right.x;
    to[0][1] = right.y;
    to[0][2] = right.z;
    to[0][3] = -(eye->x * right.x + eye->y * right.y + eye->z * right.z);
    to[1][0] = above.x;
    to[1][1] = above.y;
    to[1][2] = above.z;
    to[1][3] = -(eye->x * above.x + eye->y * above.y + eye->z * above.z);
    to[2][0] = back.x;
    to[2][1] = back.y;
    to[2][2] = back.z;
    to[2][3] = -(eye->x * back.x + eye->y * back.y + eye->z * back.z);
}

/* From the view to a place in a texture; nearZ, then scale and offset of both directions. */
void C_MTXLightFrustum(Mtx to, f32 top, f32 bottom, f32 left, f32 right, f32 zNear, f32 scaleS, f32 scaleT, f32 moveS, f32 moveT) {
    f32 part = 1.0f / (right - left);

    to[0][0] = scaleS * (2.0f * zNear * part);
    to[0][1] = 0.0f;
    to[0][2] = scaleS * (part * (right + left)) - moveS;
    to[0][3] = 0.0f;
    part = 1.0f / (top - bottom);
    to[1][0] = 0.0f;
    to[1][1] = scaleT * (2.0f * zNear * part);
    to[1][2] = scaleT * (part * (top + bottom)) - moveT;
    to[1][3] = 0.0f;
    to[2][0] = 0.0f;
    to[2][1] = 0.0f;
    to[2][2] = -1.0f;
    to[2][3] = 0.0f;
}

void C_MTXLightPerspective(Mtx to, f32 angle, f32 aspect, f32 scaleS, f32 scaleT, f32 moveS, f32 moveT) {
    f32 half = 0.5f * angle;
    f32 cotangent;

    half = half * 0.017453292f;
    cotangent = 1.0f / TanFloat(half);
    to[0][0] = scaleS * (cotangent / aspect);
    to[0][1] = 0.0f;
    to[0][2] = -moveS;
    to[0][3] = 0.0f;
    to[1][0] = 0.0f;
    to[1][1] = cotangent * scaleT;
    to[1][2] = -moveT;
    to[1][3] = 0.0f;
    to[2][0] = 0.0f;
    to[2][1] = 0.0f;
    to[2][2] = -1.0f;
    to[2][3] = 0.0f;
}
