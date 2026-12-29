#include "Runtime/Files.h"
#include "Runtime/Trk.h"
#include "Sdk/OS.h"
#include "Sdk/UART.h"

enum { kBaudRate = 57600, kDevelopmentKit = 0x20000000 };

static s32 sConsoleReady;

static inline s32 SetUp(void) {
    s32 trouble = 0;
    if (!sConsoleReady) {
        trouble = InitializeUART(kBaudRate);
        if (!trouble) sConsoleReady = 1;
    }
    return trouble;
}

/* Writes to the serial cable unless this is a development kit, and always to the debugger. */
s32 ConsoleWrite(u32 handle, u8* data, u32* count, void (*idle)(void)) {
    s32 trouble;
    if (!(OSGetConsoleType() & kDevelopmentKit)) {
        trouble = SetUp();
        if (trouble) return 1;
        if (WriteUARTN(data, *count)) {
            *count = 0;
            return 1;
        }
    }
    TrkConsoleWrite(handle, data, count, idle);
    return 0;
}
