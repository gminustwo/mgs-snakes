#include "Runtime/Trk.h"
#include "Sdk/DebuggerPort.h"

/* The cable by DbgPort (Sdk/DebuggerPort.h): the development hardware "GDEV". What comes in waits in a ring. */

enum { kRingSize = 0x500 };

static u8 sBytes[kRingSize];
static TrkRing sRing;
static s32 sOpen;

s32 TrkGdevInit(volatile u8** pending, TrkInterruptFn interrupt) {
    TrkLog(1, "CALLING EXI2_Init\n");
    DbgPortInit(pending, interrupt);
    TrkLog(1, "DONE CALLING EXI2_Init\n");
    TrkRingInit(&sRing, sBytes, kRingSize);
    return 0;
}

s32 TrkGdevShutdown(void) {
    return 0;
}

s32 TrkGdevOpen(void) {
    if (sOpen) return kTrkIsOpen;
    sOpen = 1;
    return 0;
}

s32 TrkGdevClose(void) {
    return 0;
}

s32 TrkGdevRead(void* data, u32 size) {
    u8 piece[kRingSize];
    u32 wanted;
    u32 whole;
    u32 error = 0;
    if (!sOpen) return kTrkNotOpen;
    TrkLog(1, "Expected packet size : 0x%08x (%ld)\n", size, size);
    whole = size;
    wanted = size;
    while (TrkRingUsed(&sRing) < wanted) {
        error = 0;
        size = DbgPortPoll();
        if (size != 0) {
            error = DbgPortRead(piece, wanted);
            if (error == 0) TrkRingWrite(&sRing, piece, size);
        }
    }
    if (error == 0) {
        TrkRingRead(&sRing, data, whole);
    } else {
        TrkLog(8, "cc_read : error reading bytes from EXI2 %ld\n", error);
    }
    return error;
}

s32 TrkGdevWrite(const void* data, u32 size) {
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
        sent = DbgPortWrite(from, left);
        if (sent == 0) break;
        from += sent;
        left -= sent;
    }
    return 0;
}

s32 TrkGdevBeforeRun(void) {
    DbgPortUnreserve();
    return 0;
}

s32 TrkGdevAfterRun(void) {
    DbgPortReserve();
    return 0;
}

s32 TrkGdevPoll(void) {
    u8 piece[kRingSize];
    s32 count = DbgPortPoll();
    if (count <= 0) return 0;
    if (DbgPortRead(piece, count) == 0) {
        TrkRingWrite(&sRing, piece, count);
    } else {
        return kTrkReadFailed;
    }
    return count;
}

s32 TrkGdevEnableInterrupts(void) {
    DbgPortEnableInterrupts();
    return 0;
}
