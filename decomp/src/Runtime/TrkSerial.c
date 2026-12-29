#include "Runtime/Trk.h"

typedef struct TrkSerialState {     /* left over from a line without a chip of its own; nothing else reads it */
    s32 mBuffer;
    u32 x4_;
    s32 x8_;
    u32 xc_;
    u32 x10_;
} TrkSerialState;

static TrkSerialState sSerial;

s32 TrkReceive(void) {
    s32 result;
    s32 id;
    TrkBuffer* buffer;
    TrkMessage message;
    u8 data[kTrkBufferSize];
    s32 rest;
    if (TrkPollCable() <= 0) return kTrkNoBuffer;
    result = TrkTakeBuffer(&id, &buffer);
    TrkLog(4, "TestForPacket : FreeBuffer is  %ld\n", result);
    TrkSeek(buffer, 0);
    if (TrkReadCable(&message, sizeof(message)) == 0) {
        TrkAppendU8s(buffer, (u8*)&message, sizeof(message));
        result = id;
        rest = message.mSize - sizeof(message);
        if (rest > 0) {
            TrkLog(1, "Reading payload %ld bytes\n", rest);
            if (TrkReadCable(data, message.mSize - sizeof(message)) == 0) {
                TrkAppendU8s(buffer, data, message.mSize);      /* 64 bytes too many */
            } else {
                TrkLog(8, "TestForPacket : Invalid size of packet hdr.size\n");
                TrkFreeBuffer(result);
                result = kTrkNoBuffer;
            }
        }
    } else {
        TrkLog(8, "TestForPacket : Invalid size of packet\n");
        TrkFreeBuffer(result);          /* not the buffer's number, but what TrkTakeBuffer returned */
        result = kTrkNoBuffer;
    }
    TrkLog(1, "TestForPacket returning %ld\n", result);
    return result;
}

void TrkPollInput(void) {
    s32 id = TrkReceive();
    if (id != kTrkNoBuffer) {
        TrkGetBuffer(id);
        TrkPostRequest(id);
    }
}

void TrkPostRequest(s32 buffer) {
    TrkEvent event;
    TrkMakeEvent(&event, kTrkRequest);
    event.mBuffer = buffer;
    sSerial.mBuffer = kTrkNoBuffer;
    TrkPostEvent(&event);
}

s32 TrkInitSerial(void) {
    sSerial.mBuffer = kTrkNoBuffer;
    sSerial.x8_ = 0;
    sSerial.xc_ = 0;
    TrkLog(1, "TRK_Packet_Header \t    %ld bytes\n", sizeof(TrkMessage));
    TrkLog(1, "TRK_CMD_ReadMemory     %ld bytes\n", sizeof(TrkMemoryRequest));
    TrkLog(1, "TRK_CMD_WriteMemory    %ld bytes\n", sizeof(TrkMemoryRequest));
    TrkLog(1, "TRK_CMD_Connect \t    %ld bytes\n", sizeof(TrkMessage));
    TrkLog(1, "TRK_CMD_ReplyAck\t    %ld bytes\n", sizeof(TrkMessage));
    TrkLog(1, "TRK_CMD_ReadRegisters\t%ld bytes\n", sizeof(TrkRegisterRequest));
    return 0;
}

s32 TrkEndSerial(void) {
    return 0;
}
