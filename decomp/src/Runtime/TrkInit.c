#include "Runtime/Trk.h"

enum { kRate = 57600 };             /* the driver doesn't look at it */

s32 gTrkBigEndian;

static inline s32 FindByteOrder(void) {
    s32 error = 0;
    u8 bytes[4];
    u32 word;
    gTrkBigEndian = 1;
    bytes[0] = 0x12;
    bytes[1] = 0x34;
    bytes[2] = 0x56;
    bytes[3] = 0x78;
    word = *(u32*)bytes;
    if (word == 0x12345678) {
        gTrkBigEndian = 1;
    } else if (word == 0x78563412) {
        gTrkBigEndian = 0;
    } else {
        error = 1;
    }
    return error;
}

s32 TrkInit(void) {
    s32 error = FindByteOrder();
    s32 failed;
    TrkLog(1, "Initialize NUB\n");
    if (error == 0) TrkInitBoard();
    if (error == 0) error = TrkInitEvents();
    if (error == 0) error = TrkInitBuffers();
    if (error == 0) error = TrkInitDispatch();
    TrkMarkHalt();
    if (error == 0) error = TrkInitSerial();
    if (error == 0) error = TrkInitTarget();
    if (error == 0) {
        failed = TrkOpenCable(kRate, 1, 0, &gTrkInputPending);
        TrkSetInputPending(gTrkInputPending);
        if (failed != 0) error = failed;
    }
    return error;
}

s32 TrkTerminate(void) {
    TrkEndSerial();
    return 0;
}

void TrkGreet(void) {
    TrkReportLine("MetroTRK for GAMECUBE v2.0");
}
