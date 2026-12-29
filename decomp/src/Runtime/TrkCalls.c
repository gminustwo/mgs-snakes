#include "Runtime/Trk.h"

/* Assembly in the game, and no C for it: the trap stops the program, and the debugger finds the arguments in its registers. */
#ifdef __MWERKS__

asm u8 TrkCallFile(u8 call, u32 file, u32* count, u8* data) {
    nofralloc
    twi 31, r0, 0
    blr
}

asm u8 TrkCallOpen(u8 call, const char* name, u8 mode, u32* file) {
    nofralloc
    twi 31, r0, 0
    blr
}

asm u8 TrkCallClose(u8 call, u32 file) {
    nofralloc
    twi 31, r0, 0
    blr
}

asm u8 TrkCallPlace(u8 call, u32 file, u32* place, u8 from) {
    nofralloc
    twi 31, r0, 0
    blr
}

#endif
