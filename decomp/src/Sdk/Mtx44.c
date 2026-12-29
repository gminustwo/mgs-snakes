#include "Engine/Matrix.h"
#include "Sdk/MTX.h"

/* Matrices of four rows of four. */

/* A projection without perspective. */
void C_MTXOrtho(f32 to[4][4], f32 top, f32 bottom, f32 left, f32 right, f32 zNear, f32 zFar) {
    f32 part = 1.0f / (right - left);

    to[0][0] = 2.0f * part;
    to[0][1] = 0.0f;
    to[0][2] = 0.0f;
    to[0][3] = part * -(right + left);
    part = 1.0f / (top - bottom);
    to[1][0] = 0.0f;
    to[1][1] = 2.0f * part;
    to[1][2] = 0.0f;
    to[1][3] = part * -(top + bottom);
    to[2][0] = 0.0f;
    to[2][1] = 0.0f;
    part = 1.0f / (zFar - zNear);
    to[2][2] = -1.0f * part;
    to[2][3] = -zFar * part;
    to[3][0] = 0.0f;
    to[3][1] = 0.0f;
    to[3][2] = 0.0f;
    to[3][3] = 1.0f;
}

#ifdef __MWERKS__
void PSMTX44Identity(register Matrix* to) {
    register f32 one = 1.0f;
    register f32 zero = 0.0f;

    asm {
        stfs one, 0(to)
        psq_st zero, 4(to), 0, 0
        psq_st zero, 0xc(to), 0, 0
        stfs one, 0x14(to)
        psq_st zero, 0x18(to), 0, 0
        psq_st zero, 0x20(to), 0, 0
        stfs one, 0x28(to)
        psq_st zero, 0x2c(to), 0, 0
        psq_st zero, 0x34(to), 0, 0
        stfs one, 0x3c(to)
    }
}
#else
void PSMTX44Identity(Matrix* to) {
    f32 (*rows)[4] = (f32 (*)[4])to;
    s32 row, column;

    for (row = 0; row < 4; row++) {
        for (column = 0; column < 4; column++) rows[row][column] = row == column ? 1.0f : 0.0f;
    }
}
#endif

#ifdef __MWERKS__
asm void PSMTX44Copy(register const Matrix* from, register Matrix* to) {
    nofralloc
    psq_l f1, 0(from), 0, 0
    psq_st f1, 0(to), 0, 0
    psq_l f1, 8(from), 0, 0
    psq_st f1, 8(to), 0, 0
    psq_l f1, 0x10(from), 0, 0
    psq_st f1, 0x10(to), 0, 0
    psq_l f1, 0x18(from), 0, 0
    psq_st f1, 0x18(to), 0, 0
    psq_l f1, 0x20(from), 0, 0
    psq_st f1, 0x20(to), 0, 0
    psq_l f1, 0x28(from), 0, 0
    psq_st f1, 0x28(to), 0, 0
    psq_l f1, 0x30(from), 0, 0
    psq_st f1, 0x30(to), 0, 0
    psq_l f1, 0x38(from), 0, 0
    psq_st f1, 0x38(to), 0, 0
    blr
}
#else
void PSMTX44Copy(const Matrix* from, Matrix* to) {
    *to = *from;
}
#endif

/* `to` may be `first` or `second`: what is still needed of them is read before it is written over. */
#ifdef __MWERKS__
asm void PSMTX44Concat(register const Matrix* first, register const Matrix* second, register Matrix* to) {
    nofralloc
    psq_l f0, 0(first), 0, 0
    psq_l f2, 0(second), 0, 0
    ps_muls0 f6, f2, f0
    psq_l f3, 0x10(second), 0, 0
    psq_l f4, 0x20(second), 0, 0
    ps_madds1 f6, f3, f0, f6
    psq_l f1, 8(first), 0, 0
    psq_l f5, 0x30(second), 0, 0
    ps_madds0 f6, f4, f1, f6
    psq_l f0, 0x10(first), 0, 0
    ps_madds1 f6, f5, f1, f6
    psq_l f1, 0x18(first), 0, 0
    ps_muls0 f8, f2, f0
    ps_madds1 f8, f3, f0, f8
    psq_l f0, 0x20(first), 0, 0
    ps_madds0 f8, f4, f1, f8
    ps_madds1 f8, f5, f1, f8
    psq_l f1, 0x28(first), 0, 0
    ps_muls0 f10, f2, f0
    ps_madds1 f10, f3, f0, f10
    psq_l f0, 0x30(first), 0, 0
    ps_madds0 f10, f4, f1, f10
    ps_madds1 f10, f5, f1, f10
    psq_l f1, 0x38(first), 0, 0
    ps_muls0 f12, f2, f0
    psq_l f2, 8(second), 0, 0
    ps_madds1 f12, f3, f0, f12
    psq_l f0, 0(first), 0, 0
    ps_madds0 f12, f4, f1, f12
    psq_l f3, 0x18(second), 0, 0
    ps_madds1 f12, f5, f1, f12
    psq_l f1, 8(first), 0, 0
    ps_muls0 f7, f2, f0
    psq_l f4, 0x28(second), 0, 0
    ps_madds1 f7, f3, f0, f7
    psq_l f5, 0x38(second), 0, 0
    ps_madds0 f7, f4, f1, f7
    psq_l f0, 0x10(first), 0, 0
    ps_madds1 f7, f5, f1, f7
    psq_l f1, 0x18(first), 0, 0
    ps_muls0 f9, f2, f0
    psq_st f6, 0(to), 0, 0
    ps_madds1 f9, f3, f0, f9
    psq_l f0, 0x20(first), 0, 0
    ps_madds0 f9, f4, f1, f9
    psq_st f8, 0x10(to), 0, 0
    ps_madds1 f9, f5, f1, f9
    psq_l f1, 0x28(first), 0, 0
    ps_muls0 f11, f2, f0
    psq_st f10, 0x20(to), 0, 0
    ps_madds1 f11, f3, f0, f11
    psq_l f0, 0x30(first), 0, 0
    ps_madds0 f11, f4, f1, f11
    psq_st f12, 0x30(to), 0, 0
    ps_madds1 f11, f5, f1, f11
    psq_l f1, 0x38(first), 0, 0
    ps_muls0 f13, f2, f0
    psq_st f7, 8(to), 0, 0
    ps_madds1 f13, f3, f0, f13
    psq_st f9, 0x18(to), 0, 0
    ps_madds0 f13, f4, f1, f13
    psq_st f11, 0x28(to), 0, 0
    ps_madds1 f13, f5, f1, f13
    psq_st f13, 0x38(to), 0, 0
    blr
}
#else
void PSMTX44Concat(const Matrix* first, const Matrix* second, Matrix* to) {
    f32 (*a)[4] = (f32 (*)[4])first;
    f32 (*b)[4] = (f32 (*)[4])second;
    f32 sums[4][4];
    s32 row, column, i;

    for (row = 0; row < 4; row++) {
        for (column = 0; column < 4; column++) {
            f32 sum = b[0][column] * a[row][0];

            for (i = 1; i < 4; i++) sum = __builtin_fmaf(b[i][column], a[row][i], sum);
            sums[row][column] = sum;
        }
    }
    *to = *(Matrix*)sums;
}
#endif

/* `to` may be `from` (MatrixInvert): everything is read before anything is written over it. */
#ifdef __MWERKS__
asm void MTX44Transpose(register const Matrix* from, register Matrix* to) {
    nofralloc
    psq_l f0, 0(from), 0, 0
    psq_l f1, 0x10(from), 0, 0
    ps_merge00 f4, f0, f1
    psq_l f2, 8(from), 0, 0
    psq_st f4, 0(to), 0, 0
    ps_merge11 f5, f0, f1
    psq_l f3, 0x18(from), 0, 0
    psq_st f5, 0x10(to), 0, 0
    ps_merge00 f4, f2, f3
    psq_l f0, 0x20(from), 0, 0
    psq_st f4, 0x20(to), 0, 0
    ps_merge11 f5, f2, f3
    psq_l f1, 0x30(from), 0, 0
    psq_st f5, 0x30(to), 0, 0
    ps_merge00 f4, f0, f1
    psq_l f2, 0x28(from), 0, 0
    psq_st f4, 8(to), 0, 0
    ps_merge11 f5, f0, f1
    psq_l f3, 0x38(from), 0, 0
    psq_st f5, 0x18(to), 0, 0
    ps_merge00 f4, f2, f3
    psq_st f4, 0x28(to), 0, 0
    ps_merge11 f5, f2, f3
    psq_st f5, 0x38(to), 0, 0
    blr
}
#else
void MTX44Transpose(const Matrix* from, Matrix* to) {
    Matrix before = *from;
    f32 (*rows)[4] = (f32 (*)[4])&before;
    f32 (*turned)[4] = (f32 (*)[4])to;
    s32 row, column;

    for (row = 0; row < 4; row++) {
        for (column = 0; column < 4; column++) turned[row][column] = rows[column][row];
    }
}
#endif

#ifdef __MWERKS__
static inline f32 Size(register f32 x) {
    asm { fabs x, x }
    return x;
}
#else
static f32 Size(f32 x) { return __builtin_fabsf(x); }
#endif

/* Turns a copy into the matrix that changes nothing, row by row, and does the same to `to`, which begins as that one.
   0: there is no inverse, and `to` is half done. */
#define SWAP(a, b) \
    {              \
        f32 t = a; \
        a = b;     \
        b = t;     \
    }

u32 MTX44Inverse(const Matrix* from, Matrix* to) {
    f32 left[4][4];
    f32 (*rows)[4] = (f32 (*)[4])to;
    s32 column, row, best, i;
    f32 most, scale;

    PSMTX44Copy(from, (Matrix*)left);
    PSMTX44Identity(to);
    for (column = 0; column < 4; column++) {
        most = 0.0f;
        best = column;
        for (row = column; row < 4; row++) {
            f32 size = Size(left[row][column]);

            if (size > most) {
                most = size;
                best = row;
            }
        }
        if (0.0f == most) return 0;
        if (best != column) {
            for (i = 0; i < 4; i++) {
                SWAP(left[column][i], left[best][i]);
                SWAP(rows[column][i], rows[best][i]);
            }
        }
        scale = 1.0f / left[column][column];
        for (i = 0; i < 4; i++) {
            left[column][i] *= scale;
            rows[column][i] *= scale;
        }
        for (row = 0; row < 4; row++) {
            if (row == column) continue;
            scale = left[row][column];
            for (i = 0; i < 4; i++) {
                left[row][i] -= scale * left[column][i];
                rows[row][i] -= scale * rows[column][i];
            }
        }
    }
    return 1;
}
