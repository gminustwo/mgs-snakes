#include "Game/Boot.h"
#include "Runtime/Stdio.h"
#include "Runtime/String.h"
#include "Runtime/Trk.h"
#include "Sdk/OS.h"
#include "Sdk/Start.h"

static u8 sTalksToNetwork;          /* the debugger is reached through the network adapter */

/* A certain set of buttons held on the first controller: starts over. */
static void RestartIfHeld(void) {
    if ((*(u16*)0x800030E4 & 0xEEF) == 0xEEF) OSResetSystem(kResetRestart, 0, 0);
}

static void SetTalksToNetwork(void) {
    sTalksToNetwork = 1;
}

static u8 TalksToNetwork(void) {
    return sTalksToNetwork;
}

#ifdef __MWERKS__

static void InitRegisters(void);
static void InitHardware(void);

/* Low memory: +0x34 the end of what the program may use, +0x44, +0xF4 what the loader leaves behind: at +8 the offset of main's
   arguments, at +0xC which debugger there is (without it at +0x30E8), +0x30E6 a switch for the check of the buttons. */
asm void __start(void) {
    nofralloc
    bl InitRegisters
    bl InitHardware
    li r0, -1
    stwu r1, -8(r1)
    stw r0, 4(r1)
    stw r0, 0(r1)
    bl InitData
    li r0, 0
    lis r6, 0x8000
    addi r6, r6, 0x44
    stw r0, 0(r6)
    lis r6, 0x8000
    addi r6, r6, 0xF4
    lwz r6, 0(r6)
    cmplwi r6, 0
    beq noInfo
    lwz r7, 0xC(r6)
    b choose
noInfo:
    lis r5, 0x8000
    addi r5, r5, 0x34
    lwz r5, 0(r5)
    cmplwi r5, 0
    beq started
    lis r7, 0x8000
    addi r7, r7, 0x30E8
    lwz r7, 0(r7)
choose:
    li r5, 0
    cmplwi r7, 2
    beq debugger
    cmplwi r7, 3
    li r5, 1
    beq debugger
    cmplwi r7, 4
    bne started
    li r5, 2
    bl SetTalksToNetwork
    b started
debugger:
    lis r6, TrkStart@ha
    addi r6, r6, TrkStart@l
    mtlr r6
    blrl
started:
    lis r6, 0x8000
    addi r6, r6, 0xF4
    lwz r5, 0(r6)
    cmplwi r5, 0
    beq+ none
    lwz r6, 8(r5)
    cmplwi r6, 0
    beq+ none
    add r6, r5, r6
    lwz r14, 0(r6)
    cmplwi r14, 0
    beq none
    addi r15, r6, 4
    mtctr r14
next:
    addi r6, r6, 4
    lwz r7, 0(r6)
    add r7, r7, r5
    stw r7, 0(r6)
    bdnz next
    lis r5, 0x8000
    addi r5, r5, 0x34
    rlwinm r7, r15, 0, 0, 26
    stw r7, 0(r5)
    b run
none:
    li r14, 0
    li r15, 0
run:
    bl DBInit
    bl OSInit
    lis r4, 0x8000
    addi r4, r4, 0x30E6
    lhz r3, 0(r4)
    andi. r5, r3, 0x8000
    beq check
    andi. r3, r3, 0x7FFF
    cmplwi r3, 1
    bne noCheck
check:
    bl RestartIfHeld
noCheck:
    bl TalksToNetwork
    cmplwi r3, 1
    bne noNetwork
    bl TrkStartNetwork
noNetwork:
    bl InitUser
    mr r3, r14
    mr r4, r15
    bl BootMain
    b exit
}

static asm void InitRegisters(void) {
    nofralloc
    li r0, 0
    li r3, 0
    li r4, 0
    li r5, 0
    li r6, 0
    li r7, 0
    li r8, 0
    li r9, 0
    li r10, 0
    li r11, 0
    li r12, 0
    li r14, 0
    li r15, 0
    li r16, 0
    li r17, 0
    li r18, 0
    li r19, 0
    li r20, 0
    li r21, 0
    li r22, 0
    li r23, 0
    li r24, 0
    li r25, 0
    li r26, 0
    li r27, 0
    li r28, 0
    li r29, 0
    li r30, 0
    li r31, 0
    lis r1, lbl_8028EB38@h
    ori r1, r1, lbl_8028EB38@l
    lis r2, lbl_802864A0@h
    ori r2, r2, lbl_802864A0@l
    lis r13, lbl_80285DC0@h
    ori r13, r13, lbl_80285DC0@l
    blr
}

#endif

static inline void CopyPart(void* to, const void* from, u32 size) {
    if (size && to != from) {
        memcpy(to, from, size);
        CodeFlush(to, size);
    }
}

static inline void ClearPart(void* data, u32 size) {
    if (size) memset(data, 0, size);
}

void InitData(void) {
    const StartCopy* copy = gStartCopies;
    const StartClear* clear;

    while (1) {
        if (copy->mSize == 0) break;
        CopyPart(copy->mTo, copy->mFrom, copy->mSize);
        copy++;
    }
    clear = gStartClears;
    while (1) {
        if (clear->mSize == 0) break;
        ClearPart(clear->mData, clear->mSize);
        clear++;
    }
}

#ifdef __MWERKS__

static asm void InitHardware(void) {
    nofralloc
    mfmsr r0
    ori r0, r0, 0x2000
    mtmsr r0
    mflr r31
    bl OSInitPairedSingles
    bl OSInitFloats
    bl OSInitCache
    mtlr r31
    blr
}

asm void CodeFlush(register void* code, register u32 size) {
    nofralloc
    lis r5, 0xFFFF
    ori r5, r5, 0xFFF1
    and r5, r5, code
    subf r3, r5, code
    add r4, size, r3
next:
    dcbst 0, r5
    sync
    icbi 0, r5
    addic r5, r5, 8
    addic. r4, r4, -8
    bge next
    isync
    blr
}

#endif
