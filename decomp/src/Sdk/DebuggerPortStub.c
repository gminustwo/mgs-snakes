#include "Sdk/DebuggerPort.h"

/* The driver for the development hardware: empty in the game. */

void DbgStubInit(volatile u8** pending, DbgInterruptFn interrupt) {}

void DbgStubEnableInterrupts(void) {}

s32 DbgStubPoll(void) {
    return 0;
}

s32 DbgStubRead(void* data, u32 size) {
    return 0;
}

s32 DbgStubWrite(const void* data, u32 size) {
    return 0;
}

void DbgStubReserve(void) {}

void DbgStubUnreserve(void) {}

s32 DbgStubIsStub(void) {
    return 1;
}
