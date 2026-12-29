#include "Sdk/OS.h"

/* The part of main memory that nobody has yet. */

static void* sHi;
static void* sLo = (void*)-1;

void* OSGetArenaHi(void) { return sHi; }
void* OSGetArenaLo(void) { return sLo; }
void OSSetArenaHi(void* hi) { sHi = hi; }
void OSSetArenaLo(void* lo) { sLo = lo; }

/* From its start on. */
void* OSAllocFromArenaLo(u32 size, u32 align) {
    void* at;
    u8* lo;
    at = OSGetArenaLo();
    lo = at = (void*)(((u32)at + align - 1) & ~(align - 1));
    lo += size;
    lo = (u8*)(((u32)lo + align - 1) & ~(align - 1));
    OSSetArenaLo(lo);
    return at;
}
