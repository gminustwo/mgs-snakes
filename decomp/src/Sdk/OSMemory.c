#include "Sdk/Hardware.h"
#include "Sdk/OS.h"
#include "Sdk/PPCArch.h"

/* How much memory the program sees, and what happens when it reaches past that. */

#ifdef __MWERKS__
u32 gPhysicalMemory : 0x80000028;               /* what the console has */
u32 gMemoryUsed : 0x800000F0;               /* what the program may see: a development console can act like a smaller one */
#else
#define gPhysicalMemory (*(u32*)0x80000028)
#define gMemoryUsed (*(u32*)0x800000F0)
#endif

enum { kErrorProtection = 15 };

static s32 MemoryReset(s32 last) {
    if (last) {
        gMiRegs[8] = 0xFF;
        OSMaskInterrupts(0xF0000000);
    }
    return 1;
}

static OSResetFunction sMemoryReset = {MemoryReset, 0x7F};

static void MemoryInterrupt(s16 interrupt, OSContext* context) {
    u32 cause = gMiRegs[15];
    u32 place = (gMiRegs[18] & 0x3FF) << 16 | gMiRegs[17];

    gMiRegs[16] = 0;
    if (gErrorHandlers[kErrorProtection] != NULL) {
        gErrorHandlers[kErrorProtection](kErrorProtection, context, cause, place);
    } else {
        OSUnhandledException(kErrorProtection, context, cause, place);
    }
}

/* Where addresses lead, for 24 and for 48 MB: 0x80000000 on. These run with the translation off and turn it on again. */
#ifdef __MWERKS__
static asm void Config24MB(void) {
    nofralloc
    li r7, 0
    lis r4, 0x00000002@h
    addi r4, r4, 0x00000002@l
    lis r3, 0x800001FF@h
    addi r3, r3, 0x800001FF@l
    lis r6, 0x01000002@h
    addi r6, r6, 0x01000002@l
    lis r5, 0x810000FF@h
    addi r5, r5, 0x810000FF@l
    isync
    mtspr DBAT0U, r7
    mtspr DBAT0L, r4
    mtspr DBAT0U, r3
    isync
    mtspr IBAT0U, r7
    mtspr IBAT0L, r4
    mtspr IBAT0U, r3
    isync
    mtspr DBAT2U, r7
    mtspr DBAT2L, r6
    mtspr DBAT2U, r5
    isync
    mtspr IBAT2U, r7
    mtspr IBAT2L, r6
    mtspr IBAT2U, r5
    isync
    mfmsr r3
    ori r3, r3, 0x30
    mtspr SRR1, r3
    mflr r3
    mtspr SRR0, r3
    rfi
}

static asm void Config48MB(void) {
    nofralloc
    li r7, 0
    lis r4, 0x00000002@h
    addi r4, r4, 0x00000002@l
    lis r3, 0x800003FF@h
    addi r3, r3, 0x800003FF@l
    lis r6, 0x02000002@h
    addi r6, r6, 0x02000002@l
    lis r5, 0x820001FF@h
    addi r5, r5, 0x820001FF@l
    isync
    mtspr DBAT0U, r7
    mtspr DBAT0L, r4
    mtspr DBAT0U, r3
    isync
    mtspr IBAT0U, r7
    mtspr IBAT0L, r4
    mtspr IBAT0U, r3
    isync
    mtspr DBAT2U, r7
    mtspr DBAT2L, r6
    mtspr DBAT2U, r5
    isync
    mtspr IBAT2U, r7
    mtspr IBAT2L, r6
    mtspr IBAT2U, r5
    isync
    mfmsr r3
    ori r3, r3, 0x30
    mtspr SRR1, r3
    mflr r3
    mtspr SRR0, r3
    rfi
}

static asm void RealMode(register u32 function) {
    nofralloc
    clrlwi function, function, 2
    mtspr SRR0, function
    mfmsr r3
    rlwinm r3, r3, 0, 28, 25
    mtspr SRR1, r3
    rfi
}
#else
/* Stand-ins: a program cannot change these registers under the test's feet. */
static void Config24MB(void) {}
static void Config48MB(void) {}
static void RealMode(u32 function) { ((void (*)(void))function)(); }
#endif

void OSInitMemory(void) {
    u32 used = gMemoryUsed;
    s32 enabled = OSDisableInterrupts();

    gMiRegs[16] = 0;
    gMiRegs[8] = 0xFF;
    OSMaskInterrupts(0xF0000000);
    OSSetInterruptHandler(0, MemoryInterrupt);
    OSSetInterruptHandler(1, MemoryInterrupt);
    OSSetInterruptHandler(2, MemoryInterrupt);
    OSSetInterruptHandler(3, MemoryInterrupt);
    OSSetInterruptHandler(4, MemoryInterrupt);
    OSRegisterResetFunction(&sMemoryReset);
    if (gMemoryUsed < gPhysicalMemory && gMemoryUsed == 0x1800000) {
        DCInvalidateRange((void*)0x81800000, 0x1800000);
        gMiRegs[20] = 2;
    }
    if (used <= 0x1800000) {
        RealMode((u32)Config24MB);
    } else if (used <= 0x3000000) {
        RealMode((u32)Config48MB);
    }
    OSUnmaskInterrupts(0x08000000);
    OSRestoreInterrupts(enabled);
}
