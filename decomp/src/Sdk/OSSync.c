#include "Sdk/OS.h"
#include "Sdk/PPCArch.h"
#include "Runtime/String.h"

/* The handler of `sc`, which waits until every write has reached the memory. It is copied to where the processor looks for it. */
#ifdef __MWERKS__
static asm void SystemCallVector(void) {
    nofralloc
    mfspr r9, HID0
    ori r10, r9, 8
    mtspr HID0, r10
    isync
    sync
    mtspr HID0, r9
    rfi
}
static asm void SystemCallVectorEnd(void) {
    nofralloc
    nop
}
#else
static inline void __sync(void) { __builtin_ppc_sync(); }
static void SystemCallVector(void) {
    u32 hid0 = __builtin_ppc_mfspr(1008);
    __builtin_ppc_mtspr(1008, hid0 | 8);
    __builtin_ppc_isync();
    __builtin_ppc_sync();
    __builtin_ppc_mtspr(1008, hid0);
}
static void SystemCallVectorEnd(void) {}
#endif

void OSInitSystemCall(void) {
    void* vector = (void*)0x80000C00;

    memcpy(vector, (void*)SystemCallVector, (u32)SystemCallVectorEnd - (u32)SystemCallVector);
    DCFlushRangeNoSync(vector, 0x100);
    __sync();
    ICInvalidateRange(vector, 0x100);
}
