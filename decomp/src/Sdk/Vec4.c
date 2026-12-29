#include "Sdk/MTX.h"

/* Four floats each, two at a time. */

#ifdef __MWERKS__
asm void PSVEC4Add(register const void* a, register const void* b, register void* to) {
    nofralloc
    psq_l f0, 0(a), 0, 0
    psq_l f1, 0(b), 0, 0
    ps_add f0, f0, f1
    psq_st f0, 0(to), 0, 0
    psq_l f0, 8(a), 0, 0
    psq_l f1, 8(b), 0, 0
    ps_add f0, f0, f1
    psq_st f0, 8(to), 0, 0
    blr
}
#else
void PSVEC4Add(const void* a, const void* b, void* to) {
    const f32* p = a;
    const f32* q = b;
    f32* sums = to;
    s32 i;

    for (i = 0; i < 4; i++) sums[i] = p[i] + q[i];
}
#endif

#ifdef __MWERKS__
asm void PSVEC4Subtract(register const void* a, register const void* b, register void* to) {
    nofralloc
    psq_l f0, 0(a), 0, 0
    psq_l f1, 0(b), 0, 0
    ps_sub f0, f0, f1
    psq_st f0, 0(to), 0, 0
    psq_l f0, 8(a), 0, 0
    psq_l f1, 8(b), 0, 0
    ps_sub f0, f0, f1
    psq_st f0, 8(to), 0, 0
    blr
}
#else
void PSVEC4Subtract(const void* a, const void* b, void* to) {
    const f32* p = a;
    const f32* q = b;
    f32* sums = to;
    s32 i;

    for (i = 0; i < 4; i++) sums[i] = p[i] - q[i];
}
#endif

#ifdef __MWERKS__
asm void PSVEC4Scale(register const void* from, register void* to, register f32 scale) {
    nofralloc
    psq_l f0, 0(from), 0, 0
    psq_l f2, 8(from), 0, 0
    ps_muls0 f0, f0, scale
    psq_st f0, 0(to), 0, 0
    ps_muls0 f2, f2, scale
    psq_st f2, 8(to), 0, 0
    blr
}
#else
void PSVEC4Scale(const void* from, void* to, f32 scale) {
    const f32* p = from;
    f32* scaled = to;
    s32 i;

    for (i = 0; i < 4; i++) scaled[i] = p[i] * scale;
}
#endif
