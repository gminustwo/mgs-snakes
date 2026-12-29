#include "Runtime/Trk.h"

/* Assembly in the game, and no C for it: the test runs know nothing of this one. */
#ifdef __MWERKS__

asm void TrkFlushCache(register u32 address, register u32 size) {
    nofralloc
    lis r5, 0xFFFF
    ori r5, r5, 0xFFF1              /* eight bytes at a time, though a line has 32 */
    and r5, r5, address
    subf address, r5, address
    add size, size, address
next:
    dcbst r0, r5
    dcbf r0, r5
    sync
    icbi r0, r5
    addic r5, r5, 8
    addic. size, size, -8
    bge next
    isync
    blr
}

#endif
