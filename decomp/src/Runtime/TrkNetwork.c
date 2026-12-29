#include "Runtime/Trk.h"

/* The cable over the adapter to a network ("BBA"): left out of this program. */

s32 TrkNetInit(volatile u8** pending, TrkInterruptFn interrupt) {
    return -1;
}

s32 TrkNetShutdown(void) {
    return -1;
}

s32 TrkNetOpen(void) {
    return -1;
}

s32 TrkNetClose(void) {
    return -1;
}

s32 TrkNetRead(void* data, u32 size) {
    return 0;
}

s32 TrkNetWrite(const void* data, u32 size) {
    return 0;
}

s32 TrkNetPoll(void) {
    return 0;
}

s32 TrkNetBeforeRun(void) {
    return -1;
}

s32 TrkNetAfterRun(void) {
    return -1;
}
