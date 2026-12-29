#include "Sdk/DVDPriv.h"

/* The last trouble with the disk, as a byte in the console's battery memory: the drive's state times 30 and the error's number. */

enum { kErrors = 18, kErrorRange = 17, kUnknown = 29, kMostStates = 6 };

static u32 sErrors[kErrors] = {0,       0x23A00, 0x62800, 0x30200, 0x31100, 0x52000, 0x52001, 0x52100,  0x52400,
                               0x52401, 0x52402, 0xB5A01, 0x56300, 0x20401, 0x20400, 0x40800, 0x100007, 0};

static u8 NumberOf(u32 error) {
    u32 i;
    for (i = 0; i < kErrors; i++) {
        if (error == sErrors[i]) return i;
    }
    if (error >= 0x100000 && error <= 0x100008) return kErrorRange;
    return kUnknown;
}

static inline u8 Packed(u32 error) {
    u32 state;
    u32 code;
    u8 number;
    if (error == kErrorFromPort) return 255;
    if (error == kErrorTimeout) return 254;
    state = error >> 24;
    code = error & 0xFFFFFF;
    number = NumberOf(code);
    if (state >= kMostStates) state = kMostStates;
    return number + state * 30;
}

void DVDStoreError(u32 error) {
    u8 packed = Packed(error);
    OSLockSramEx()->mDiscError = packed;
    OSUnlockSramEx(1);
}
