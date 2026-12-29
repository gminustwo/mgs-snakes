#include "Sdk/PPCArch.h"

/* Assembly in the game: C has no words for these registers. The bodies for clang are the compiler's own functions for them. */
enum { kNoSpeculation = 0x200 };            /* HID0 */

#ifdef __MWERKS__

asm u32 PPCMfmsr(void) {
    nofralloc
    mfmsr r3
    blr
}

asm void PPCMtmsr(register u32 value) {
    nofralloc
    mtmsr value
    blr
}

asm u32 PPCMfhid0(void) {
    nofralloc
    mfspr r3, HID0
    blr
}

asm void PPCMthid0(register u32 value) {
    nofralloc
    mtspr HID0, value
    blr
}

asm u32 PPCMfl2cr(void) {
    nofralloc
    mfspr r3, L2CR
    blr
}

asm void PPCMtl2cr(register u32 value) {
    nofralloc
    mtspr L2CR, value
    blr
}

asm void PPCMtdec(register u32 value) {
    nofralloc
    mtdec value
    blr
}

asm void PPCSync(void) {
    nofralloc
    sc
    blr
}

asm void PPCHalt(void) {
    nofralloc
    sync
loop:
    nop
    li r3, 0
    nop
    b loop
}

asm void PPCMtmmcr0(register u32 value) {
    nofralloc
    mtspr MMCR0, value
    blr
}

asm void PPCMtmmcr1(register u32 value) {
    nofralloc
    mtspr MMCR1, value
    blr
}

asm void PPCMtpmc1(register u32 value) {
    nofralloc
    mtspr PMC1, value
    blr
}

asm void PPCMtpmc2(register u32 value) {
    nofralloc
    mtspr PMC2, value
    blr
}

asm void PPCMtpmc3(register u32 value) {
    nofralloc
    mtspr PMC3, value
    blr
}

asm void PPCMtpmc4(register u32 value) {
    nofralloc
    mtspr PMC4, value
    blr
}

#else

u32 PPCMfmsr(void) { return __builtin_ppc_mfmsr(); }
void PPCMtmsr(u32 value) { __builtin_ppc_mtmsr(value); }
u32 PPCMfhid0(void) { return __builtin_ppc_mfspr(1008); }
void PPCMthid0(u32 value) { __builtin_ppc_mtspr(1008, value); }
u32 PPCMfl2cr(void) { return __builtin_ppc_mfspr(1017); }
void PPCMtl2cr(u32 value) { __builtin_ppc_mtspr(1017, value); }
void PPCMtdec(u32 value) { __builtin_ppc_mtspr(22, value); }
void PPCSync(void) { __builtin_ppc_sync(); }        /* stands in for `sc`, which clang has no function for */

void PPCHalt(void) {
    __builtin_ppc_sync();
    for (;;) {}
}

void PPCMtmmcr0(u32 value) { __builtin_ppc_mtspr(952, value); }
void PPCMtmmcr1(u32 value) { __builtin_ppc_mtspr(956, value); }
void PPCMtpmc1(u32 value) { __builtin_ppc_mtspr(953, value); }
void PPCMtpmc2(u32 value) { __builtin_ppc_mtspr(954, value); }
void PPCMtpmc3(u32 value) { __builtin_ppc_mtspr(957, value); }
void PPCMtpmc4(u32 value) { __builtin_ppc_mtspr(958, value); }

#endif

/* The state is in the lower half of a float register. */
typedef union FloatState {
    f64 mFloat;
    struct {
        u32 mUpper;
        u32 mState;
    } mWords;
} FloatState;

u32 PPCMffpscr(void) {
    FloatState all;
#ifdef __MWERKS__
    asm {
        mffs f31
        stfd f31, all.mFloat
    }
#else
    all.mFloat = __builtin_ppc_mffs();
#endif
    return all.mWords.mState;
}

void PPCMtfpscr(u32 value) {
    FloatState all;
    all.mWords.mUpper = 0;
    all.mWords.mState = value;
#ifdef __MWERKS__
    asm {
        lfd f31, all.mFloat
        mtfsf 0xFF, f31
    }
#else
    __builtin_ppc_mtfsf(0xFF, all.mFloat);
#endif
}

#ifdef __MWERKS__

asm u32 PPCMfhid2(void) {
    nofralloc
    mfspr r3, 920
    blr
}

asm void PPCMthid2(register u32 value) {
    nofralloc
    mtspr 920, value
    blr
}

asm u32 PPCMfwpar(void) {
    nofralloc
    sync
    mfspr r3, WPAR
    blr
}

asm void PPCMtwpar(register u32 value) {
    nofralloc
    mtspr WPAR, value
    blr
}

#else

u32 PPCMfhid2(void) { return __builtin_ppc_mfspr(920); }
void PPCMthid2(u32 value) { __builtin_ppc_mtspr(920, value); }

u32 PPCMfwpar(void) {
    __builtin_ppc_sync();
    return __builtin_ppc_mfspr(921);
}

void PPCMtwpar(u32 value) { __builtin_ppc_mtspr(921, value); }

#endif

void PPCDisableSpeculation(void) { PPCMthid0(PPCMfhid0() | kNoSpeculation); }

#ifdef __MWERKS__
asm void PPCSetFpNonIEEEMode(void) {
    nofralloc
    mtfsb1 29
    blr
}
#else
void PPCSetFpNonIEEEMode(void) { __builtin_ppc_mtfsb1(29); }
#endif
