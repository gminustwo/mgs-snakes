#include "Sdk/MTX.h"

/* A point by a matrix. `to` may be `from`. */
#ifdef __MWERKS__
asm void PSMTXMultVec(register Mtx by, register const Vec* from, register Vec* to) {
    nofralloc
    psq_l f0, 0(from), 0, 0
    psq_l f2, 0(by), 0, 0
    psq_l f1, 8(from), 1, 0
    ps_mul f4, f2, f0
    psq_l f3, 8(by), 0, 0
    ps_madd f5, f3, f1, f4
    psq_l f8, 0x10(by), 0, 0
    ps_sum0 f6, f5, f6, f5
    psq_l f9, 0x18(by), 0, 0
    ps_mul f10, f8, f0
    psq_st f6, 0(to), 1, 0
    ps_madd f11, f9, f1, f10
    psq_l f2, 0x20(by), 0, 0
    ps_sum0 f12, f11, f12, f11
    psq_l f3, 0x28(by), 0, 0
    ps_mul f4, f2, f0
    psq_st f12, 4(to), 1, 0
    ps_madd f5, f3, f1, f4
    ps_sum0 f6, f5, f6, f5
    psq_st f6, 8(to), 1, 0
    blr
}
#else
void PSMTXMultVec(Mtx by, const Vec* from, Vec* to) {
    f32 x = from->x, y = from->y, z = from->z;
    f32 sums[3];
    s32 row;

    for (row = 0; row < 3; row++) {
        sums[row] = __builtin_fmaf(by[row][2], z, by[row][0] * x) + __builtin_fmaf(by[row][3], 1.0f, by[row][1] * y);
    }
    to->x = sums[0];
    to->y = sums[1];
    to->z = sums[2];
}
#endif
