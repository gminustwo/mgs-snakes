#include "Runtime/Trk.h"

void TrkDump(const u8* data, s32 count) {
    s32 i;
    for (i = 0; i < count; i++) {
        TrkLog(8, "%02x ", data[i]);
        if (i % 16 == 15) TrkLog(8, "\n");
    }
    TrkLog(8, "\n");
}
