#include "Runtime/Trk.h"
#include "Sdk/DebuggerPort.h"

/* The cable by DbgStub (Sdk/DebuggerPort.h): the development hardware "AMC DDH". What comes in waits in a ring. */

enum { kRingSize = 0x800 };

static u8 sBytes[kRingSize];
static TrkRing sRing;
static s32 sOpen;

s32 TrkAmcInit(volatile u8** pending, TrkInterruptFn interrupt) {
    TrkLog(1, "CALLING EXI2_Init\n");
    DbgStubInit(pending, interrupt);
    TrkLog(1, "DONE CALLING EXI2_Init\n");
    TrkRingInit(&sRing, sBytes, kRingSize);
    return 0;
}

s32 TrkAmcShutdown(void) {
    return 0;
}

s32 TrkAmcOpen(void) {
    if (sOpen) return kTrkIsOpen;
    sOpen = 1;
    return 0;
}

s32 TrkAmcClose(void) {
    return 0;
}

s32 TrkAmcRead(void* data, u32 size) {
    u8 piece[kRingSize];
    s32 wanted;
    u32 error = 0;
    s32 count;
    if (!sOpen) return kTrkNotOpen;
    TrkLog(1, "Expected packet size : 0x%08x (%ld)\n", size, size);
    wanted = size;
    while (TrkRingUsed(&sRing) < wanted) {
        error = 0;
        count = DbgStubPoll();
        if (count != 0) {
            error = DbgStubRead(piece, count);
            if (error == 0) TrkRingWrite(&sRing, piece, count);
        }
    }
    if (error == 0) {
        TrkRingRead(&sRing, data, wanted);
    } else {
        TrkLog(8, "cc_read : error reading bytes from EXI2 %ld\n", error);
    }
    return error;
}

s32 TrkAmcWrite(const void* data, u32 size) {
    s32 sent;
    s32 left = size;
    const u8* from = data;
    if (!sOpen) {
        TrkLog(8, "cc not initialized\n");
        return kTrkNotOpen;
    }
    TrkLog(8, "cc_write : Output data 0x%08x %ld bytes\n", data, size);
    while (left > 0) {
        TrkLog(1, "cc_write sending %ld bytes\n", left);
        sent = DbgStubWrite(from, left);
        if (sent == 0) break;
        from += sent;
        left -= sent;
    }
    return 0;
}

s32 TrkAmcBeforeRun(void) {
    DbgStubUnreserve();
    return 0;
}

s32 TrkAmcAfterRun(void) {
    DbgStubReserve();
    return 0;
}

s32 TrkAmcPoll(void) {
    u8 piece[kRingSize];
    s32 count = DbgStubPoll();
    if (count <= 0) return 0;
    if (DbgStubRead(piece, count) == 0) {
        TrkRingWrite(&sRing, piece, count);
    } else {
        return kTrkReadFailed;
    }
    return count;
}

s32 TrkAmcEnableInterrupts(void) {
    DbgStubEnableInterrupts();
    return 0;
}
