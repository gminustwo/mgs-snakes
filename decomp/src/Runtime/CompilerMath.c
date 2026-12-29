#include "types.h"

/* What the compiler calls for arithmetic the processor doesn't have. All of it is assembly in the game; the test runs check the C
   further down against it, never the assembly itself. The names are the compiler's own. */

const f64 gUnsignedLimits[3] = {0.0, 4294967296.0, 2147483648.0};

#ifdef __MWERKS__

asm u32 __cvt_fp2unsigned(f64 x) {
    nofralloc
    stwu r1, -0x10(r1)
    lis r4, gUnsignedLimits@h
    ori r4, r4, gUnsignedLimits@l
    li r3, 0
    lfd f0, 0(r4)
    lfd f3, 8(r4)
    lfd f4, 0x10(r4)
    fcmpu cr0, f1, f0
    fcmpu cr6, f1, f3
    blt done
    addi r3, r3, -1
    bge cr6, done
    fcmpu cr7, f1, f4
    fmr f2, f1
    blt cr7, small
    fsub f2, f1, f4
small:
    fctiwz f2, f2
    stfd f2, 8(r1)
    lwz r3, 0xc(r1)
    blt cr7, done
    addis r3, r3, 0x8000
done:
    addi r1, r1, 0x10
    blr
}

/* Functions that use many saved registers call these; r11 is the caller's frame. Each number is an entry of its own, and all run on to
   the end: one function for each table of them in the library, cut here where the game calls. */
void _savefpr_15(void), _savefpr_16(void), _savefpr_17(void), _savefpr_18(void), _savefpr_19(void), _savefpr_20(void);
void _savefpr_21(void), _savefpr_22(void), _savefpr_23(void), _savefpr_24(void), _savefpr_30(void), _savefpr_31(void);
void _restfpr_15(void), _restfpr_16(void), _restfpr_17(void), _restfpr_18(void), _restfpr_19(void), _restfpr_20(void);
void _restfpr_21(void), _restfpr_22(void), _restfpr_23(void), _restfpr_24(void), _restfpr_30(void), _restfpr_31(void);
void _savegpr_15(void), _savegpr_16(void), _savegpr_17(void), _savegpr_20(void), _savegpr_28(void), _savegpr_29(void);
void _savegpr_30(void), _savegpr_31(void);
void _restgpr_15(void), _restgpr_16(void), _restgpr_17(void), _restgpr_20(void), _restgpr_28(void), _restgpr_29(void);
void _restgpr_30(void), _restgpr_31(void);

asm void _savefpr_14(void) {
    nofralloc
    stfd f14, -0x90(r11)
    entry _savefpr_15
    stfd f15, -0x88(r11)
    entry _savefpr_16
    stfd f16, -0x80(r11)
    entry _savefpr_17
    stfd f17, -0x78(r11)
    entry _savefpr_18
    stfd f18, -0x70(r11)
    entry _savefpr_19
    stfd f19, -0x68(r11)
    entry _savefpr_20
    stfd f20, -0x60(r11)
    entry _savefpr_21
    stfd f21, -0x58(r11)
    entry _savefpr_22
    stfd f22, -0x50(r11)
    entry _savefpr_23
    stfd f23, -0x48(r11)
    entry _savefpr_24
    stfd f24, -0x40(r11)
}
asm void _savefpr_25(void) {
    nofralloc
    stfd f25, -0x38(r11)
}
asm void _savefpr_26(void) {
    nofralloc
    stfd f26, -0x30(r11)
}
asm void _savefpr_27(void) {
    nofralloc
    stfd f27, -0x28(r11)
}
asm void _savefpr_28(void) {
    nofralloc
    stfd f28, -0x20(r11)
}
asm void _savefpr_29(void) {
    nofralloc
    stfd f29, -0x18(r11)
    entry _savefpr_30
    stfd f30, -0x10(r11)
    entry _savefpr_31
    stfd f31, -0x8(r11)
    blr
}

asm void _restfpr_14(void) {
    nofralloc
    lfd f14, -0x90(r11)
    entry _restfpr_15
    lfd f15, -0x88(r11)
    entry _restfpr_16
    lfd f16, -0x80(r11)
    entry _restfpr_17
    lfd f17, -0x78(r11)
    entry _restfpr_18
    lfd f18, -0x70(r11)
    entry _restfpr_19
    lfd f19, -0x68(r11)
    entry _restfpr_20
    lfd f20, -0x60(r11)
    entry _restfpr_21
    lfd f21, -0x58(r11)
    entry _restfpr_22
    lfd f22, -0x50(r11)
    entry _restfpr_23
    lfd f23, -0x48(r11)
    entry _restfpr_24
    lfd f24, -0x40(r11)
}
asm void _restfpr_25(void) {
    nofralloc
    lfd f25, -0x38(r11)
}
asm void _restfpr_26(void) {
    nofralloc
    lfd f26, -0x30(r11)
}
asm void _restfpr_27(void) {
    nofralloc
    lfd f27, -0x28(r11)
}
asm void _restfpr_28(void) {
    nofralloc
    lfd f28, -0x20(r11)
}
asm void _restfpr_29(void) {
    nofralloc
    lfd f29, -0x18(r11)
    entry _restfpr_30
    lfd f30, -0x10(r11)
    entry _restfpr_31
    lfd f31, -0x8(r11)
    blr
}

asm void _savegpr_14(void) {
    nofralloc
    stw r14, -0x48(r11)
    entry _savegpr_15
    stw r15, -0x44(r11)
    entry _savegpr_16
    stw r16, -0x40(r11)
    entry _savegpr_17
    stw r17, -0x3c(r11)
}
asm void _savegpr_18(void) {
    nofralloc
    stw r18, -0x38(r11)
}
asm void _savegpr_19(void) {
    nofralloc
    stw r19, -0x34(r11)
    entry _savegpr_20
    stw r20, -0x30(r11)
}
asm void _savegpr_21(void) {
    nofralloc
    stw r21, -0x2c(r11)
}
asm void _savegpr_22(void) {
    nofralloc
    stw r22, -0x28(r11)
}
asm void _savegpr_23(void) {
    nofralloc
    stw r23, -0x24(r11)
}
asm void _savegpr_24(void) {
    nofralloc
    stw r24, -0x20(r11)
}
asm void _savegpr_25(void) {
    nofralloc
    stw r25, -0x1c(r11)
}
asm void _savegpr_26(void) {
    nofralloc
    stw r26, -0x18(r11)
}
asm void _savegpr_27(void) {
    nofralloc
    stw r27, -0x14(r11)
    entry _savegpr_28
    stw r28, -0x10(r11)
    entry _savegpr_29
    stw r29, -0xc(r11)
    entry _savegpr_30
    stw r30, -0x8(r11)
    entry _savegpr_31
    stw r31, -0x4(r11)
    blr
}

asm void _restgpr_14(void) {
    nofralloc
    lwz r14, -0x48(r11)
    entry _restgpr_15
    lwz r15, -0x44(r11)
    entry _restgpr_16
    lwz r16, -0x40(r11)
    entry _restgpr_17
    lwz r17, -0x3c(r11)
}
asm void _restgpr_18(void) {
    nofralloc
    lwz r18, -0x38(r11)
}
asm void _restgpr_19(void) {
    nofralloc
    lwz r19, -0x34(r11)
    entry _restgpr_20
    lwz r20, -0x30(r11)
}
asm void _restgpr_21(void) {
    nofralloc
    lwz r21, -0x2c(r11)
}
asm void _restgpr_22(void) {
    nofralloc
    lwz r22, -0x28(r11)
}
asm void _restgpr_23(void) {
    nofralloc
    lwz r23, -0x24(r11)
}
asm void _restgpr_24(void) {
    nofralloc
    lwz r24, -0x20(r11)
}
asm void _restgpr_25(void) {
    nofralloc
    lwz r25, -0x1c(r11)
}
asm void _restgpr_26(void) {
    nofralloc
    lwz r26, -0x18(r11)
}
asm void _restgpr_27(void) {
    nofralloc
    lwz r27, -0x14(r11)
    entry _restgpr_28
    lwz r28, -0x10(r11)
    entry _restgpr_29
    lwz r29, -0xc(r11)
    entry _restgpr_30
    lwz r30, -0x8(r11)
    entry _restgpr_31
    lwz r31, -0x4(r11)
    blr
}

/* a / b: the quotient grows from the right into the register pair that a leaves on the left */
asm u64 __div2u(u64 a, u64 b) {
    nofralloc
    cmpwi r3, 0
    cntlzw r0, r3
    cntlzw r9, r4
    bne aCounted
    addi r0, r9, 0x20
aCounted:
    cmpwi r5, 0
    cntlzw r9, r5
    cntlzw r10, r6
    bne bCounted
    addi r9, r10, 0x20
bCounted:
    cmpw r0, r9
    subfic r10, r0, 0x40
    bgt zero
    addi r9, r9, 1
    subfic r9, r9, 0x40
    add r0, r0, r9
    subf r9, r9, r10
    mtctr r9
    cmpwi r9, 0x20
    addi r7, r9, -0x20
    blt under32
    srw r8, r3, r7
    li r7, 0
    b restSet
under32:
    srw r8, r4, r9
    subfic r7, r9, 0x20
    slw r7, r3, r7
    or r8, r8, r7
    srw r7, r3, r9
restSet:
    cmpwi r0, 0x20
    addic r9, r0, -0x20
    blt under32Left
    slw r3, r4, r9
    li r4, 0
    b quotientSet
under32Left:
    slw r3, r3, r0
    subfic r9, r0, 0x20
    srw r9, r4, r9
    or r3, r3, r9
    slw r4, r4, r0
quotientSet:
    li r10, -1
    addic r7, r7, 0
nextBit:
    adde r4, r4, r4
    adde r3, r3, r3
    adde r8, r8, r8
    adde r7, r7, r7
    subfc r0, r6, r8
    subfe. r9, r5, r7
    blt keepRest
    mr r8, r0
    mr r7, r9
    addic r0, r10, 1
keepRest:
    bdnz nextBit
    adde r4, r4, r4
    adde r3, r3, r3
    blr
zero:
    li r4, 0
    li r3, 0
    blr
}

asm s64 __div2i(s64 a, s64 b) {
    nofralloc
    stwu r1, -0x10(r1)
    rlwinm. r9, r3, 0, 0, 0
    beq aPositive
    subfic r4, r4, 0
    subfze r3, r3
aPositive:
    stw r9, 8(r1)
    rlwinm. r10, r5, 0, 0, 0
    beq bPositive
    subfic r6, r6, 0
    subfze r5, r5
bPositive:
    stw r10, 0xc(r1)
    cmpwi r3, 0
    cntlzw r0, r3
    cntlzw r9, r4
    bne aCounted
    addi r0, r9, 0x20
aCounted:
    cmpwi r5, 0
    cntlzw r9, r5
    cntlzw r10, r6
    bne bCounted
    addi r9, r10, 0x20
bCounted:
    cmpw r0, r9
    subfic r10, r0, 0x40
    bgt zero
    addi r9, r9, 1
    subfic r9, r9, 0x40
    add r0, r0, r9
    subf r9, r9, r10
    mtctr r9
    cmpwi r9, 0x20
    addi r7, r9, -0x20
    blt under32
    srw r8, r3, r7
    li r7, 0
    b restSet
under32:
    srw r8, r4, r9
    subfic r7, r9, 0x20
    slw r7, r3, r7
    or r8, r8, r7
    srw r7, r3, r9
restSet:
    cmpwi r0, 0x20
    addic r9, r0, -0x20
    blt under32Left
    slw r3, r4, r9
    li r4, 0
    b quotientSet
under32Left:
    slw r3, r3, r0
    subfic r9, r0, 0x20
    srw r9, r4, r9
    or r3, r3, r9
    slw r4, r4, r0
quotientSet:
    li r10, -1
    addic r7, r7, 0
nextBit:
    adde r4, r4, r4
    adde r3, r3, r3
    adde r8, r8, r8
    adde r7, r7, r7
    subfc r0, r6, r8
    subfe. r9, r5, r7
    blt keepRest
    mr r8, r0
    mr r7, r9
    addic r0, r10, 1
keepRest:
    bdnz nextBit
    adde r4, r4, r4
    adde r3, r3, r3
    lwz r9, 8(r1)
    lwz r10, 0xc(r1)
    xor. r7, r9, r10
    beq done
    cmpwi r9, 0
    subfic r4, r4, 0
    subfze r3, r3
    b done
zero:
    li r4, 0
    li r3, 0
done:
    addi r1, r1, 0x10
    blr
}

asm u64 __mod2u(u64 a, u64 b) {
    nofralloc
    cmpwi r3, 0
    cntlzw r0, r3
    cntlzw r9, r4
    bne aCounted
    addi r0, r9, 0x20
aCounted:
    cmpwi r5, 0
    cntlzw r9, r5
    cntlzw r10, r6
    bne bCounted
    addi r9, r10, 0x20
bCounted:
    cmpw r0, r9
    subfic r10, r0, 0x40
    bgtlr
    addi r9, r9, 1
    subfic r9, r9, 0x40
    add r0, r0, r9
    subf r9, r9, r10
    mtctr r9
    cmpwi r9, 0x20
    addi r7, r9, -0x20
    blt under32
    srw r8, r3, r7
    li r7, 0
    b restSet
under32:
    srw r8, r4, r9
    subfic r7, r9, 0x20
    slw r7, r3, r7
    or r8, r8, r7
    srw r7, r3, r9
restSet:
    cmpwi r0, 0x20
    addic r9, r0, -0x20
    blt under32Left
    slw r3, r4, r9
    li r4, 0
    b quotientSet
under32Left:
    slw r3, r3, r0
    subfic r9, r0, 0x20
    srw r9, r4, r9
    or r3, r3, r9
    slw r4, r4, r0
quotientSet:
    li r10, -1
    addic r7, r7, 0
nextBit:
    adde r4, r4, r4
    adde r3, r3, r3
    adde r8, r8, r8
    adde r7, r7, r7
    subfc r0, r6, r8
    subfe. r9, r5, r7
    blt keepRest
    mr r8, r0
    mr r7, r9
    addic r0, r10, 1
keepRest:
    bdnz nextBit
    mr r4, r8
    mr r3, r7
    blr
}

/* The end of the one above when it finds the rest at once: its branch goes to the blr directly, and nobody comes here. */
asm void fn_8000E07C(void) {
    nofralloc
    blr
}

asm s64 __mod2i(s64 a, s64 b) {
    nofralloc
    cmpwi cr7, r3, 0
    bge cr7, aPositive
    subfic r4, r4, 0
    subfze r3, r3
aPositive:
    cmpwi r5, 0
    bge bPositive
    subfic r6, r6, 0
    subfze r5, r5
bPositive:
    cmpwi r3, 0
    cntlzw r0, r3
    cntlzw r9, r4
    bne aCounted
    addi r0, r9, 0x20
aCounted:
    cmpwi r5, 0
    cntlzw r9, r5
    cntlzw r10, r6
    bne bCounted
    addi r9, r10, 0x20
bCounted:
    cmpw r0, r9
    subfic r10, r0, 0x40
    bgt small
    addi r9, r9, 1
    subfic r9, r9, 0x40
    add r0, r0, r9
    subf r9, r9, r10
    mtctr r9
    cmpwi r9, 0x20
    addi r7, r9, -0x20
    blt under32
    srw r8, r3, r7
    li r7, 0
    b restSet
under32:
    srw r8, r4, r9
    subfic r7, r9, 0x20
    slw r7, r3, r7
    or r8, r8, r7
    srw r7, r3, r9
restSet:
    cmpwi r0, 0x20
    addic r9, r0, -0x20
    blt under32Left
    slw r3, r4, r9
    li r4, 0
    b quotientSet
under32Left:
    slw r3, r3, r0
    subfic r9, r0, 0x20
    srw r9, r4, r9
    or r3, r3, r9
    slw r4, r4, r0
quotientSet:
    li r10, -1
    addic r7, r7, 0
nextBit:
    adde r4, r4, r4
    adde r3, r3, r3
    adde r8, r8, r8
    adde r7, r7, r7
    subfc r0, r6, r8
    subfe. r9, r5, r7
    blt keepRest
    mr r8, r0
    mr r7, r9
    addic r0, r10, 1
keepRest:
    bdnz nextBit
    mr r4, r8
    mr r3, r7
small:
    bgelr cr7
    subfic r4, r4, 0
    subfze r3, r3
    blr
}

asm u64 __shl2i(u64 x, s32 by) {
    nofralloc
    subfic r8, r5, 0x20
    addic r9, r5, -0x20
    slw r3, r3, r5
    srw r10, r4, r8
    or r3, r3, r10
    slw r10, r4, r9
    or r3, r3, r10
    slw r4, r4, r5
    blr
}

asm u64 __shr2u(u64 x, s32 by) {
    nofralloc
    subfic r8, r5, 0x20
    addic r9, r5, -0x20
    srw r4, r4, r5
    slw r10, r3, r8
    or r4, r4, r10
    srw r10, r3, r9
    or r4, r4, r10
    srw r3, r3, r5
    blr
}

asm s64 __shr2i(s64 x, s32 by) {
    nofralloc
    subfic r8, r5, 0x20
    addic. r9, r5, -0x20
    srw r4, r4, r5
    slw r10, r3, r8
    or r4, r4, r10
    sraw r10, r3, r9
    ble lowDone
    or r4, r4, r10
lowDone:
    sraw r3, r3, r5
    blr
}

asm f32 __cvt_sll_flt(s64 x) {
    nofralloc
    stwu r1, -0x10(r1)
    rlwinm. r5, r3, 0, 0, 0
    beq positive
    subfic r4, r4, 0
    subfze r3, r3
positive:
    or. r7, r3, r4
    li r6, 0
    beq done
    cntlzw r7, r3
    cntlzw r8, r4
    rlwinm r9, r7, 0x1a, 0, 4
    srawi r9, r9, 0x1f
    and r9, r9, r8
    add r7, r7, r9
    subfic r8, r7, 0x20
    addic r9, r7, -0x20
    slw r3, r3, r7
    srw r10, r4, r8
    or r3, r3, r10
    slw r10, r4, r9
    or r3, r3, r10
    slw r4, r4, r7
    subf r6, r7, r6
    clrlwi r7, r4, 0x15
    cmpwi r7, 0x400
    addi r6, r6, 0x43e
    blt rounded
    bgt roundUp
    rlwinm. r7, r4, 0, 0x14, 0x14
    beq rounded
roundUp:
    addic r4, r4, 0x800
    addze r3, r3
    addze r6, r6
rounded:
    rotlwi r4, r4, 0x15
    rlwimi r4, r3, 0x15, 0, 0xa
    rlwinm r3, r3, 0x15, 0xc, 0x1f
    slwi r6, r6, 0x14
    or r3, r6, r3
    or r3, r5, r3
done:
    stw r3, 8(r1)
    stw r4, 0xc(r1)
    lfd f1, 8(r1)
    frsp f1, f1
    addi r1, r1, 0x10
    blr
}

asm s64 __cvt_dbl_usll(f64 x) {
    nofralloc
    stwu r1, -0x10(r1)
    stfd f1, 8(r1)
    lwz r3, 8(r1)
    lwz r4, 0xc(r1)
    rlwinm r5, r3, 0xc, 0x15, 0x1f
    cmplwi r5, 0x3ff
    bge atLeastOne
    li r3, 0
    li r4, 0
    b done
atLeastOne:
    mr r6, r3
    clrlwi r3, r3, 0xc
    oris r3, r3, 0x10
    addi r5, r5, -0x433
    cmpwi r5, 0
    bge left
    neg r5, r5
    subfic r8, r5, 0x20
    addic r9, r5, -0x20
    srw r4, r4, r5
    slw r10, r3, r8
    or r4, r4, r10
    srw r10, r3, r9
    or r4, r4, r10
    srw r3, r3, r5
    b sign
left:
    cmpwi r5, 0xa
    ble+ fits
    rlwinm. r6, r6, 0, 0, 0
    beq tooBig
    lis r3, 0x8000
    li r4, 0
    b done
tooBig:
    lis r3, 0x7fff
    ori r3, r3, 0xffff
    li r4, -1
    b done
fits:
    subfic r8, r5, 0x20
    addic r9, r5, -0x20
    slw r3, r3, r5
    srw r10, r4, r8
    or r3, r3, r10
    slw r10, r4, r9
    or r3, r3, r10
    slw r4, r4, r5
sign:
    rlwinm. r6, r6, 0, 0, 0
    beq done
    subfic r4, r4, 0
    subfze r3, r3
done:
    addi r1, r1, 0x10
    blr
}

#else

u32 __cvt_fp2unsigned(f64 x) {
    if (x < gUnsignedLimits[0]) return 0;
    if (!(x < gUnsignedLimits[1])) return 0xFFFFFFFF;           /* also what is no number */
    if (x < gUnsignedLimits[2]) return (s32)x;
    return (s32)(x - gUnsignedLimits[2]) + 0x80000000;
}

/* Shifts as the processor does them: 32 to 63 leave nothing. */
static inline u32 Left(u32 x, u32 by) { return by & 0x20 ? 0 : x << (by & 0x1F); }
static inline u32 Right(u32 x, u32 by) { return by & 0x20 ? 0 : x >> (by & 0x1F); }
static inline s32 RightSigned(s32 x, u32 by) { return x >> (by & 0x20 ? 0x1F : by & 0x1F); }
static inline u64 Pair(u32 high, u32 low) { return (u64)high << 32 | low; }

static inline s32 LeadingZeros(u64 x) {
    s32 count = 0;
    while (count < 64 && !(x >> 63)) {
        x <<= 1;
        count++;
    }
    return count;
}

/* a / b, and what is left. For b = 0 the quotient is ones and the rest all of a. */
static inline u64 Divide(u64 a, u64 b, u64* rest) {
    s32 bits = LeadingZeros(b) - LeadingZeros(a) + 1;
    s32 i;
    u64 left, quotient;
    u32 bit = 0;
    *rest = a;
    if (bits <= 0) return 0;

    left = bits < 64 ? a >> bits : 0;
    quotient = bits <= 64 ? a << (64 - bits) : 0;
    for (i = 0; i < bits; i++) {
        left = left << 1 | quotient >> 63;
        quotient = quotient << 1 | bit;
        bit = left >= b;
        if (bit) left -= b;
    }
    *rest = left;
    return quotient << 1 | bit;
}

u64 __div2u(u64 a, u64 b) {
    u64 rest;
    return Divide(a, b, &rest);
}

s64 __div2i(s64 a, s64 b) {
    u64 rest;
    u64 quotient = Divide(a < 0 ? -(u64)a : a, b < 0 ? -(u64)b : b, &rest);
    return (a < 0) != (b < 0) ? -quotient : quotient;
}

u64 __mod2u(u64 a, u64 b) {
    u64 rest;
    Divide(a, b, &rest);
    return rest;
}

void fn_8000E07C(void) {}

s64 __mod2i(s64 a, s64 b) {
    u64 rest;
    Divide(a < 0 ? -(u64)a : a, b < 0 ? -(u64)b : b, &rest);
    return a < 0 ? -rest : rest;
}

u64 __shl2i(u64 x, s32 by) {
    u32 high = x >> 32;
    u32 low = x;
    return Pair(Left(high, by) | Right(low, 32 - by) | Left(low, by - 32), Left(low, by));
}

u64 __shr2u(u64 x, s32 by) {
    u32 high = x >> 32;
    u32 low = x;
    return Pair(Right(high, by), Right(low, by) | Left(high, 32 - by) | Right(high, by - 32));
}

s64 __shr2i(s64 x, s32 by) {
    s32 high = x >> 32;
    u32 low = Right(x, by) | Left(high, 32 - by);
    if (by > 32) low |= RightSigned(high, by - 32);
    return Pair(RightSigned(high, by), low);
}

typedef union DoubleOrBits {
    f64 mValue;
    u64 mBits;
} DoubleOrBits;

/* To a double by hand, half to even, and from there to a float. */
f32 __cvt_sll_flt(s64 x) {
    DoubleOrBits result;
    u64 number;
    u32 exponent, lost;
    s32 zeros;
    result.mBits = 0;
    if (x != 0) {
        number = x < 0 ? -(u64)x : x;
        zeros = LeadingZeros(number);
        exponent = 0x3FF + 63 - zeros;
        number <<= zeros;
        lost = number & 0x7FF;
        if (lost > 0x400 || (lost == 0x400 && (number & 0x800))) {
            number += 0x800;
            if (number < 0x800) exponent++;
        }
        result.mBits = ((u64)x & 1ULL << 63) | (u64)exponent << 52 | (number >> 11 & 0xFFFFFFFFFFFFFULL);
    }
    return result.mValue;
}

s64 __cvt_dbl_usll(f64 x) {
    DoubleOrBits number;
    u64 result;
    u32 exponent;
    s32 negative, by;
    number.mValue = x;
    negative = number.mBits >> 63;
    exponent = number.mBits >> 52 & 0x7FF;
    if (exponent < 0x3FF) return 0;

    by = exponent - (0x3FF + 52);
    result = (number.mBits & 0xFFFFFFFFFFFFFULL) | 1ULL << 52;
    if (by > 10) return negative ? 1ULL << 63 : ~0ULL >> 1;
    if (by < 0) {
        result >>= -by;
    } else {
        result <<= by;
    }
    return negative ? -result : result;
}

#endif
