#include "Runtime/String.h"
#include "Runtime/Trk.h"
#include "Runtime/TrkVectors.h"

/* One function for each request. All answer it, and return 0 or what went wrong with that. */

enum { kSpaceKept = 0x08, kNotSupported = 0x02 };           /* TrkMemoryRequest::mOptions */
enum { kRegisters, kFloats, kSpecial, kPaired };            /* TrkRegisterRequest::mOptions */
enum { kStepCount = 0, kStepRange = 1, kStepOver = 0x10, kStepOverRange = 0x11 };       /* TrkStepRequest::mOptions */
enum { kOptionConsole = 1 };                                /* the same of kTrkSetOption */

enum { kAllRegisters = 37 * 4 + 34 * 8 + 97 * 4 + 32 * 8 };     /* the bytes of a reply with all of them */

static s32 sConnected;

s32 TrkIsConnected(void) {
    return sConnected;
}

void TrkSetConnected(s32 connected) {
    sConnected = connected;
}

static inline void Reply(u8 result) {
    TrkMessage reply;
    memset(&reply, 0, sizeof(reply));
    reply.mKind = kTrkReply;
    reply.mSize = sizeof(reply);
    reply.mResult = result;
    TrkWriteCable(&reply, sizeof(reply));
}

static inline s32 SendReply(TrkBuffer* buffer) {
    s32 error;
    TrkLog(1, "SendACK : Calling MessageSend\n");
    error = TrkSend(buffer);
    TrkLog(1, "MessageSend err : %ld\n", error);
    return error;
}

s32 TrkOnConnect(TrkBuffer* buffer) {
    sConnected = 1;
    Reply(kTrkOk);
    return 0;
}

s32 TrkOnDisconnect(TrkBuffer* buffer) {
    TrkEvent event;
    sConnected = 0;
    Reply(kTrkOk);
    TrkMakeEvent(&event, kTrkQuit);
    TrkPostEvent(&event);
    return 0;
}

s32 TrkOnReset(TrkBuffer* buffer) {
    Reply(kTrkOk);
    fn_80005088();
    return 0;
}

s32 TrkOnOverride(TrkBuffer* buffer) {
    Reply(kTrkOk);
    TrkInstallVectors();
    return 0;
}

s32 TrkOnRequest4(TrkBuffer* buffer) {
    return 0;
}

s32 TrkOnRequest5(TrkBuffer* buffer) {
    return 0;
}

s32 TrkOnReadMemory(TrkBuffer* buffer) {
    u8 data[kTrkMaxData];
    TrkMessage reply;
    s32 error;
    TrkMemoryRequest* request = (TrkMemoryRequest*)buffer->mData;
    u8 result;
    u16 length;
    u8 options;
    u32 count;
    u32 start;
    start = request->mAddress;
    length = request->mLength;
    options = request->mOptions;
    TrkLog(1, "ReadMemory (0x%02x) : 0x%08x 0x%08x 0x%08x\n", request->mKind, start, length, options);
    if (options & kNotSupported) {
        Reply(kTrkReplyUnsupported);
        return 0;
    }
    count = length;
    error = TrkAccessMemory(data, start, &count, options & kSpaceKept ? 0 : 1, 1);
    TrkClear(buffer, 0);
    if (error == 0) {
        memset(&reply, 0, sizeof(reply));
        reply.mResult = error;
        reply.mSize = count + sizeof(reply);
        reply.mKind = kTrkReply;
        TrkAppend(buffer, &reply, sizeof(reply));
        error = TrkAppend(buffer, data, count);
    }
    if (error != 0) {
        switch (error) {
        case kTrkFaulted:
            result = kTrkReplyFaulted;
            break;
        case kTrkBadRange:
            result = kTrkReplyBadRange;
            break;
        case kTrkError704:
            result = kTrkReply21;
            break;
        case kTrkError705:
            result = kTrkReply22;
            break;
        case kTrkError706:
            result = kTrkReply20;
            break;
        default:
            result = kTrkReplyFailed;
            break;
        }
        Reply(result);
        return 0;
    }
    return SendReply(buffer);
}

s32 TrkOnWriteMemory(TrkBuffer* buffer) {
    s32 error;
    u8 result;
    u16 length;
    TrkMessage reply;
    u32 count;
    TrkMemoryRequest* request = (TrkMemoryRequest*)buffer->mData;
    u32 start;
    u8 data[kTrkMaxData];
    u8 options;
    start = request->mAddress;
    length = request->mLength;
    options = request->mOptions;
    TrkLog(1, "WriteMemory (0x%02x) : 0x%08x 0x%08x 0x%08x\n", request->mKind, start, length, options);
    if (options & kNotSupported) {
        Reply(kTrkReplyUnsupported);
        return 0;
    }
    count = length;
    TrkSeek(buffer, sizeof(TrkMessage));
    TrkRead(buffer, data, count);
    error = TrkAccessMemory(data, start, &count, options & kSpaceKept ? 0 : 1, 0);
    TrkClear(buffer, 0);
    if (error == 0) {
        memset(&reply, 0, sizeof(reply));
        reply.mSize = sizeof(reply);
        reply.mKind = kTrkReply;
        reply.mResult = error;
        error = TrkAppend(buffer, &reply, sizeof(reply));
    }
    if (error != 0) {
        switch (error) {
        case kTrkFaulted:
            result = kTrkReplyFaulted;
            break;
        case kTrkBadRange:
            result = kTrkReplyBadRange;
            break;
        case kTrkError704:
            result = kTrkReply21;
            break;
        case kTrkError705:
            result = kTrkReply22;
            break;
        case kTrkError706:
            result = kTrkReply20;
            break;
        default:
            result = kTrkReplyFailed;
            break;
        }
        Reply(result);
        return 0;
    }
    return SendReply(buffer);
}

/* Always sends all registers, whichever are asked for. */
s32 TrkOnReadRegisters(TrkBuffer* buffer) {
    TrkMessage reply;
    u32 size;
    TrkRegisterRequest* request = (TrkRegisterRequest*)buffer->mData;
    s32 error;
    u8 result;
    if (request->mFirst > request->mLast) {
        Reply(kTrkReplyBadRegister);
        return 0;
    }
    reply.mKind = kTrkReply;
    reply.mSize = kAllRegisters + sizeof(reply);
    TrkClear(buffer, 0);
    TrkLog(4, "DoReadRegisters : Buffer length 0x%08x\n", buffer->mLength);
    TrkAppendU8s(buffer, (u8*)&reply, sizeof(reply));
    TrkLog(4, "DoReadRegisters : Buffer length 0x%08x\n", buffer->mLength);
    error = TrkAccessRegisters(0, 36, buffer, &size, 1);
    TrkLog(4, "DoReadRegisters : Error reading  default regs 0x%08x\n", error);
    TrkLog(4, "DoReadRegisters : Buffer length 0x%08x\n", buffer->mLength);
    if (error == 0) error = TrkAccessFloats(0, 33, buffer, &size, 1);
    TrkLog(4, "DoReadRegisters : Error FP regs 0x%08x\n", error);
    TrkLog(4, "DoReadRegisters : Buffer length 0x%08x\n", buffer->mLength);
    if (error == 0) error = TrkAccessSpecial(0, 96, buffer, &size, 1);
    TrkLog(4, "DoReadRegisters : Error extended1 regs 0x%08x\n", error);
    TrkLog(4, "DoReadRegisters : Buffer length 0x%08x\n", buffer->mLength);
    if (error == 0) error = TrkAccessPaired(0, 31, buffer, &size, 1);
    TrkLog(4, "DoReadRegisters : Error extended2 regs 0x%08x\n", error);
    TrkLog(4, "DoReadRegisters : Buffer length 0x%08x\n", buffer->mLength);
    if (error != 0) {
        switch (error) {
        case kTrkUnsupported:
            result = kTrkReplyUnsupported;
            break;
        case kTrkBadRegister:
            result = kTrkReplyBadRegister;
            break;
        case kTrkFaulted:
            result = kTrkReplyFaulted;
            break;
        case kTrkError704:
            result = kTrkReply21;
            break;
        case kTrkError705:
            result = kTrkReply22;
            break;
        case kTrkError706:
            result = kTrkReply20;
            break;
        default:
            result = kTrkReplyFailed;
            break;
        }
        Reply(result);
        return 0;
    }
    return SendReply(buffer);
}

s32 TrkOnWriteRegisters(TrkBuffer* buffer) {
    TrkMessage reply;
    s32 error;
    u32 size;
    u8 result;
    TrkRegisterRequest* request = (TrkRegisterRequest*)buffer->mData;
    u8 options;
    u16 first;
    u16 last;
    options = request->mOptions;
    first = request->mFirst;
    last = request->mLast;
    TrkSeek(buffer, 0);
    if (first > last) {
        Reply(kTrkReplyBadRegister);
        return 0;
    }
    TrkSeek(buffer, sizeof(TrkMessage));
    switch (options) {
    case kRegisters:
        error = TrkAccessRegisters(first, last, buffer, &size, 0);
        break;
    case kFloats:
        error = TrkAccessFloats(first, last, buffer, &size, 0);
        break;
    case kSpecial:
        error = TrkAccessSpecial(first, last, buffer, &size, 0);
        break;
    case kPaired:
        error = TrkAccessPaired(first, last, buffer, &size, 0);
        break;
    default:
        error = kTrkUnsupported;
        break;
    }
    TrkClear(buffer, 0);
    if (error == 0) {
        memset(&reply, 0, sizeof(reply));
        reply.mSize = sizeof(reply);
        reply.mKind = kTrkReply;
        reply.mResult = error;
        error = TrkAppend(buffer, &reply, sizeof(reply));
    }
    if (error != 0) {
        switch (error) {
        case kTrkUnsupported:
            result = kTrkReplyUnsupported;
            break;
        case kTrkBadRegister:
            result = kTrkReplyBadRegister;
            break;
        case kTrkEnd:
            result = kTrkReplyBadSize;
            break;
        case kTrkFaulted:
            result = kTrkReplyFaulted;
            break;
        case kTrkError704:
            result = kTrkReply21;
            break;
        case kTrkError705:
            result = kTrkReply22;
            break;
        case kTrkError706:
            result = kTrkReply20;
            break;
        default:
            result = kTrkReplyFailed;
            break;
        }
        Reply(result);
        return 0;
    }
    return SendReply(buffer);
}

#ifdef __MWERKS__

/* nobody calls it, and the linker left it out: its text is still there */
s32 TrkOnFlushCache(TrkBuffer* buffer) {
    TrkLog(1, "DoFlushCache unimplemented!!!\n");
    Reply(kTrkReplyUnsupported);
    return 0;
}

#endif

s32 TrkOnContinue(TrkBuffer* buffer) {
    TrkLog(1, "DoContinue\n");
    if (!TrkIsStopped()) {
        Reply(kTrkReplyNotStopped);
        return 0;
    }
    Reply(kTrkOk);
    return TrkContinueProgram();
}

s32 TrkOnStep(TrkBuffer* buffer) {
    TrkStepRequest* request = (TrkStepRequest*)buffer->mData;
    u8 options;
    u8 count;
    u32 start;
    u32 end;
    u32 pc;
    s32 error;
    TrkSeek(buffer, 0);
    options = request->mOptions;
    start = request->mStart;
    end = request->mEnd;
    switch (options) {
    case kStepCount:
    case kStepOver:
        count = request->mCount;
        if (count < 1) {
            Reply(kTrkReplyBadParameter);
            return 0;
        }
        break;
    case kStepRange:
    case kStepOverRange:
        pc = TrkGetPc();
        if (pc < start || pc > end) {
            Reply(kTrkReplyBadParameter);
            return 0;
        }
        break;
    default:
        Reply(kTrkReplyUnsupported);
        return 0;
    }
    if (!TrkIsStopped()) {
        Reply(kTrkReplyNotStopped);
        return 0;
    }
    Reply(kTrkOk);
    error = 0;
    switch (options) {
    case kStepCount:
    case kStepOver:
        error = TrkStepCount(count, options == kStepOver);
        break;
    case kStepRange:
    case kStepOverRange:
        error = TrkStepRange(start, end, options == kStepOverRange);
        break;
    }
    return error;
}

s32 TrkOnStop(TrkBuffer* buffer) {
    u8 result;
    switch (TrkStopProgram()) {
    case 0:
        result = kTrkOk;
        break;
    case kTrkError704:
        result = kTrkReply21;
        break;
    case kTrkError705:
        result = kTrkReply22;
        break;
    case kTrkError706:
        result = kTrkReply20;
        break;
    default:
        result = kTrkReplyError;
        break;
    }
    Reply(result);
    return 0;
}

s32 TrkOnSetOption(TrkBuffer* buffer) {
    TrkStepRequest* request = (TrkStepRequest*)buffer->mData;
    u8 on = request->mCount;
    if (request->mOptions == kOptionConsole) {
        TrkPrint("\nMetroTRK Option : SerialIO - ");
        if (on) {
            TrkPrint("Enable\n");
        } else {
            TrkPrint("Disable\n");
        }
        TrkSetConsoleOn(on);
    }
    Reply(kTrkOk);
    return 0;
}
