#include "Runtime/Trk.h"

/* The C library's console: files 0 and 1 of the computer that debugs, as long as it wants them. */

static inline s32 Access(u8 call, u32 file, u8* data, u32* count) {
    u32 size;
    u8 result;
    if (!TrkGetConsoleOn()) return 1;
    if (!TrkIsConnected()) return 1;
    size = *count;
    result = TrkCallFile(call, file, &size, data);
    *count = size;
    switch (result) {
    case 0:
        return 0;
    case 2:
        return 2;
    case 1:
        break;
    }
    return 1;
}

s32 TrkConsoleRead(u32 handle, u8* data, u32* count, void (*idle)(void)) {
    return Access(kTrkReadFile, 0, data, count);
}

s32 TrkConsoleWrite(u32 handle, u8* data, u32* count, void (*idle)(void)) {
    return Access(kTrkWriteFile, 1, data, count);
}

s32 TrkConsoleClose(u32 handle) {
    if (!TrkIsConnected()) return 1;
    switch (TrkCallClose(kTrkCloseFile, handle)) {
    case 0:
        return 0;
    case 2:
        return 2;
    case 1:
        break;
    }
    return 1;
}
