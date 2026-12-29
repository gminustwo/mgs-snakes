#include "Runtime/Trk.h"

s32 TrkInitDispatch(void) {
    return 0;
}

s32 TrkDispatch(TrkBuffer* buffer) {
    s32 error = kTrkUnknownRequest;
    TrkMessage* message = (TrkMessage*)buffer->mData;
    TrkSeek(buffer, 0);
    TrkLog(1, "Dispatch command 0x%08x\n", message->mKind);
    switch (message->mKind) {
    case kTrkConnect:
        error = TrkOnConnect(buffer);
        break;
    case kTrkDisconnect:
        error = TrkOnDisconnect(buffer);
        break;
    case kTrkReset:
        error = TrkOnReset(buffer);
        break;
    case kTrkOverride:
        error = TrkOnOverride(buffer);
        break;
    case kTrkOnVersions:
        error = TrkOnRequest4(buffer);
        break;
    case kTrkOnSupportMask:
        error = TrkOnRequest5(buffer);
        break;
    case kTrkReadMemory:
        error = TrkOnReadMemory(buffer);
        break;
    case kTrkWriteMemory:
        error = TrkOnWriteMemory(buffer);
        break;
    case kTrkReadRegisters:
        error = TrkOnReadRegisters(buffer);
        break;
    case kTrkWriteRegisters:
        error = TrkOnWriteRegisters(buffer);
        break;
    case kTrkContinue:
        error = TrkOnContinue(buffer);
        break;
    case kTrkStep:
        error = TrkOnStep(buffer);
        break;
    case kTrkStop:
        error = TrkOnStop(buffer);
        break;
    case kTrkSetOption:
        error = TrkOnSetOption(buffer);
        break;
    }
    TrkLog(1, "Dispatch complete err = %ld\n", error);
    return error;
}
