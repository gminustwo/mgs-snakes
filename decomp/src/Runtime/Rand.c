#include "Runtime/String.h"

static u32 sSeed = 1;

s32 rand(void) {
    sSeed = sSeed * 1103515245 + 12345;
    return sSeed >> 16 & 0x7FFF;
}

void srand(u32 seed) { sSeed = seed; }
