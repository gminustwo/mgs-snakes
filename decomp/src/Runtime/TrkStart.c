#include "Runtime/Trk.h"
#include "Runtime/TrkVectors.h"

/* How the program's start hands over to the debugger, and the debugger's vectors. */

extern u8 gTrkStackTop[];                       /* the top of the debugger's stack */

enum { kLockedCache = 0xE0000000, kLockedCacheSize = 0x4000 };

/* where the processor's vectors lie */
static const u32 sVectors[15] = { 0x100, 0x200, 0x300, 0x400, 0x500, 0x600, 0x700, 0x800, 0x900, 0xC00, 0xD00, 0xF00, 0x1300, 0x1400, 0x1700 };

static u32 sLockedCache;

/* Assembly in the game, and no C for it: the test runs know nothing of these two. */
#ifdef __MWERKS__

asm void TrkStart(s32 argc, char** argv, s32 hardware) {
    nofralloc
    addi r1, r1, -4
    stw r3, 0(r1)
    lis r3, gTrkRegisters@h
    ori r3, r3, gTrkRegisters@l
    stmw r0, TrkRegisters.mGpr[0](r3)
    lwz r4, 0(r1)
    addi r1, r1, 4
    stw r1, TrkRegisters.mGpr[1](r3)
    stw r4, TrkRegisters.mGpr[3](r3)
    mflr r4
    stw r4, TrkRegisters.mLr(r3)
    stw r4, TrkRegisters.mPc(r3)
    mfcr r4
    stw r4, TrkRegisters.mCr(r3)
    mfmsr r4
    ori r3, r4, 0x8000
    xori r3, r3, 0x8000
    mtmsr r3
    mtspr SRR1, r4
    bl TrkSaveSpecial
    lis r3, gTrkRegisters@h
    ori r3, r3, gTrkRegisters@l
    lmw r0, TrkRegisters.mGpr[0](r3)
    li r0, 0
    mtspr IABR, r0
    mtspr DABR, r0
    lis r1, gTrkStackTop@h
    ori r1, r1, gTrkStackTop@l
    mr r3, r5
    bl TrkChooseCable
    cmpwi r3, 1
    bne start
    lwz r4, TrkRegisters.mLr(r3)
    mtlr r4
    lmw r0, TrkRegisters.mGpr[0](r3)
    blr
start:
    b TrkMain
    blr
}

asm void TrkStartNetwork(s32 argc, char** argv) {
    nofralloc
    addi r1, r1, -4
    stw r3, 0(r1)
    lis r3, gTrkRegisters@h
    ori r3, r3, gTrkRegisters@l
    stmw r0, TrkRegisters.mGpr[0](r3)
    lwz r4, 0(r1)
    addi r1, r1, 4
    stw r1, TrkRegisters.mGpr[1](r3)
    stw r4, TrkRegisters.mGpr[3](r3)
    mflr r4
    stw r4, TrkRegisters.mLr(r3)
    stw r4, TrkRegisters.mPc(r3)
    mfcr r4
    stw r4, TrkRegisters.mCr(r3)
    mfmsr r4
    ori r3, r4, 0x8000
    mtmsr r3
    mtspr SRR1, r4
    bl TrkSaveSpecial
    lis r3, gTrkRegisters@h
    ori r3, r3, gTrkRegisters@l
    lmw r0, TrkRegisters.mGpr[0](r3)
    li r0, 0
    mtspr IABR, r0
    mtspr DABR, r0
    lis r1, gTrkStackTop@h
    ori r1, r1, gTrkStackTop@l
    li r3, kTrkHardwareNetwork
    bl TrkChooseCable
    cmpwi r3, 1
    bne start
    lwz r4, TrkRegisters.mLr(r3)
    mtlr r4
    lmw r0, TrkRegisters.mGpr[0](r3)
    blr
start:
    b TrkMain
    blr
}

#endif

void TrkEnableInterrupts(void) {
    TrkEnableCable();
}

u32 TrkAddress(u32 address) {
    if (address >= sLockedCache && address < sLockedCache + kLockedCacheSize && (gTrkRegisters.mDbat[6] & 3)) return address;
    if (address >= 0x7E000000 && address <= 0x80000000) return address;
    return (address & 0x3FFFFFFF) | 0x80000000;
}

static inline void InstallVector(u32 offset) {
    void* to = (void*)TrkAddress(offset);
    fn_80003130(to, (const u8*)fn_80003154 + offset, 0x100);
    TrkFlushCache((u32)to, 0x100);
}

void TrkInstallVectors(void) {
    s32 i;
    u32 wanted = *(u32*)TrkAddress(0x44);
    for (i = 0; i <= 14; i++) {
        if ((wanted & (1 << i)) && i != 4) InstallVector(sVectors[i]);
    }
}

s32 TrkInitTarget(void) {
    gTrkState.mStopped = 1;
    gTrkState.mMsr = TrkGetMsr();
    sLockedCache = kLockedCache;
    return 0;
}
