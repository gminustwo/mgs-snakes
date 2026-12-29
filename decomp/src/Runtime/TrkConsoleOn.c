#include "Runtime/Trk.h"

static u8 sConsoleOn;

u8 TrkGetConsoleOn(void) {
    return sConsoleOn;
}

void TrkSetConsoleOn(u8 on) {
    sConsoleOn = on;
}
